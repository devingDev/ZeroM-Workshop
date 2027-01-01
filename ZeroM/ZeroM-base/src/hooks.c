/* hooks.c owns the generated verification table (see offsets_50974E2C.h) */
#define ZEROM_OFFSETS_IMPLEMENTATION
#include "game_module.h"
#include "hooks.h"
#include "gamemodloader.h"
#include "gamemod.h"          /* ZeroMData / mod API version */
#include "itemicons.h"
#include "content_ids.h"
#include "modtextures.h"
#include <psp2/display.h>
#include "devstate.h"
#include "minimap_api.h"
#include "terrain_api.h"
#include "atlas_anim.h"
#include "mob_shadows.h"
#include "land_order.h"
#include "number_text_api.h"
#include "container_slots.h"
#include "unseen_mobs_api.h"
#include "rain_view_api.h"
#include "anvil_limit.h"



tai_hook_ref_t hook_refs[TOTAL_HOOKS];
SceUID hooks[TOTAL_HOOKS];
int currentHooks = 0, refusedHooks = 0;
tai_module_info_t info;
SceKernelModuleInfo extrainfo;

void (* EntityTick1)(int *param1) = NULL;

tai_hook_ref_t* playerTickHookRef; 
tai_hook_ref_t* livingEntTickHookRef; 
tai_hook_ref_t* createServerPlayerHookRef; 


const char *game_module(void)
{
	static const char *name;
	static int asked;
	if (!asked) {
		tai_module_info_t game;
		game.size = sizeof game;
		name = taiGetModuleInfo(TAI_MAIN_MODULE, &game) < 0 ? "Minecraft_Client" : TAI_MAIN_MODULE;
		asked = 1;
	}
	return name;
}

int prepareHooking(){
	info.size = sizeof(tai_module_info_t);
	if (taiGetModuleInfo(game_module(), &info) < 0) {
		logInfo("Could not get the game module info");
		return -1;
	}
	logInfo("module_nid : %08X", info.module_nid);
	logInfo("modid : %08X", info.modid);
	logInfo("exports_start : %08X", info.exports_start);
	logInfo("exports_end : %08X", info.exports_end);
	logInfo("imports_start : %08X", info.imports_start);
	logInfo("imports_end : %08X", info.imports_end);

	extrainfo.size = sizeof(SceKernelModuleInfo);
	if (sceKernelGetModuleInfo(info.modid, &extrainfo) < 0) {
		logInfo("Could not get the game segments");
		return -1;
	}
	logInfo("segments[0] : %08X %08X", extrainfo.segments[0].vaddr, extrainfo.segments[0].memsz);

	// Only one game build is supported for now. All regions share it on the final update.
	if (info.module_nid != ZEROM_BUILD_50974E2C_NID) {
		logInfo("Unsupported game build: NID %08X (supported: %08X = v1.84)", info.module_nid, ZEROM_BUILD_50974E2C_NID);
		return -1;
	}
	int bad = zerom_verify_50974E2C((const uint8_t *)extrainfo.segments[0].vaddr);
	if (bad) {
		logInfo("Game code differs from v1.84 at %s, not hooking", zerom_syms_50974E2C[bad - 1].name);
		return -1;
	}
	logInfo("Game build v1.84 verified (%u targets)", ZEROM_SYMS_50974E2C_COUNT);
	initModApi(extrainfo.segments[0].vaddr, extrainfo.segments[1].vaddr);   // mod API v2
	logInfo("mod API v%d: game text %08X data %08X", ZEROM_API_VERSION,
	        extrainfo.segments[0].vaddr, extrainfo.segments[1].vaddr);

    SceUID currentPID = sceKernelGetProcessId();
	logInfo("Process ID : %08X", currentPID);
	//sceKernelGetModuleInfo(uid, &info)
	// Entity::tick is Thumb code: the function pointer needs the Thumb bit to be callable
	int ret = module_get_offset(info.modid, 0, OFF_ENTITY_TICK | OFF_ENTITY_TICK_THUMB, &EntityTick1);
	if(ret < 0){
		logInfo("ERROR getting function ERRORCODE: %d", ret);
	}else{
		logInfo("module_get_offset: %08X    %d", (int)EntityTick1, ret);
	}
	return 0;
}

int* playerAdd;
Player* player;
tai_hook_ref_t* Player_new_REF;
void Player_new(int *a, int *b,int *c){
	logInfo("Player_new_REF begin %08X", a);
	// Not handed out here: mods on the server's thread would ask a half built player things (crash on
	// entering a world, isSneaking without its data). local_player_tick does it once the player lives.
	TAI_NEXT(Player_new, *Player_new_REF, a, b, c);
	logInfo("Player_new_REF end   %08X", a);
}
int* serverplayerAdd;
ServerPlayer* serverplayer;
tai_hook_ref_t* ServerPlayer_new_REF;
void ServerPlayer_new(int *a, int *b, int *c, int *d, int *e){
	logInfo("ServerPlayer_new_REF begin %08X", a);     // handed out by server_player_tick
	TAI_NEXT(ServerPlayer_new, *ServerPlayer_new_REF, a, b, c, d, e);
	logInfo("ServerPlayer_new_REF end   %08X", a);
	return;
}

tai_hook_ref_t* run_middle_REF;
void run_middle(void* param){
	TAI_NEXT(run_middle, *run_middle_REF, param);
	return;
}
// UILayer::render(this, w, h, viewport): records which UI scenes are open (devstate.cpp, "dev state")
tai_hook_ref_t* uilayer_render_ref;
void uilayer_render_hook(void* layer, int w, int h, int viewport){
	devstate_on_ui_layer(layer);
	TAI_NEXT(uilayer_render_hook, *uilayer_render_ref, layer, w, h, viewport);
}
// FJ_Hud::SetBossBarCount receives min(active events, 5).
static tai_hook_ref_t* boss_count_ref;
static void boss_count_hook(void* hud, int count){
    TAI_NEXT(boss_count_hook, *boss_count_ref, hud, count);
    devstate_on_boss_bars(count);
}

tai_hook_ref_t* local_player_tick_ref;
void local_player_tick(void* localplayer){
	//logInfo("local_player_tick begin %08X", localplayer);
	player = localplayer;
	playerAdd = localplayer;
	setPlayer(player);
	minimap_local_tick(player);
	unseen_mobs_tick();
	devstate_on_local_tick(player);       // devstate.cpp: snapshot for "dev state"
	TAI_NEXT(local_player_tick, *local_player_tick_ref, player);
	return;
}

// ServerPlayer::tick runs every server tick: picks up serverplayer right after a PluginReload
// reload, without re-entering the world. (On a multiplayer host this is whichever player ticked
// last; single player has only one.)
tai_hook_ref_t* server_player_tick_ref;
void server_player_tick(void* sp){
	devstate_on_server_tick();
	serverplayer = sp;
	serverplayerAdd = sp;
	setServer(sp);                               // mods: zeroMData->Server
	runServerTasks();                            // mods: zeroMData->runOnServerTick(...)
	TAI_NEXT(server_player_tick, *server_player_tick_ref, sp);
}

// Destructors (ARM C++ ABI: they return `this`). Clear our pointers so nothing uses a freed
// player after a respawn or leaving the world.
tai_hook_ref_t* server_player_dtor_ref;
void* server_player_dtor(void* sp){
    ZeroMTask leave = (ZeroMTask)getService("workshop.leave.v1");
    if (leave) leave(sp);
    ZeroMTask resetRoutes = (ZeroMTask)getService("pipez.leave.v1");
    if (resetRoutes) resetRoutes(sp);
	if (sp == (void*)serverplayer) {
		serverplayer = NULL;
		serverplayerAdd = NULL;
		setServer(NULL);
	}
	return TAI_NEXT(server_player_dtor, *server_player_dtor_ref, sp);
}
tai_hook_ref_t* local_player_dtor_ref;
void* local_player_dtor(void* lp){
	if (lp == (void*)player) {
		player = NULL;
		playerAdd = NULL;
		setPlayer(NULL);
		minimap_local_tick(NULL);
		terrain_leave();
		unseen_mobs_leave();
		devstate_on_local_tick(NULL);
	}
	return TAI_NEXT(local_player_dtor, *local_player_dtor_ref, lp);
}

// ---- mod API v3 ----
// L10N::GetString(int id): strings mods registered (custom item names) win over the game's table.
tai_hook_ref_t* l10n_get_string_ref;
const uint16_t* l10n_get_string(int id){
	const uint16_t* text = lookupModString((uint32_t)id);
	if (text)
		return text;
	return TAI_NEXT(l10n_get_string, *l10n_get_string_ref, id);
}
// MinecraftWorld_RunStaticCtors (contains Item::staticCtor): mods register their items right after.
tai_hook_ref_t* static_ctors_ref;
void static_ctors_hook(void){
	gameBeforeItems();
	TAI_NEXT(static_ctors_hook, *static_ctors_ref);
	gameItemsReadyNow();
}
// UIScene_CreativeMenu::staticCtor: mods add to the creative tabs right after.
tai_hook_ref_t* creative_static_ctor_ref;
void creative_static_ctor_hook(void){
	TAI_NEXT(creative_static_ctor_hook, *creative_static_ctor_ref);
	gameCreativeReadyNow();
}


void setupHooks(){
	logInfo("Hooking");
	Player_new_REF = add_taiHookFunctionOffset(OFF_PLAYER_CTOR, Player_new);                 // Player::Player
	ServerPlayer_new_REF = add_taiHookFunctionOffset(OFF_SERVERPLAYER_CTOR, ServerPlayer_new); // ServerPlayer::ServerPlayer
	//run_middle_REF = add_taiHookFunctionOffset(OFF_MINECRAFT_RUN_MIDDLE, run_middle);      // Minecraft::run_middle
	// MultiplayerLocalPlayer::tick (the in-game local player is a MultiplayerLocalPlayer)
	local_player_tick_ref = add_taiHookFunctionOffset(OFF_MP_LOCALPLAYER_TICK, local_player_tick);
	server_player_tick_ref = add_taiHookFunctionOffset(OFF_SERVERPLAYER_TICK, server_player_tick);   // ServerPlayer::tick
	terrain_hooks();
	atlas_anim_hooks();
	mob_shadows_hooks();
	land_order_hooks();
	number_text_hooks();
	container_slots_hooks();
	unseen_mobs_hooks();
	rain_view_hooks();
	anvil_limit_hooks();
	uilayer_render_ref = add_taiHookFunctionOffset(OFF_UILAYER_RENDER, uilayer_render_hook);         // UILayer::render (dev state)
    boss_count_ref = add_taiHookFunctionOffset(OFF_HUD_BOSS_COUNT, boss_count_hook);
	server_player_dtor_ref = add_taiHookFunctionOffset(OFF_SERVERPLAYER_DTOR, server_player_dtor);   // ServerPlayer::~ServerPlayer
	local_player_dtor_ref = add_taiHookFunctionOffset(OFF_LOCALPLAYER_DTOR, local_player_dtor);      // LocalPlayer::~LocalPlayer
	l10n_get_string_ref = add_taiHookFunctionOffset(OFF_L10N_GETSTRING, l10n_get_string);           // L10N::GetString
	static_ctors_ref = add_taiHookFunctionOffset(OFF_MINECRAFTWORLD_STATIC_CTORS, static_ctors_hook); // RunStaticCtors
	creative_static_ctor_ref = add_taiHookFunctionOffset(OFF_CREATIVE_STATIC_CTOR, creative_static_ctor_hook);
	itemicons_hooks();
	modtextures_hooks();   // mod API v6: images + worn armour textures for mods   // mod API v4: custom item icons (loadUVs / stitch / transferFromImage)


    doTestHooks();
}

void unhook(){
	logInfo("Removing hooks...");
	contentUndo();
	itemicons_unhook();
	for (int i = 0; i < currentHooks; i++){
		if (hooks[i] >= 0) taiHookRelease(hooks[i], hook_refs[i]);
	}
}

/* taiHEN chains any number of hooks on one function. Vita3K refuses the second one, so there it joins the chain here. */
static uint32_t hook_offsets[TOTAL_HOOKS];
static struct _tai_hook_user joined[24];
static int join_hook(uint32_t offset, const void *hook_func)
{
	static int count;
	if (!game_module() || count >= (int)(sizeof joined / sizeof *joined)) return 0;
	for (int i = 0; i < currentHooks; ++i) {
		if (hook_offsets[i] != offset || hooks[i] < 0) continue;
		struct _tai_hook_user *last = (struct _tai_hook_user *)hook_refs[i], *mine = &joined[count++];
		while (last->next) last = (struct _tai_hook_user *)last->next;
		mine->next = 0;
		mine->func = (void *)hook_func;
		mine->old = last->old;
		last->next = (uintptr_t)mine;
		hook_refs[currentHooks] = (tai_hook_ref_t)mine;
		hooks[currentHooks++] = 0x7FFFFFFF;
		return 1;
	}
	return 0;
}

tai_hook_ref_t* add_taiHookFunctionOffsetThumb(uint32_t offset, const void * hook_func, int thumb){
    int segidx = 0;
    if (currentHooks >= TOTAL_HOOKS) {
        ++refusedHooks;
        logInfo("no hook slot left for offset %06X (TOTAL_HOOKS %d)", (unsigned)offset, TOTAL_HOOKS);
        return NULL;
    }
	if (join_hook(offset, hook_func)) return &hook_refs[currentHooks - 1];
	hook_offsets[currentHooks] = offset;
	hooks[currentHooks] = taiHookFunctionOffset(&hook_refs[currentHooks], info.modid, segidx, offset, thumb, hook_func);
    currentHooks++;
    return &hook_refs[currentHooks-1];
}

tai_hook_ref_t* add_taiHookFunctionOffset(uint32_t offset, const void * hook_func){
    int thumb = 1;
	return add_taiHookFunctionOffsetThumb(offset, hook_func, thumb);
}

int module_get_offset(int uid, int seg, uint32_t in_off, void *out_off) {
	SceKernelModuleInfo info;
	if ((sceKernelGetModuleInfo(uid, &info) < 0) || (in_off > info.segments[seg].memsz))
		return -1;
	*(uint32_t *)out_off = (uint32_t)(info.segments[seg].vaddr + in_off);
	return 0;
}
