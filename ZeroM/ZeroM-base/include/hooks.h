#ifndef HOOKS_H
#define HOOKS_H
#include <psp2/kernel/clib.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2common/kernel/threadmgr.h> 
#include <psp2/kernel/threadmgr.h> 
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
#include "player.h"
#include "log.h"
#include "testhooks.h"
#include "offsets_50974E2C.h"

#define TAI_NEXT(this_func, hook, ...) ({ \
  (((struct _tai_hook_user *)hook)->next) != 0 ? \
    ((__typeof__(&this_func))((struct _tai_hook_user *)((struct _tai_hook_user *)hook)->next)->func)(__VA_ARGS__) \
  : \
    ((__typeof__(&this_func))((struct _tai_hook_user *)hook)->old)(__VA_ARGS__) \
  ; \
})




#define TOTAL_HOOKS 192   /* ZeroM and every mod's hookGameFunction: 101 with all eight mods of Workshop 73. The log tells */
extern tai_hook_ref_t hook_refs[TOTAL_HOOKS];
extern SceUID hooks[TOTAL_HOOKS];
extern int currentHooks, refusedHooks;
extern tai_module_info_t info;


/* Reads the game module info and checks the build. Returns 0 when the game is the supported
 * build (v1.84, NID 0x50974E2C) and every hook target matches; otherwise nothing may be hooked. */
int prepareHooking();
void setupHooks();
void unhook();
/* Called from the MultiplayerLocalPlayer::tick hook before the game's tick (defined in user.cpp). */
/* Called from the ServerPlayer::tick hook before the game's tick (defined in user.cpp). */
tai_hook_ref_t* add_taiHookFunctionOffsetThumb(uint32_t offset, const void * hook_func, int thumb);
tai_hook_ref_t* add_taiHookFunctionOffset(uint32_t offset, const void * hook_func);



int module_get_offset(int uid, int seg, uint32_t in_off, void *out_off);


extern int* playerAdd;
extern Player* player;

extern int* serverplayerAdd;
extern ServerPlayer* serverplayer;







#endif