// Exercise the developer worker's allocation and capture paths without a Vita.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

typedef int SceUID;
typedef void *SceClibMspace;
struct SceDisplayFrameBuf {
    void *base;
    unsigned width, height, pitch, pixelformat;
};
enum { SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, SCE_DISPLAY_PIXELFORMAT_A8B8G8R8 };
static unsigned char heap[2 * 1024 * 1024], fallback[sizeof heap];
static int loan, blocks, blockId = 1, lookup;
static unsigned capacity = sizeof heap;
SceClibMspace mspace = heap;

static void *sceClibMspaceMalloc(SceClibMspace m, unsigned n)
{
    assert(m == heap && !loan);
    if (n > capacity) return nullptr;
    ++loan;
    return heap;
}
static void sceClibMspaceFree(SceClibMspace m, void *p)
{
    assert(m == heap && p == heap && loan == 1);
    --loan;
}
static int sceKernelAllocMemBlock(const char *, int type, unsigned size, void *)
{
    assert(type == SCE_KERNEL_MEMBLOCK_TYPE_USER_RW && size <= sizeof fallback);
    assert(!(size & 4095) && !blocks);
    if (blockId >= 0) ++blocks;
    return blockId;
}
static int sceKernelGetMemBlockBase(int id, void **ptr)
{
    assert(id == blockId && blocks == 1);
    if (lookup == 0) *ptr = fallback;
    return lookup < 0 ? lookup : 0;
}
static int sceKernelFreeMemBlock(int id)
{
    assert(id == blockId && blocks == 1);
    return --blocks;
}
static unsigned char gameHeap[sizeof heap];
static bool gameReady;
static int gameLoan;
void *game_malloc(unsigned n) { if (!gameReady || n > sizeof gameHeap) return nullptr; ++gameLoan; return gameHeap; }
void game_free(void *p) { assert(p == gameHeap && gameLoan == 1); --gameLoan; }
static void sceKernelDelayThread(unsigned);
#include "../src/devscratch.inc"

// Simulate scheduling at the wait boundary, including a frame copy which
// starts just before a timeout and finishes on the next scheduler turn.
enum { READY, TIMEOUT, DELAYED };
static int mode, waits;
static unsigned pixels[] = {1, 2, 99, 3, 4, 99};
static SceDisplayFrameBuf frame = {pixels, 2, 2, 3, SCE_DISPLAY_PIXELFORMAT_A8B8G8R8};
static void sceKernelDelayThread(unsigned us)
{
    static FrameRequest *claimed;
    ++waits;
    assert(waits <= 51);
    if (mode == READY) devcmd_on_frame(&frame);
    if (mode == DELAYED && waits == 50)
        claimed = __atomic_exchange_n(&pendingShot, nullptr, __ATOMIC_ACQUIRE);
    if (mode == DELAYED && waits == 51) {
        assert(us == 1000 && claimed && loan == 1);
        __atomic_store_n(&claimed->done, 1, __ATOMIC_RELEASE);
    }
}

int main()
{
    DevScratch buffer = {};
    assert(borrowScratch(&buffer, 0) < 0 && borrowScratch(&buffer, ~0u) < 0);
    for (unsigned bytes : {65536u, 720u * 408 * 4, 960u * 544 * 4}) {
        assert(!borrowScratch(&buffer, bytes) && buffer.data == heap && !blocks);
        returnScratch(&buffer);
        assert(!loan);
    }
    // Our heap is small now: a screenshot goes to the game's heap, and back.
    capacity = 640 * 1024;
    gameReady = true;
    assert(!borrowScratch(&buffer, 65536) && buffer.data == heap && !gameLoan);
    returnScratch(&buffer);
    assert(!borrowScratch(&buffer, 720u * 408 * 4) && buffer.data == gameHeap && gameLoan == 1 && !blocks && !loan);
    returnScratch(&buffer);
    assert(!gameLoan && !loan);
    gameReady = false;
    capacity = 32;
    assert(!borrowScratch(&buffer, 5001) && buffer.data == fallback && blocks == 1);
    returnScratch(&buffer);
    mspace = nullptr;
    assert(!borrowScratch(&buffer, 65536) && buffer.data == fallback);
    returnScratch(&buffer);
    lookup = -7;
    assert(borrowScratch(&buffer, 100) == -7 && !blocks);
    lookup = 1; // success without a valid base
    assert(borrowScratch(&buffer, 100) < 0 && !blocks);
    blockId = -8;
    assert(borrowScratch(&buffer, 100) == -8 && !blocks);

    mspace = heap;
    assert(!borrowScratch(&buffer, 16));
    devcmd_on_frame(&frame);
    unsigned dimensions = lastDimensions;
    const unsigned expected[] = {1, 2, 3, 4};
    assert(!captureFrame(heap, dimensions) && !memcmp(heap, expected, sizeof expected));
    waits = 0;
    frame.width = 1;
    assert(captureFrame(heap, dimensions) == -2 && !pendingShot);
    waits = 0;
    mode = TIMEOUT;
    assert(captureFrame(heap, dimensions) == -5 && waits == 50 && !pendingShot);
    devcmd_on_frame(&frame);
    assert(!memcmp(heap, expected, sizeof expected)); // no late write
    waits = 0;
    mode = DELAYED;
    assert(!captureFrame(heap, dimensions) && waits == 51 && !pendingShot);
    returnScratch(&buffer);
    assert(!loan && !blocks);
    puts("PASS  developer heap reuse, fallback errors, pitch padding, frame timeout and delayed copy");
}
