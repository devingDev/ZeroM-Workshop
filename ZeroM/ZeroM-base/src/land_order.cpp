// The order in which the 16-block sections of land are drawn (EU 1.84).
// The game draws them in the order of its section list, whatever the camera looks at. The graphics chip can only leave
// out what lies behind something it already knows to be solid, and for textures with holes (leaves, grass) it knows
// that after drawing them. Nearest first lets it leave out most of a forest; water and ice need farthest first.
// LevelRenderer's section loop 0x817BEA28 gathers the lists to draw and then calls them one by one at 0x817BEE20.
extern "C" {
#include <psp2/kernel/clib.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include "game_module.h"
#include <taihen.h>
#include "hooks.h"
#include "log.h"
#include "land_order.h"
extern uint32_t zeromGameText;
void land_order_stub(void);
}
#include "land_sort.h"

namespace {
struct Section { void *chunk; int id; uint8_t visible, pad[3]; float box[6]; int x, y, z; };     // x, y, z = the middle
volatile int mode = 1;
bool patched;
struct { unsigned lists, passes, searches, us; } stats;
land_sort::Buckets buckets;
land_sort::Places places;
}
extern "C" __attribute__((used)) void land_order_sort(uint32_t *lists, int count, const char *who, int layer, double x, double y, double z)
{
    if (!mode || count < 2) return;
    const unsigned start = sceKernelGetProcessTimeLow();
    const Section *s = *reinterpret_cast<Section *const *>(who + 0x8C);
    const int sections = *reinterpret_cast<const int *>(who + 0x90);
    if (!s || sections < 1 || count > land_sort::MAX) return;
    for (int i = 0; i < count; ++i) {
        const int id = int(lists[i] & 0xFFFFFF);
        int at = places.find(s, sections, id);
        if (at < 0) {                                       // a new world, another player, or the first time
            ++stats.searches;
            places.fill(s, sections);
            if ((at = places.find(s, sections, id)) < 0) return;
        }
        const float dx = s[at].x - float(x), dy = s[at].y - float(y), dz = s[at].z - float(z);
        buckets.distance[i] = dx * dx + dy * dy + dz * dz;
    }
    buckets.sort(lists, count, (layer != 0) != (mode == 2));
    stats.lists += count;
    ++stats.passes;
    stats.us += sceKernelGetProcessTimeLow() - start;
}
// In place of 0x817BEE20 to 0x817BEE30: r7 = number of lists, r5 = r6 = 0, r9 = layer. The camera is in d9 to d11.
__asm__(".syntax unified\n .thumb\n .align 2\n .global land_order_stub\n .thumb_func\n land_order_stub:\n"
        " push {r4, lr}\n ldrd r0, r1, [sp, #0x1C]\n subs r1, r1, r0\n asrs r1, r1, #2\n mov r7, r1\n"
        " ldr r2, [sp, #0x30]\n ldr r3, [sp, #0x2C]\n mov r9, r3\n vmov.f64 d0, d9\n vmov.f64 d1, d10\n vmov.f64 d2, d11\n"
        " bl land_order_sort\n movs r5, #0\n movs r6, #0\n pop {r4, pc}\n");

extern "C" void land_order_hooks(void)
{
    static const uint8_t game[] = {0xDD, 0xE9, 0x05, 0x10, 0x47, 0x1A, 0xBF, 0x10, 0x22, 0xD0, 0x00, 0x25, 0xDD, 0xF8, 0x24, 0x90, 0x2E, 0x1C};
    tai_module_info_t info;
    info.size = sizeof info;
    if (taiGetModuleInfo(game_module(), &info) < 0) return;
    if (sceClibMemcmp((const char *)(zeromGameText + 0x7BEE20), (const char *)game, sizeof game)) {
        logInfo("land order: other game code, left alone");
        return;
    }
    const uint32_t to = (uint32_t)&land_order_stub | 1;
    uint16_t code[9];
    auto wide = [&](int k, uint16_t op, uint16_t v) {
        code[k] = uint16_t(op | (v >> 11 & 1) << 10 | v >> 12);
        code[k + 1] = uint16_t((v >> 8 & 7) << 12 | 12 << 8 | (v & 0xFF));
    };
    wide(0, 0xF240, uint16_t(to));
    wide(2, 0xF2C0, uint16_t(to >> 16));
    code[4] = 0x47E0;           // blx r12
    code[5] = 0xB30F;           // cbz r7, 0x817BEE70: nothing to draw
    code[6] = code[7] = code[8] = 0xBF00;
    const SceUID a = taiInjectData(info.modid, 0, 0x7BEE20, code, sizeof code);
    patched = a >= 0;
    if (!patched) logInfo("land order: not patched %08X", (unsigned)a);
}
extern "C" int land_order_command(const char *arg, char *out, int cap)
{
    if (sceClibStrcmp(arg, "on") && sceClibStrcmp(arg, "off") && sceClibStrcmp(arg, "reverse")) return -1;
    mode = arg[0] == 'r' ? 2 : arg[1] == 'n';
    sceKernelDelayThread(300 * 1000);
    stats = {};
    sceKernelDelayThread(1000 * 1000);
    const unsigned p = stats.passes ? stats.passes : 1;
    return sceClibSnprintf(out, cap, "order %s%s: %u passes in 1 s, %u lists each, %u us each, %u searches", arg,
                           patched ? "" : " (NOT PATCHED)", stats.passes, stats.lists / p, stats.us / p, stats.searches);
}
