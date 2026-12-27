// GameModeMod: switch your game mode from the ZeroM menu.
//   L+Select -> Mods -> Game Mode Switcher -> Survival / Creative / Adventure / Spectator
// Needs ZeroM v20+ (mod API v2: zeroMData->Server and runOnServerTick). Game v1.84 only.
#include <psp2/kernel/clib.h>
#include <psp2/kernel/modulemgr.h>
#include <stdint.h>
#include <stdlib.h>   // menuitems.h uses malloc/realloc
#include "gamemod.h"

#define LOG(fmt, ...) sceClibPrintf("[GameModeMod] " fmt "\n", ##__VA_ARGS__)

static ZeroMData *zeroMData = nullptr;

// GameType::SURVIVAL, CREATIVE, ADVENTURE, SPECTATOR are static pointers that
// GameType::staticCtor (0x8120387C) fills in id order: IDA 0x81DA5908 + 4*id, i.e. the game's
// data segment + 0x1908 + 4*id. A GameType's first field is its id, which we check before use.
static const uint32_t GAMETYPE_PTRS = 0x1908;

static const char *const modeNames[] = {"Survival", "Creative", "Adventure", "Spectator"};

// Runs on the server thread (ZeroM calls it from the ServerPlayer::tick hook).
// ServerPlayer::setGameMode updates abilities and broadcasts CHANGE_GAME_MODE to the client,
// the same call the game's own /gamemode command makes.
static void applyGameMode(void *arg)
{
    const int mode = (int)(intptr_t)arg;
    ServerPlayer *sp = static_cast<ServerPlayer *>(zeroMData->Server);
    if (!sp) {
        LOG("no server player (not in a world?)");
        return;
    }
    void *gameType = *reinterpret_cast<void **>(zeroMData->gameDataBase + GAMETYPE_PTRS + 4 * mode);
    if (!gameType || *static_cast<const int *>(gameType) != mode) {
        LOG("GameType %d not found (got %08X): unsupported game build?", mode, (unsigned)(uintptr_t)gameType);
        return;
    }
    sp->setGameMode(gameType);
    LOG("game mode -> %s", modeNames[mode]);
}

// Menu callback, runs on the input thread: only queue the change for the server tick.
static void onMenuEntry(void *arg)
{
    if (!zeroMData || zeroMData->apiVersion < 2 || !zeroMData->runOnServerTick) {
        LOG("needs ZeroM v20+ (mod API v2)");
        return;
    }
    if (zeroMData->runOnServerTick(applyGameMode, arg) != 0)
        LOG("task queue full, try again");
}

// ---- menu ----
static Entry entries[4];
static Tab tabs[1];

static void fillMenu()
{
    tabs[0].name = (char *)"Game Mode";
    tabs[0].entries = entries;
    tabs[0].entry_count = 4;
    tabs[0].current_selected_entry = 0;
    for (int i = 0; i < 4; i++) {
        entries[i].name = (char *)modeNames[i];
        entries[i].func = onMenuEntry;
        entries[i].funcArg = (void *)(intptr_t)i;   // GameType id
        entries[i].enabled = false;
        entries[i].isModEntry = false;
    }
}

static GameModInfo gameModInfo = {
    1,                              // version
    (char *)"Game Mode Switcher",   // name
    (char *)"Bizzy",                // author
    nullptr,
};
static GameMod gameMod;

static void startFunction(ZeroMData *zmData)
{
    zeroMData = zmData;
    if (zmData->apiVersion >= 2)
        LOG("loaded (ZeroM mod API v%u, game data at %08X)", (unsigned)zmData->apiVersion, (unsigned)zmData->gameDataBase);
    else
        LOG("loaded, but ZeroM is too old (needs v20+): menu entries will do nothing");
}

extern "C" {

int module_start(SceSize, const void *)
{
    fillMenu();
    gameMod.tabs = tabs;
    gameMod.tab_count = 1;
    gameMod.current_shown_tab = 0;
    gameMod.gameModInfo = &gameModInfo;
    gameMod.startFunction = startFunction;
    return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize, const void *)
{
    return SCE_KERNEL_STOP_SUCCESS;
}

int _start(SceSize, const void *) __attribute__((weak, alias("module_start")));

GameMod *getGameMod() { return &gameMod; }

} // extern "C"
