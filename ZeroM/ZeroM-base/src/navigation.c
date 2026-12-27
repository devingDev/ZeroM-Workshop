#include "game_module.h"
#include "navigation.h"
#include "gamemodloader.h"
#include "devstate.h"
#include "menu_input.h"
#include "hand_wheel.h"
#include <psp2/registrymgr.h>

SceCtrlData current_pad; // Same input the game sees, including injected presses.
SceUInt64 firstInputTime; // Starts the five-second startup hint in menu.c.
SceCtrlButtons btnConfirm, btnAbort;

static MenuInput input;
static uint32_t triggerPresses;
static SceUID ctrlPeek1_hook;
static tai_hook_ref_t ctrlPeek1_ref;

const char *hudAnswer;   // shown by menu.c in place of the block name
uint64_t hudAnswerUntil;
Wheel wheel = {0, 0, -1, false, 0};   // drawn by menu.c
#include "menu_dispatch.inc"

/* Service "zerom.triggers.v1": presses of L and R so far << 1 | one is held now.
   A game action repeats while its trigger is held. This tells a repeat from a press. */
uint32_t navigation_triggers(void)
{
    uint32_t held = (current_pad.buttons & (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER)) != 0;
    return __atomic_load_n(&triggerPresses, __ATOMIC_RELAXED) << 1 | held;
}

static int ctrlPeek1_patched(int port, SceCtrlData *pads, int count)
{
    int ret = TAI_CONTINUE(int, ctrlPeek1_ref, port, pads, count);
    runMainThreadTasks();
    uint64_t now = sceKernelGetSystemTimeWide();
    if (!firstInputTime) firstInputTime = now;
    if (ret > 0) {
        uint32_t before = current_pad.buttons;
        applyInput(pads, ret, now);
        if (current_pad.buttons & ~before & (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER))
            __atomic_add_fetch(&triggerPresses, 1, __ATOMIC_RELAXED);
    }
    return ret;
}

void navigation_hooks(void)
{
    int assignment = 1; // Cross if registry access fails.
    int status = sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "button_assign", &assignment);
    bool circle = status >= 0 && !assignment;
    btnConfirm = circle ? SCE_CTRL_CIRCLE : SCE_CTRL_CROSS;
    btnAbort = circle ? SCE_CTRL_CROSS : SCE_CTRL_CIRCLE;
    current_pad.lx = current_pad.ly = current_pad.rx = current_pad.ry = 127;
    ctrlPeek1_hook = taiHookFunctionImport(&ctrlPeek1_ref, game_module(), TAI_ANY_LIBRARY,
                                          0xA9C3CED6, ctrlPeek1_patched);
}

void navigation_release_hooks(void)
{
    taiHookRelease(ctrlPeek1_hook, ctrlPeek1_ref);
}
