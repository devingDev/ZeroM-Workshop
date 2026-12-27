/* modtextures.c: game images and worn-armour textures for mods (mod API v6, ZeroM v24).
 *
 * registerImage(path, rgba, w, h)
 *   When the game loads the image `path` through the texture pack (TexturePack::getImageResource,
 *   e.g. u"armor/netherite_1"; a leading '/' and the extension are ignored), it gets these pixels
 *   instead. Pixels are copied. Works for images the game doesn't have, and to replace its own.
 * registerArmorModel(armorItem, name)
 *   The armour item is worn with armor/<name>_1 (helmet, chestplate, boots) and armor/<name>_2
 *   (leggings) instead of the textures of its model index (cloth, chain, iron, diamond, gold, turtle).
 *   Give those images with registerImage.
 *
 * How the worn texture is found (v1.84): ArmorLayer::getArmorLocation(?, item, layer2, overlay)
 * builds "armor/" + ARMOR_NAMES[item->modelIndex (+0x7C)] + "_" + (layer2 ? 2 : 1) + (overlay ? "_b" : "")
 * and caches the loaded texture per path. During that call ZeroM swaps ARMOR_NAMES[modelIndex] with
 * the mod's name, so the item keeps a valid model index everywhere else.
 *
 * BufferedImage (v1.84, 0x34 bytes, no vtable): +0x00 int *data[10] (mip levels, game malloc,
 * pixels 0xAARRGGBB), +0x28 width, +0x2C height, +0x30 mipmaps-disabled flag.
 */
#include <psp2/kernel/clib.h>
#include <string.h>
#include <stdarg.h>
#include <psp2/io/fcntl.h>
#include "hooks.h"
#include "mem.h"
#include "modtextures.h"

#define FIELD(T, obj, off) (*(T *)((char *)(obj) + (off)))

#define MAX_IMAGES 16
#define PATH_LEN 64
#define POOL_WORDS (128 * 1024 / 4)  /* 128 KB of pixels: 12 armour layers (64 x 32) and two skins, taken from the heap when used */
#define MAX_ARMOR 32

/* v1.84 addresses */
#define GAME_OPERATOR_NEW_STUB 0x00B06BC4u   /* text offsets of import stubs (ARM) */
#define GAME_MALLOC_STUB 0x00B06384u
#define IDA_DATA 0x81DA4000u
#define ARMOR_NAMES 0x81DF99A8u              /* std::wstring[6]: cloth chain iron diamond gold turtle */
#define ARMOR_NAME_COUNT 6
#define ARMOR_MODEL_INDEX 0x7C               /* ArmorItem field */

extern uint32_t zeromGameData;                /* data segment base, set in initModApi */

typedef struct {
    uint16_t path[PATH_LEN];
    int len, w, h;
    uint32_t *argb;
} ModImage;
static ModImage images[MAX_IMAGES];
static int imageCount = 0;
/* Preconverted pixels are allocated once from the existing loader heap.
 * Its lifetime encloses registrations, image hooks and mod unloading. */
static int poolUsed = 0;

typedef struct {
    void *item;
    uint32_t name[8];   /* game wstring holding the model name (made with the game's ctor) */
} ArmorModel;
static ArmorModel armors[MAX_ARMOR];
static int armorCount = 0;

/* Game image allocation */
static void *(*gameOperatorNew)(unsigned int) = NULL;
static void *(*gameMalloc)(unsigned int) = NULL;
static void *(*wstrCtor)(void *, const uint16_t *) = NULL;

static const uint16_t *wstrData(const void *s, int *len)
{
    *len = FIELD(int, s, 0x14);
    return FIELD(uint32_t, s, 0x18) >= 8 ? FIELD(const uint16_t *, s, 0x04) : (const uint16_t *)((const char *)s + 4);
}

int registerImage(const uint16_t *path, const uint8_t *rgba, int w, int h)
{
    if (!path || !rgba || w <= 0 || h <= 0 || w > POOL_WORDS / h)
        return -1;
    while (*path == '/')
        path++;
    int len = 0;
    while (len < PATH_LEN - 1 && path[len])
        len++;
    ModImage *im = NULL;
    for (int i = 0; i < imageCount; i++)   /* same path again: replace */
        if (images[i].len == len && memcmp(images[i].path, path, len * 2) == 0 && images[i].w == w && images[i].h == h)
            im = &images[i];
    if (!im) {
        if (imageCount >= MAX_IMAGES || poolUsed + w * h > POOL_WORDS) {
            logInfo("registerImage: no room left for %dx%d", w, h);
            return -1;
        }
        uint32_t *pixels = (uint32_t *)malloc((unsigned)(w * h * sizeof(uint32_t)));
        if (!pixels) return -1;
        im = &images[imageCount];
        im->argb = pixels;
        memcpy(im->path, path, len * 2);
        im->path[len] = 0;
        im->len = len;
        im->w = w;
        im->h = h;
        poolUsed += w * h;
    }
    for (int i = 0; i < w * h; i++) {
        const uint8_t *p = &rgba[i * 4];
        im->argb[i] = (uint32_t)p[3] << 24 | (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
    }
    if (im == &images[imageCount]) ++imageCount;
    logInfo("image %d registered: %dx%d", (int)(im - images), w, h);
    return (int)(im - images);
}

/* called by the getImageResource hooks: a new BufferedImage for a registered path, else NULL */
void *modtextures_image(const void *nameStr)
{
    if (!imageCount || !nameStr || !gameOperatorNew || !gameMalloc)
        return NULL;
    int n;
    const uint16_t *name = wstrData(nameStr, &n);
    int end = n;   /* without the extension */
    for (int i = n - 1; i >= 0 && name[i] != '/'; i--)
        if (name[i] == '.') {
            end = i;
            break;
        }
    static int logged = 0;   /* names with "armor" in them, a few times (shows the game's naming) */
    if (logged < 12) {
        for (int i = 0; i + 5 <= n; i++)
            if (name[i] == 'a' && name[i + 1] == 'r' && name[i + 2] == 'm' && name[i + 3] == 'o' && name[i + 4] == 'r') {
                char ascii[PATH_LEN];
                int k = 0;
                for (; k < n && k < PATH_LEN - 1; k++)
                    ascii[k] = name[k] < 128 ? (char)name[k] : '?';
                ascii[k] = 0;
                logInfo("image requested: %s", ascii);
                logged++;
                break;
            }
    }
    for (int i = 0; i < imageCount; i++) {
        ModImage *im = &images[i];
        /* the game asks with prefixes ("res/armor/x.png", "/armor/x.png", ...): match the registered
         * path at the end of the name, starting at a folder boundary */
        int start = end - im->len;
        if (start < 0 || (start > 0 && name[start - 1] != '/') || memcmp(im->path, name + start, im->len * 2) != 0)
            continue;
        void *img = gameOperatorNew(0x34);
        int *px = gameMalloc((unsigned int)(im->w * im->h * 4));
        if (!img || !px)
            return NULL;   /* (tiny leak on a half failure: out of memory anyway) */
        memset(img, 0, 0x34);
        memcpy(px, im->argb, im->w * im->h * 4);
        FIELD(int *, img, 0x00) = px;
        FIELD(int, img, 0x28) = im->w;
        FIELD(int, img, 0x2C) = im->h;
        logInfo("served image %d (%dx%d) to the game", i, im->w, im->h);
        return img;
    }
    return NULL;
}

int registerArmorModel(void *armorItem, const uint16_t *modelName)
{
    if (!armorItem || !modelName || !wstrCtor)
        return -1;
    for (int i = 0; i < armorCount; i++)
        if (armors[i].item == armorItem)
            return i;   /* (the name stays the first one: game strings aren't freed here) */
    if (armorCount >= MAX_ARMOR)
        return -1;
    ArmorModel *a = &armors[armorCount];
    a->item = armorItem;
    wstrCtor(a->name, modelName);   /* game heap: lives until the game exits */
    return armorCount++;
}

tai_hook_ref_t *armorloc_ref;
void *armorloc_hook(void *self, void *item, int layer2, int overlay)
{
    ArmorModel *a = NULL;
    for (int i = 0; i < armorCount && !a; i++)
        if (armors[i].item == item)
            a = &armors[i];
    int idx = item ? FIELD(int, item, ARMOR_MODEL_INDEX) : -1;
    if (!a || idx < 0 || idx >= ARMOR_NAME_COUNT || !zeromGameData)
        return TAI_NEXT(armorloc_hook, *armorloc_ref, self, item, layer2, overlay);
    uint32_t *slot = (uint32_t *)(zeromGameData + (ARMOR_NAMES - IDA_DATA)) + idx * 7;   /* 0x1C bytes each */
    uint32_t saved[7];
    memcpy(saved, slot, sizeof(saved));
    memcpy(slot, a->name, sizeof(saved));   /* raw swap: the game only reads it during the call */
    void *r = TAI_NEXT(armorloc_hook, *armorloc_ref, self, item, layer2, overlay);
    memcpy(slot, saved, sizeof(saved));
    return r;
}

void modtextures_hooks(void)
{
    module_get_offset(info.modid, 0, GAME_OPERATOR_NEW_STUB, &gameOperatorNew);
    module_get_offset(info.modid, 0, GAME_MALLOC_STUB, &gameMalloc);
    module_get_offset(info.modid, 0, OFF_GAME_WSTRING_CTOR | OFF_GAME_WSTRING_CTOR_THUMB, &wstrCtor);
    armorloc_ref = add_taiHookFunctionOffset(OFF_ARMOR_GETLOCATION, armorloc_hook);
}
