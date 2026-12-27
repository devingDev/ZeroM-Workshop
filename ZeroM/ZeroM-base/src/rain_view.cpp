// Rain and snow only where the player looks (EU 1.84).
// GameRenderer::renderSnowAndRain 0x817808E4 builds every column within nine blocks, 361 of them, on every frame. Each
// one asks for its biome, its ground height, light and random numbers, also behind the player. A column whose biome has
// no rain is left out at once, so columns outside the view get such a biome. What can be seen stays the same: every
// column has its own random numbers.
#include <psp2/kernel/clib.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include "game_module.h"
#include <taihen.h>
#include "view_planes.h"
extern "C" {
#include "hooks.h"
#include "rain_view_api.h"
extern uint32_t zeromGameText;
}

namespace {
template<class T> T &at(void *p, unsigned o) { return *reinterpret_cast<T *>(static_cast<char *>(p) + o); }
template<class F> F slot(void *obj, unsigned offset) { return at<F>(at<void *>(obj, 0), offset); }

const uint32_t CALL = 0x780CF2;         // level->getBiome(pos) in the loop: r1 = pos, r8 = level
enum { CULLER_FRUSTUM = 4, CULLER_X = 8, LEVEL_GET_BIOME = 0x5C };

tai_hook_ref_t *rainRef;
view::Planes planes;
bool ready, choosing;
double feet[3];
volatile bool off;
bool patched;
struct { unsigned frames, columns, left, us; } stats;

int no(void *) { return 0; }
float cold(void *) { return 0; }
// Slots 6 and 7 are "has rain" and "has snow", 10 is the temperature.
const void *const dryKind[] = {
    (const void *)no, (const void *)no, (const void *)no, (const void *)no, (const void *)no, (const void *)no,
    (const void *)no, (const void *)no, (const void *)no, (const void *)no, (const void *)cold, (const void *)no };
const void *const *dry = dryKind;

extern "C" void *rain_view_biome(void *level, const int *pos)
{
    ++stats.columns;
    if (choosing && !view::seesColumn(planes, feet, pos[0], pos[2])) {
        ++stats.left;
        return &dry;
    }
    return slot<void *(*)(void *, const int *)>(level, LEVEL_GET_BIOME)(level, pos);
}
__asm__(".syntax unified\n .thumb\n .align 2\n .global rain_view_stub\n .thumb_func\n rain_view_stub:\n"
        " mov r0, r8\n b.w rain_view_biome\n");
extern "C" void rain_view_stub(void);

extern "C" void rainHook(void *renderer, float part)
{
    const uint32_t start = sceKernelGetProcessTimeLow();
    choosing = ready && !off;
    TAI_NEXT(rainHook, *rainRef, renderer, part);
    choosing = ready = false;
    ++stats.frames;
    stats.us += sceKernelGetProcessTimeLow() - start;
}
} // namespace

extern "C" void rain_view_look(void *culler)
{
    // Copy the sides now. They live in one object for all views, and by the time it rains they are no longer ours.
    void *frustum = culler ? at<void *>(culler, CULLER_FRUSTUM) : nullptr;
    const float *const *side = frustum ? at<const float *const *>(frustum, 0) : nullptr;
    ready = side != nullptr;
    if (!ready) return;
    for (int i = 0; i < 6; ++i)
        for (int k = 0; k < 4; ++k) planes.side[i][k] = side[i][k];
    for (int i = 0; i < 3; ++i) feet[i] = at<double>(culler, CULLER_X + 8 * i);
}
extern "C" void rain_view_hooks(void)
{
    // mov r0, r8; ldr.w r2, [r8]; ldr r3, [r2, #0x5c]; blx r3
    static const uint8_t game[10] = {0x40, 0x46, 0xD8, 0xF8, 0x00, 0x20, 0xD3, 0x6D, 0x98, 0x47};
    tai_module_info_t info;
    info.size = sizeof info;
    if (taiGetModuleInfo(game_module(), &info) < 0) return;
    if (sceClibMemcmp((const char *)(zeromGameText + CALL), (const char *)game, sizeof game)) {
        logInfo("rain: other game code, left alone");
        return;
    }
    const uint32_t to = (uint32_t)&rain_view_stub | 1;
    uint16_t code[5];
    for (int i = 0; i < 2; ++i) {           // movw r3, low; movt r3, high
        const uint32_t half = i ? to >> 16 : to & 0xFFFF;
        code[i * 2] = uint16_t((i ? 0xF2C0 : 0xF240) | half >> 12 | (half >> 11 & 1) << 10);
        code[i * 2 + 1] = uint16_t((half >> 8 & 7) << 12 | 3 << 8 | (half & 255));
    }
    code[4] = 0x4798;                       // blx r3
    rainRef = add_taiHookFunctionOffset(0x007808E4, (const void *)rainHook);
    patched = taiInjectData(info.modid, 0, CALL, code, sizeof code) >= 0;
    if (!patched) logInfo("rain: not patched");
}
extern "C" int rain_view_command(const char *arg, char *out, int cap)
{
    if (sceClibStrcmp(arg, "on") && sceClibStrcmp(arg, "off")) return -1;
    off = arg[1] == 'f';
    sceKernelDelayThread(300 * 1000);
    stats = {};
    sceKernelDelayThread(1500 * 1000);
    const unsigned f = stats.frames ? stats.frames : 1;
    return sceClibSnprintf(out, cap, "rainfall %s%s: each frame %u columns, %u left out, %u us", arg,
                           patched ? "" : " (NOT PATCHED)", stats.columns / f, stats.left / f, stats.us / f);
}
