/* C++ so game objects can be used as classes: serverplayer->kill(), player->tick() ...
 * Everything stays extern "C" so module_start/module_stop and the globals keep their C names
 * for the C files and the SELF exports. */
extern "C" {

#include <psp2/kernel/clib.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/registrymgr.h>
#include <psp2/system_param.h>
#include <psp2/kernel/rng.h> 
#include <psp2/power.h>
#include <psp2/ctrl.h>
#include <string.h>
#include <taihen.h>
#include <stdbool.h>
#include <stdlib.h>
#include <psp2/vshbridge.h> 
#include <dlfcn.h>
#include "log.h"
#include "hooks.h"
#include "patches.h"
#include "menu.h"
#include "navigation.h"
#include "player.h"
#include "gamemod.h"
#include "gamemodloader.h"
#include "customitem.h"


const uint32_t ZEROM_VERSION = ZEROM_BUILD_NUMBER;
// 42: gold saturation outline on the hunger bar. 41: food values, item magnet, larger disks. 40: machine and crop status under the block name, Sort with R, vein mining. 35: Processing directory, linked machine inputs and indexed services and labels.
// 34: storage guide, Quick Craft and movement options. 33: quest book, powered flight and profiling. 32: workshop panels, day, target HUD, safe controls. 31: 256 mod strings (was 64: names went missing); 30: API v9 registerService/getService, dev setblock/block take block ids 256..318; 29: API v8 getSticks + onUnload; 28: API v7 getButtons, dev peek/item/block; 27: tear-free screenshots (copied in the display hook); 26: blocks + items atlases on one 16x68 grid (544 free blocks cells); 25: dev state, waitui/waitworld, world commands (tp setblock give gamemode ...), mods/modcall, 96 hooks; 24: items atlas expansion (272 more icon cells); 23: API v5 (icons in the blocks atlas too), atlas dumps; 22: API v4 icons

static bool zeromActive = false;   // false when the game build is unsupported: nothing is hooked

uint32_t GetVersion(){ return ZEROM_VERSION; }

int _start(SceSize argc, const void *args) __attribute__((weak, alias("module_start")));
int module_start(SceSize argc, const void *args) {
	logInfo("\n\n\n\n\n\n");
	logInfo("Starting ZeroM! v: %u", ZEROM_VERSION);
	
	if (prepareHooking() != 0) {
		logInfo("ZeroM stays inactive: this game build is not supported\n");
		return SCE_KERNEL_START_SUCCESS;
	}
	zeromActive = true;



	setupHooks();
	logInfo("Hooked\n");


	doPatches();
	logInfo("Patched\n");
	
	if (!menu_draw_hooks()) {
		logInfo("Cannot start menu. Check free memory and display plugins.");
		gameModsLoaded();
		unhook();
		zeromActive = false;
		return SCE_KERNEL_START_SUCCESS;
	}
	logInfo("Menu Draw hooked\n");
	sceKernelDelayThread(5000);
	navigation_hooks();
	logInfo("Navigation hooked\n");

	addHooksCustomItem();

	logInfo("testLoadGameMod start\n");
	loadGameMods();
	gameModsLoaded();
	logInfo("testLoadGameMod end\n");

	return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize argc, const void *args) 
{
	logInfo("Stopping ZeroM!");
	if (!zeromActive)
		return SCE_KERNEL_STOP_SUCCESS;
	navigation_release_hooks();
	menu_draw_release_hooks();

	runUnloadTasks();   /* mods undo hook-dependent game state while their hooks still exist */
	unhook();
	unloadGameMods();
	menu_end();

	return SCE_KERNEL_STOP_SUCCESS;
}

} /* extern "C" */
