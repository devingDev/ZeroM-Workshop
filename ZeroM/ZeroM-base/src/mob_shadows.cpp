// The round shadows under mobs, items and boats in one draw (EU 1.84).
// EntityRenderer::renderShadow 81770D86 costs more than the mob above it: it looks up 8 to 18 blocks and their light
// again for every mob and frame, sets the graphics state, and draws a handful of quads of its own. With 50 cows that
// was 4.5 ms of a frame. Inside LevelRenderer::renderEntities the quads are only collected here; after the last mob
// the game's own function runs once more, for its state, and draws all of them. Blocks are remembered for a moment.
// Shadows outside the world view (the figure in the inventory) keep the original way.
#include <psp2/kernel/clib.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include "shadow_tiles.h"
extern "C" {
#include "game_module.h"
#include "hooks.h"
#include "log.h"
#include "mob_shadows.h"
#include "unseen_mobs_api.h"
extern uint32_t zeromGameText;   /* gamemodloader.c: text segment base (IDA 0x81000000) */
void mob_shadows_blocks_stub(void);
void *mob_shadows_blocks(void *to, int x, int y, int z, void *from);
}

namespace {
struct Pos { int x, y, z; };
struct Shared { void *ptr, *ctrl; };
struct Cell { void *level; Pos at; uint32_t until; bool shows; shadow::Ground ground; };
enum { QUADS = 768, CELLS = 1024 };
shadow::Quad quads[QUADS];
Cell cells[CELLS];
int count;
bool collecting, drawing, patched;
volatile bool off;
uint32_t now;
void *lastRenderer;
Shared lastMob;
struct { unsigned frames, mobs, quads, looked, us; } stats;
tai_hook_ref_t *shadowRef, *entitiesRef;

template<class T> T &at(void *p, unsigned o) { return *reinterpret_cast<T *>(static_cast<char *>(p) + o); }
template<class F> F fn(uint32_t ida) { return reinterpret_cast<F>(zeromGameText + (ida - 0x81000000u) + 1); }
template<class F> F slot(void *obj, unsigned offset) { return at<F>(at<void *>(obj, 0), offset); }

const Cell &cellAt(void *level, int x, int y, int z)
{
    const uint32_t k = (x & 15) | (z & 15) << 4 | (y & 3) << 8;   // a crowd stands within 16 x 16 blocks: no two share a cell
    Cell &c = cells[k];
    if (c.level == level && c.at.x == x && c.at.y == y && c.at.z == z && int32_t(c.until - now) > 0) return c;
    ++stats.looked;
    c.level = level;
    c.at = {x, y, z};
    c.until = now + 200000 + (k * 37 & 63) * 4000;   // spread, so that a crowd does not ask for all of them in one frame
    c.shows = false;
    Pos below = {x, y - 1, z};
    void *block = slot<void *(*)(void *, Pos *)>(level, 0x1C)(level, &below);
    if (slot<int (*)(void *)>(block, 0x34)(block) == -1) return c;             // getRenderShape: air
    if (fn<int (*)(void *, Pos *)>(0x81269E88)(level, &c.at) <= 3) return c;   // light at the shadow
    if (!(slot<int (*)(void *)>(block, 0x2C)(block) & 0xFF)) return c;         // isCubeShaped
    c.ground.brightness = slot<float (*)(void *, Pos *)>(level, 0x18)(level, &c.at);
    const double *box = slot<const double *(*)(void *, void *, Pos *)>(block, 0x88)(block, level, &c.at);
    c.ground.x0 = box[0], c.ground.y = box[1], c.ground.z0 = box[2], c.ground.x1 = box[3], c.ground.z1 = box[5];
    c.shows = true;
    return c;
}

extern "C" void shadowHook(void *renderer, Shared *mob, double x, double y, double z, float strength, float part)
{
    if (!collecting || drawing) {
        TAI_NEXT(shadowHook, *shadowRef, renderer, mob, x, y, z, strength, part);
        return;
    }
    const uint32_t start = sceKernelGetProcessTimeLow();
    void *m = mob->ptr;
    float radius = at<float>(renderer, 8);
    const uint32_t type = uint32_t(slot<uint64_t (*)(void *)>(m, 0x30)(m));
    if ((type & 0xD000000) == 0xD000000) {                                      // a mob
        radius *= slot<float (*)(void *)>(m, 0x688)(m);
        if ((type & 0xD600000) == 0xD600000 && slot<int (*)(void *)>(m, 0x418)(m) & 0xFF) radius *= 0.5f;   // a baby
    }
    double e[3];
    for (int i = 0; i < 3; ++i) {
        const double old = at<double>(m, 0x1C0 + 8 * i);
        e[i] = old + (at<double>(m, 0x118 + 8 * i) - old) * part;
    }
    void *level = slot<void *(*)(void *)>(renderer, 0x3C)(renderer);
    const shadow::Box b = shadow::blocksUnder(e[0], e[1], e[2], radius);
    for (int by = b.y0; by <= b.y1; ++by)
        for (int bz = b.z0; bz <= b.z1; ++bz)
            for (int bx = b.x0; bx <= b.x1; ++bx) {
                const Cell &c = cellAt(level, bx, by, bz);
                if (c.shows && count < QUADS &&
                    shadow::quadOn(c.ground, bx, by, bz, x, y, z, x - e[0], y - e[1], z - e[2], radius, strength, quads[count]))
                    ++count;
            }
    lastRenderer = renderer;
    lastMob = *mob;   // the list in renderEntities keeps it alive until the quads are drawn
    ++stats.mobs;
    stats.us += sceKernelGetProcessTimeLow() - start;
}

// In place of the end of the mob part of renderEntities (two empty profiler marks).
extern "C" void drawShadows(void)
{
    collecting = false;
    if (!count) return;
    const uint32_t start = sceKernelGetProcessTimeLow();
    drawing = true;
    TAI_NEXT(shadowHook, *shadowRef, lastRenderer, &lastMob, 0.0, 0.0, 0.0, 0.0f, 1.0f);
    drawing = false;
    stats.quads += count;
    count = 0;
    stats.us += sceKernelGetProcessTimeLow() - start;
}
extern "C" void entitiesHook(void *renderer, void *camera, void *culler, float part)
{
    now = sceKernelGetProcessTimeLow();
    count = 0;
    collecting = patched && !off;
    ++stats.frames;
    unseen_mobs_begin(renderer, culler);
    TAI_NEXT(entitiesHook, *entitiesRef, renderer, camera, culler, part);
    unseen_mobs_end();
    collecting = false;
}

// A block list that is empty, as the game's code sees it: slot 1 deletes it, slot 2 asks for more.
int nothing(void *) { return 0; }
struct { int (*const *slots)(void *); uint32_t rest[3]; } noBlocks;
int (*const noBlocksSlots[4])(void *) = {nothing, nothing, nothing, nothing};

// movw ip / movt ip / blx ip
void farCall(uint8_t *out, uint32_t target)
{
    const uint32_t half[2] = {target & 0xFFFF, target >> 16};
    for (int i = 0; i < 2; ++i) {
        const uint16_t a = uint16_t((i ? 0xF2C0 : 0xF240) | half[i] >> 12 | (half[i] >> 11 & 1) << 10);
        const uint16_t b = uint16_t((half[i] >> 8 & 7) << 12 | 0xC00 | (half[i] & 0xFF));
        sceClibMemcpy(out + 4 * i, &a, 2);
        sceClibMemcpy(out + 4 * i + 2, &b, 2);
    }
    const uint16_t blx = 0x47E0;
    sceClibMemcpy(out + 8, &blx, 2);
}
} // namespace

// Runs in the middle of renderShadow, in place of "BlockPos to(x, y, z); return between(from, to)" at 817710FC.
// While the collected quads are drawn it hands them to the open Tesselator and returns a list without blocks.
extern "C" void *mob_shadows_blocks(void *to, int x, int y, int z, void *from)
{
    noBlocks.slots = noBlocksSlots;
    if (!drawing)
        return fn<void *(*)(void *, void *)>(0x8105E0B0)(from, fn<void *(*)(void *, int, int, int)>(0x8105D7FC)(to, x, y, z));
    void *tesselator = fn<void *(*)(void *)>(0x81880C26)(fn<void *(*)(void)>(0x81880C14)());
    const auto color = fn<void (*)(void *, float, float, float, float)>(0x816CCF0E);
    const auto vertex = fn<void (*)(void *, float, float, float, float, float)>(0x816CD3A6);
    for (int i = 0; i < count; ++i) {
        const shadow::Quad &q = quads[i];
        color(tesselator, 1, 1, 1, q.alpha);
        vertex(tesselator, q.x0, q.y, q.z0, q.u0, q.v0);
        vertex(tesselator, q.x0, q.y, q.z1, q.u0, q.v1);
        vertex(tesselator, q.x1, q.y, q.z1, q.u1, q.v1);
        vertex(tesselator, q.x1, q.y, q.z0, q.u1, q.v0);
    }
    return &noBlocks;
}
// r7 holds "from" there. r0-r3 are the arguments of the BlockPos.
__asm__(".syntax unified\n .thumb\n .align 2\n .global mob_shadows_blocks_stub\n .thumb_func\n mob_shadows_blocks_stub:\n"
        " push {r7, lr}\n bl mob_shadows_blocks\n pop {r7, pc}\n");

extern "C" void mob_shadows_hooks(void)
{
    static const uint8_t blocks[] = {0x01, 0x1C, 0x38, 0x1C};           // between the two calls: adds r1, r0, #0; adds r0, r7, #0
    static const uint8_t marks[] = {0x03, 0x20};                        // movs r0, #3 between the two empty calls
    tai_module_info_t info;
    info.size = sizeof info;
    if (taiGetModuleInfo(game_module(), &info) < 0) return;
    if (sceClibMemcmp((const char *)(zeromGameText + 0x771100), (const char *)blocks, 4) ||
        sceClibMemcmp((const char *)(zeromGameText + 0x7BCFFC), (const char *)marks, 2)) {
        logInfo("mob shadows: other game code, left alone");
        return;
    }
    shadowRef = add_taiHookFunctionOffset(0x00770D86, (const void *)shadowHook);
    entitiesRef = add_taiHookFunctionOffset(0x007BC2F0, (const void *)entitiesHook);
    uint8_t code[12];
    farCall(code, (uint32_t)&mob_shadows_blocks_stub | 1);
    const uint16_t nop = 0xBF00;
    sceClibMemcpy(code + 10, &nop, 2);
    const SceUID a = taiInjectData(info.modid, 0, 0x7710FC, code, 12);
    farCall(code, (uint32_t)&drawShadows | 1);
    const SceUID b = a < 0 ? a : taiInjectData(info.modid, 0, 0x7BCFF8, code, 10);
    patched = a >= 0 && b >= 0;
    if (!patched) logInfo("mob shadows: not patched %08X %08X", (unsigned)a, (unsigned)b);
}
extern "C" int mob_shadows_command(const char *arg, char *out, int cap)
{
    if (sceClibStrcmp(arg, "on") && sceClibStrcmp(arg, "off")) return -1;
    off = arg[1] == 'f';
    sceKernelDelayThread(300 * 1000);
    stats = {};
    sceKernelDelayThread(1000 * 1000);
    const unsigned f = stats.frames ? stats.frames : 1;
    return sceClibSnprintf(out, cap, "shadows %s%s: each frame %u mobs, %u quads, %u blocks looked up, %u us", arg,
                           patched ? "" : " (NOT PATCHED)", stats.mobs / f, stats.quads / f, stats.looked / f, stats.us / f);
}
