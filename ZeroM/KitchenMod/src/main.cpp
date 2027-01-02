#define ZEROM_WORKSHOP_RUNTIME 1
// Kitchen: new crops, and dishes made from them. EU 1.84.
#include <psp2/ctrl.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/modulemgr.h>
#include <stdint.h>
#include <stdlib.h>   // menuitems.h uses malloc/realloc
#include "gamemod.h"
#include "zerom_items.h"
#include "zerom_workshop_keys.h"
#include "static_icons.h"

extern "C" void *memset(void *d, int c, size_t n) { return sceClibMemset(d,c,n); }
extern "C" void *memcpy(void *d, const void *s, size_t n) { return sceClibMemcpy(d,s,n); }

#define LOG(fmt, ...) sceClibPrintf("[Kitchen] " fmt "\n", ##__VA_ARGS__)

#include "crops.inc"
#include "stations.inc"
#include "forge.inc"
#include "armor.inc"
#include "grove.inc"

static GameModInfo gameModInfo = {1,(char *)"Kitchen",(char *)"ZeroM",nullptr};
static GameMod gameMod;

static void onItemsReady(void *) { crops::create(); grove::create(); stations::create(); forge::create(); plate::create(); }
static void onCreativeReady(void *) { crops::creative(); grove::creative(); stations::creative(); forge::creative(); plate::creative(); }

static void startFunction(ZeroMData *data)
{
    if (data->apiVersion < 9 || !data->hookGameFunction) {
        LOG("needs ZeroM with mod API v9; found v%u",(unsigned)data->apiVersion);
        return;
    }
    zitems::init(data);
    if (!wsids::numbers) { LOG("Missing Workshop ID service"); return; }
    crops::start();
    stations::install();
    forge::install();
    grove::install();
    data->onItemsReady(onItemsReady,nullptr);
    data->onCreativeReady(onCreativeReady,nullptr);
}

extern "C" {

int module_start(SceSize, const void *)
{
    gameMod.tabs = nullptr;
    gameMod.tab_count = 0;
    workshop_keys::kitchen(&gameModInfo);
    gameMod.gameModInfo = &gameModInfo;
    gameMod.startFunction = startFunction;
    return SCE_KERNEL_START_SUCCESS;
}
int module_stop(SceSize, const void *) { return SCE_KERNEL_STOP_SUCCESS; }
int _start(SceSize, const void *) __attribute__((weak, alias("module_start")));

GameMod *getGameMod() { return &gameMod; }

} // extern "C"
