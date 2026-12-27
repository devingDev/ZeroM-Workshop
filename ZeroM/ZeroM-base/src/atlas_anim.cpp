// Animated textures without copying the whole sheet.
// Water, lava, fire, portals, the clock and the compass change one tile of a texture sheet at a time.
// Texture::blit 81897FEE writes the tile into the sheet's copy in main memory and clears +0x52. The next bind then
// uploads the complete sheet with all smaller levels (81897330, renderer slot 0xD4 = 818E425E): 1.5 MB for 256 x
// 1088, about a quarter of the main thread. Here the tile goes straight to its place and the mark stays set.
// Tiles that blend from one picture to the next (818A6100) are mixed four pixels at a time instead of byte by byte.
// Everything else (loading, texture packs, unusual sizes) keeps the game's full upload.
#include <psp2/kernel/clib.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include "atlas_tiles.h"
extern "C" {
#include "hooks.h"
#include "atlas_anim.h"
extern uint32_t zeromGameText;   /* gamemodloader.c: text segment base (IDA 0x81000000) */
extern uint32_t zeromGameData;   /* gamemodloader.c: data segment base (IDA 0x81DA4000) */
}

namespace {
template<class T> T &at(void *p, unsigned off) { return *reinterpret_cast<T *>(static_cast<char *>(p) + off); }
enum { TEX_ID = 0, TEX_WIDTH = 0xC, TEX_HEIGHT = 0x10, TEX_MIPMAPPED = 0x2C, TEX_UPLOAD_NOW = 0x51, TEX_CURRENT = 0x52,
       TEX_LEVELS = 0x54, TEX_DATA = 0x58, TEX_CREATED = 0x80,   // Texture. The data are ByteBuffers, pixels at +0x18
       REC_SIZE = 0x34, REC_PIXELS = 0x88, REC_LEVELS = 0x90, REC_WIDTH = 0xA0, REC_HEIGHT = 0xA4 };
tai_hook_ref_t *blitRef;
volatile int off;
struct { unsigned tiles, us, full; } stats;
// "atlas check": the first sheets that change are compared with main memory, pixel by pixel, on the game's thread.
struct { void *tex; unsigned pixels, wrong; } checked[2];
volatile int checking;
tai_hook_ref_t *mixRef;
struct { unsigned tiles, us, pixels, wrong; } mixed;

bool sheetOf(void *tex, atlas::Sheet &s)
{
    void *renderer = *reinterpret_cast<void **>(zeromGameData + (0x81E693A0u - 0x81DA4000u));
    const int id = at<int>(tex, TEX_ID);
    if (!renderer || id < 0 || id >= 4096) return false;
    char *rec = static_cast<char *>(renderer) + id * REC_SIZE;
    s.width = at<int>(tex, TEX_WIDTH);
    s.height = at<int>(tex, TEX_HEIGHT);
    if (at<int>(rec, REC_WIDTH) != s.width || at<int>(rec, REC_HEIGHT) != s.height) return false;
    s.levels = at<uint8_t>(tex, TEX_MIPMAPPED) && at<int>(rec, REC_LEVELS) > 1 ? at<int>(tex, TEX_LEVELS) : 1;
    if (s.levels < 1 || s.levels > atlas::MAX_LEVELS) return false;
    for (int k = 0; k < s.levels; ++k) {
        void *buffer = at<void *>(tex, TEX_DATA + 4 * k);
        s.cpu[k] = buffer ? at<const uint32_t *>(buffer, 0x18) : nullptr;
    }
    s.gpu = at<uint32_t *>(rec, REC_PIXELS);
    return true;
}
void check(void *tex, const atlas::Sheet &s)
{
    int i = 0;
    while (i < 2 && checked[i].tex && checked[i].tex != tex) ++i;
    if (i == 2 || checked[i].tex) return;
    checked[i] = {tex, 0, 0};
    const uint32_t *level = s.gpu;
    int pw = s.width, ph = atlas::powerOfTwo(s.height);
    for (int k = 0; k < s.levels; ++k, pw /= 2, ph /= 2) {
        const int n = (s.width >> k) * (s.height >> k);
        for (int p = 0; p < n; ++p) checked[i].wrong += level[p] != s.cpu[k][p];
        checked[i].pixels += n;
        level += pw * ph;
    }
}
// Texture::blit(x, y, tile, rotated): also reached by the clock and the compass.
extern "C" void blitHook(void *tex, int x, int y, void *tile, int rotated)
{
    // Only a sheet that is complete in graphics memory. A waiting full upload includes this tile anyway.
    const bool complete = tex && tile && at<uint8_t>(tex, TEX_CREATED) && at<uint8_t>(tex, TEX_CURRENT) &&
                          !at<uint8_t>(tex, TEX_UPLOAD_NOW);
    TAI_NEXT(blitHook, *blitRef, tex, x, y, tile, rotated);
    if (!complete || off) return;
    const unsigned start = sceKernelGetProcessTimeLow();
    const int w = at<int>(tile, TEX_WIDTH), h = at<int>(tile, TEX_HEIGHT);
    atlas::Sheet sheet;
    if ((rotated & 0xFF && w != h) || !sheetOf(tex, sheet) || !atlas::copyTile(sheet, x, y, w, h)) {
        ++stats.full;
        return;
    }
    at<uint8_t>(tex, TEX_CURRENT) = 1;
    ++stats.tiles;
    stats.us += sceKernelGetProcessTimeLow() - start;
    if (checking) check(tex, sheet);
}

struct Step { int picture, ticks; };
enum { SPRITE_SHEET = 0x3C, SPRITE_PICTURES = 0x40, SPRITE_MIXED = 0x44, SPRITE_STEPS = 0x48, SPRITE_ROTATED = 0x51, SPRITE_X = 0x54,
       SPRITE_Y = 0x58, SPRITE_W = 0x5C, SPRITE_H = 0x60, SPRITE_STEP = 0x84, SPRITE_TICK = 0x88 };
uint8_t *pixelsOf(void *tex, int level)
{
    void *buffer = at<void *>(tex, TEX_DATA + 4 * level);
    return buffer ? at<uint8_t *>(buffer, 0x18) : nullptr;
}
// TextureAtlasSprite's mix of the current and the next picture. False: anything unusual, for the game to do.
bool mixTile(void *sprite, void *&sheet, void *&out)
{
    void *pictures = at<void *>(sprite, SPRITE_PICTURES), *steps = at<void *>(sprite, SPRITE_STEPS);
    sheet = at<void *>(sprite, SPRITE_SHEET);
    out = at<void *>(sprite, SPRITE_MIXED);
    if (!pictures || !steps || !sheet || !out || at<uint8_t>(sprite, SPRITE_ROTATED)) return false;
    const Step *step = at<const Step *>(steps, 4);
    void **tex = at<void **>(pictures, 4);
    const int nSteps = at<const Step *>(steps, 8) - step, nPictures = at<void **>(pictures, 8) - tex;
    const int now = at<int>(sprite, SPRITE_STEP), tick = at<int>(sprite, SPRITE_TICK);
    if (now < 0 || now >= nSteps || step[now].ticks < 1 || tick < 0 || tick > step[now].ticks) return false;
    const int a = step[now].picture, b = step[(now + 1) % nSteps].picture;
    if (a < 0 || b < 0 || a >= nPictures || b >= nPictures || !tex[a] || !tex[b]) return false;
    const double part = 1.0 - double(tick) / double(step[now].ticks);
    const int wa = int(part * 256), wb = int((1.0 - part) * 256);
    const int levels = at<int>(sheet, TEX_LEVELS), w = at<int>(sprite, SPRITE_W), h = at<int>(sprite, SPRITE_H);
    if (levels < 1 || levels > atlas::MAX_LEVELS || w < 1 || h < 1 || w > 64 || h > 64) return false;
    for (int k = 0; k < levels; ++k) {
        const uint8_t *p = pixelsOf(tex[a], k), *q = pixelsOf(tex[b], k);
        uint8_t *to = pixelsOf(out, k);
        if (!p || !q || !to) return k > 0;   // the game stops there too
        atlas::mix(to, p, q, wa, wb, (w >> k) * (h >> k));
    }
    return true;
}
extern "C" void mixHook(void *sprite)
{
    void *sheet, *out;
    const unsigned start = sceKernelGetProcessTimeLow();
    if (off || !mixTile(sprite, sheet, out)) {
        TAI_NEXT(mixHook, *mixRef, sprite);
        return;
    }
    mixed.us += sceKernelGetProcessTimeLow() - start;
    ++mixed.tiles;
    if (checking) {   // the game's own mix of the same tile, on top of a copy of this one
        static uint8_t mine[64 * 64 * 4];
        const int size = at<int>(sprite, SPRITE_W) * at<int>(sprite, SPRITE_H) * 4;
        const uint8_t *big = pixelsOf(out, 0);
        sceClibMemcpy(mine, big, size);
        TAI_NEXT(mixHook, *mixRef, sprite);
        for (int i = 0; i < size; ++i) mixed.wrong += mine[i] != big[i];
        mixed.pixels += size / 4;
        return;
    }
    reinterpret_cast<void (*)(void *, int, int, void *, int)>(zeromGameText + 0x897FEE + 1)(
        sheet, at<int>(sprite, SPRITE_X), at<int>(sprite, SPRITE_Y), out, 0);
}
} // namespace

extern "C" void atlas_anim_hooks(void)
{
    blitRef = add_taiHookFunctionOffset(0x00897FEE, (const void *)blitHook);
    mixRef = add_taiHookFunctionOffset(0x008A6100, (const void *)mixHook);
}
extern "C" int atlas_anim_command(const char *arg, char *out, int cap)
{
    if (!sceClibStrcmp(arg, "check")) {
        sceClibMemset(checked, 0, sizeof checked);
        mixed = {};
        checking = 1;
        sceKernelDelayThread(2000 * 1000);
        checking = 0;
        sceKernelDelayThread(300 * 1000);
        return sceClibSnprintf(out, cap, "atlas check: %u of %u and %u of %u pixels differ from main memory, %u bytes of %u mixed pixels from the game's",
                               checked[0].wrong, checked[0].pixels, checked[1].wrong, checked[1].pixels, mixed.wrong, mixed.pixels);
    }
    if (sceClibStrcmp(arg, "on") && sceClibStrcmp(arg, "off")) return -1;
    off = arg[1] == 'f';
    sceKernelDelayThread(100 * 1000);
    stats = {};
    mixed = {};
    sceKernelDelayThread(1000 * 1000);
    return sceClibSnprintf(out, cap, "atlas %s: %u tiles copied alone in 1 s, %u us in all, %u left to a full upload; %u mixed, %u us", arg,
                           stats.tiles, stats.us, stats.full, mixed.tiles, mixed.us);
}
