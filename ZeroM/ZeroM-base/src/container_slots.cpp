// Open chests and other container screens cost less (EU 1.84).
// The screen draws its slots one by one through 0x81641A16(this, "slot_12", rectangle). For every slot the game
// 1. reads the number with sscanf, and
// 2. walks over all slots of the screen, asks each getSlot(i)->hasItem() and does nothing with the answer (0x81642036).
// With a chest and the bag that is 64 x 64 useless questions a frame. Here the walk is jumped over and the number is
// read directly. Nothing else in the function changes.
extern "C" {
#include <psp2/kernel/clib.h>
#include "game_module.h"
#include <taihen.h>
#include "hooks.h"
#include "log.h"
#include "container_slots.h"
extern uint32_t zeromGameText;
}
#include "slot_name.h"

namespace {
SceUID walk = -1, name = -1;
SceUID module;
bool expected;
extern "C" int slotNumber(const char *text, const char *, int *out) { return slot_name::number(text, out); }

void patch(bool on)
{
    if (!expected) return;
    if (!on) {
        if (walk >= 0) taiInjectRelease(walk);
        if (name >= 0) taiInjectRelease(name);
        walk = name = -1;
        return;
    }
    if (walk < 0) {
        const uint16_t jump = 0xE012;                       // beq 0x8164205C becomes b
        walk = taiInjectData(module, 0, 0x642034, &jump, 2);
    }
    if (name < 0) {
        const uint32_t to = (uint32_t)&slotNumber | 1;
        uint16_t code[8] = {0xAA04, 0x1C30};                // add r2, sp, #0x10; adds r0, r6, #0
        for (int i = 0; i < 2; ++i) {                       // movw r12, movt r12
            const uint32_t v = i ? to >> 16 : to & 0xFFFF;
            code[2 + 2 * i] = uint16_t((i ? 0xF2C0 : 0xF240) | (v >> 11 & 1) << 10 | v >> 12);
            code[3 + 2 * i] = uint16_t((v >> 8 & 7) << 12 | 0xC00 | (v & 0xFF));
        }
        code[6] = 0x47E0;                                   // blx r12
        code[7] = 0xBF00;
        name = taiInjectData(module, 0, 0x641FF6, code, sizeof code);
    }
    if (walk < 0 || name < 0) logInfo("container slots: not patched %08X %08X", (unsigned)walk, (unsigned)name);
}
} // namespace

extern "C" void container_slots_hooks(void)
{
    static const uint8_t before[] = {0x04, 0xAA, 0x30, 0x1C};
    static const uint8_t loop[] = {0x12, 0xD0, 0x55, 0xF8, 0x0C, 0x0C, 0x40, 0x44, 0x40, 0x68, 0x31, 0x1C, 0x02, 0x68, 0x92, 0x6A, 0x90, 0x47,
                                   0x04, 0x1C, 0x21, 0x68, 0x20, 0x1C, 0x09, 0x6A, 0x88, 0x47};
    tai_module_info_t info;
    info.size = sizeof info;
    if (taiGetModuleInfo(game_module(), &info) < 0) return;
    module = info.modid;
    expected = !sceClibMemcmp((const char *)(zeromGameText + 0x642034), (const char *)loop, sizeof loop) &&
               !sceClibMemcmp((const char *)(zeromGameText + 0x641FFE), (const char *)before, sizeof before);
    if (!expected) logInfo("container slots: other game code, left alone");
    patch(true);
}
extern "C" int container_slots_command(const char *arg, char *out, int cap)
{
    if (sceClibStrcmp(arg, "on") && sceClibStrcmp(arg, "off")) return -1;
    patch(arg[1] == 'n');
    return sceClibSnprintf(out, cap, "slots %s: walk %s, number %s", arg, walk >= 0 ? "left out" : "as in the game",
                           name >= 0 ? "read directly" : "as in the game");
}
