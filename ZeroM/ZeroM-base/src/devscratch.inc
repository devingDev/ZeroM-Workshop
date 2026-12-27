/* Developer commands execute serially. Small buffers come from ZeroM's own
 * heap. A screenshot needs over 1 MB: that much is free only inside the game's
 * heap (229 MB, 92 used on the Vita). A user block is the last way out. */
extern SceClibMspace mspace;
void *game_malloc(unsigned size);        /* itemicons.c, NULL before the game's heap is known */
void game_free(void *p);
typedef struct {
    void *data;
    int game;
    SceClibMspace heap;
    SceUID block;
} DevScratch;

static int borrowScratch(DevScratch *s, unsigned size)
{
    if (!size || size > 0xfffff000u) return -1;
    s->game = 0;
    s->heap = mspace;
    s->data = s->heap ? sceClibMspaceMalloc(s->heap, size) : NULL;
    if (s->data) return 0;
    s->heap = NULL;
    s->data = game_malloc(size);
    if (s->data) {
        s->game = 1;
        return 0;
    }
    unsigned aligned = (size + 0xfff) & ~0xfffu;
    s->block = sceKernelAllocMemBlock("zerom_scratch", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, aligned, NULL);
    if (s->block < 0) return s->block;
    int r = sceKernelGetMemBlockBase(s->block, &s->data);
    if (r < 0 || !s->data) {
        sceKernelFreeMemBlock(s->block);
        return r < 0 ? r : -1;
    }
    return 0;
}

static void returnScratch(DevScratch *s)
{
    if (s->heap) sceClibMspaceFree(s->heap, s->data);
    else if (s->game) game_free(s->data);
    else sceKernelFreeMemBlock(s->block);
}

/* No retained frame pointers. The display callback claims a request before
 * writing it. A timeout can cancel a pending request but never free a buffer
 * while its owner is copying. */
typedef struct {
    unsigned char *pixels;
    unsigned dimensions;
    int done;
} FrameRequest;
static FrameRequest *pendingShot;
static unsigned lastDimensions;

void devcmd_on_frame(const SceDisplayFrameBuf *fb)
{
    if (!fb || !fb->base || !fb->width || !fb->height || fb->width > 960 ||
        fb->height > 544 || fb->pitch < fb->width ||
        fb->pixelformat != SCE_DISPLAY_PIXELFORMAT_A8B8G8R8) return;
    unsigned dimensions = (fb->width << 16) | fb->height;
    __atomic_store_n(&lastDimensions, dimensions, __ATOMIC_RELAXED);
    if (!__atomic_load_n(&pendingShot, __ATOMIC_RELAXED)) return;
    FrameRequest *r = __atomic_exchange_n(&pendingShot, NULL, __ATOMIC_ACQUIRE);
    if (!r) return;
    int match = dimensions == r->dimensions;
    if (match) {
        const unsigned char *src = (const unsigned char *)fb->base;
        for (unsigned y = 0; y < fb->height; ++y)
            memcpy(r->pixels + y * fb->width * 4, src + y * fb->pitch * 4, fb->width * 4);
    }
    __atomic_store_n(&r->done, match ? 1 : -1, __ATOMIC_RELEASE);
}

static int captureFrame(unsigned char *img, unsigned dimensions)
{
    FrameRequest request = {img, dimensions, 0};
    __atomic_store_n(&pendingShot, &request, __ATOMIC_RELEASE);
    for (int t = 0; t < 50 && !__atomic_load_n(&request.done, __ATOMIC_ACQUIRE); ++t)
        sceKernelDelayThread(10000);
    if (__atomic_exchange_n(&pendingShot, NULL, __ATOMIC_ACQUIRE)) return -5;
    int state;
    while (!(state = __atomic_load_n(&request.done, __ATOMIC_ACQUIRE)))
        sceKernelDelayThread(1000);
    return state == 1 ? 0 : -2;
}
