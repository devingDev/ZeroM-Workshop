// The anvil never refuses with "Too Expensive" (EU 1.84).
// AnvilMenu::createResult 0x81040344.. throws the result away at 40 levels, but lowers the price of a plain renaming to
// 39 instead. Now every job takes that way: always possible, never more than 39 levels.
// The number of earlier jobs kept in the item doubles each time (2n + 1). It would overflow after 31 repairs, so it
// stops at a value that already costs the full 39.
#include <psp2/kernel/clib.h>
#include "game_module.h"
#include <taihen.h>
extern "C" {
#include "hooks.h"
#include "anvil_limit.h"
extern uint32_t zeromGameText;
}

namespace {
tai_hook_ref_t *repairCostRef;
extern "C" void setRepairCostHook(void *item, int cost)
{
    TAI_NEXT(setRepairCostHook, *repairCostRef, item, anvil_prior_work(cost));
}
}

extern "C" void anvil_limit_hooks(void)
{
    const uint32_t AT = 0x40AA6;   // if (renaming == cost && renaming > 0), before if (cost >= 40) cost = 39
    static const uint8_t game[8] = {0x0B, 0xD1, 0x4F, 0x98, 0x00, 0x28, 0x08, 0xDD};
    static const uint16_t nops[4] = {0xBF00, 0xBF00, 0xBF00, 0xBF00};
    tai_module_info_t info;
    info.size = sizeof info;
    if (taiGetModuleInfo(game_module(), &info) < 0) return;
    if (sceClibMemcmp((const char *)(zeromGameText + AT), (const char *)game, sizeof game)) {
        logInfo("anvil: other game code, left alone");
        return;
    }
    repairCostRef = add_taiHookFunctionOffset(0x00217E80, (const void *)setRepairCostHook);
    if (taiInjectData(info.modid, 0, AT, nops, sizeof nops) < 0) logInfo("anvil: not patched");
}
