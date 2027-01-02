#define ZEROM_WORKSHOP_RUNTIME 1
// ExtrasMod: small quality-of-life features, each switchable in the ZeroM menu
// Hold Select and tap L, then open Extras. The switches persist across worlds.
// Notices, time of day, movement assists, axe and vein harvesting, sorting,
// item magnet, food values, hand refill, spawn check and inventory protection.
// Every message box the game opens is logged with its ids ("[ExtrasMod] dialog title ... text ..."),
// so more dialogs can be added to DIALOGS below (title/text ids, which option to choose).
// Settings: ux0:data/zerom/extras.txt. Always Day needs a matching Workshop loader.
#include <psp2/kernel/clib.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/ctrl.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <stdint.h>
#include <stdlib.h>   // menuitems.h uses malloc/realloc
#include "gamemod.h"
#include "zerom_daylight.h"
#include "zerom_items.h"
#include "settings.h"

// With -nostdlib the compiler's aggregate clearing calls need a local
// implementation. In particular the tree survey starts with empty tags.
extern "C" void *memset(void *d, int c, size_t n) { return sceClibMemset(d, c, n); }

#define LOG(fmt, ...) sceClibPrintf("[ExtrasMod] " fmt "\n", ##__VA_ARGS__)

static ZeroMData *zm = nullptr;

#include "movement.inc"
#include "tree.inc"
#include "vein_drops.inc"
#include "keep_inventory.inc"
#include "sort.inc"
#include "magnet.inc"
#include "food_info.inc"
#include "item_text.inc"

// ---- message boxes (v1.84) ----
// UIController::RequestMessageBox(ui, titleId, textId, const uint32_t *optionIds, int optionCount, int pad,
//                                 callback, callbackParam, ?, bool). The callback gets a
// C4JStorage::EMessageResult: 3 cancelled, 4 first option, 5 second option, ...
static const uint32_t FN_REQUEST_MESSAGE_BOX = 0x815DE500;
static const int RESULT_FIRST_OPTION = 4;
typedef int (*MessageCallback)(void *param, int pad, int result);

struct DialogRule {
    int feature;            // on/off switch
    uint32_t title, text;   // string ids (hashes) of the dialog, from the log
    int option;             // option to choose: 0 first, 1 second
};
static const DialogRule DIALOGS[] = {
    // "Currently not signed in." -> "Continue playing offline" (option 0 "Connect" would open the sign-in)
    {F_SKIP_PSN, 0x8A21894B, 0xB837024E, 1},
};
static const int NUM_DIALOGS = sizeof(DIALOGS) / sizeof(DIALOGS[0]);

// ---- answering a dialog: next frame on the main thread (not inside the menu's own button handler) ----
struct Pending {
    MessageCallback cb;
    void *param;
    int pad, option;
    const char *name;
};
static Pending pending;
static volatile bool hasPending = false;

static void answerTask(void *)
{
    Pending p = pending;
    hasPending = false;
    LOG("%s: answered with option %d", p.name, p.option + 1);
    if (p.cb)
        p.cb(p.param, p.pad, RESULT_FIRST_OPTION + p.option);
}

static void *msgBoxRef = nullptr;
static int msgBoxHook(void *ui, uint32_t title, uint32_t text, const uint32_t *options, int count, int pad,
                      MessageCallback cb, void *param, int a8, int a9)
{
    LOG("dialog title %08X text %08X, %d option(s) %08X %08X, callback %08X", (unsigned)title, (unsigned)text, count,
        count > 0 && options ? (unsigned)options[0] : 0, count > 1 && options ? (unsigned)options[1] : 0,
        cb ? (unsigned)((uintptr_t)cb - zm->gameTextBase + 0x81000000u) : 0);
    for (int i = 0; i < NUM_DIALOGS; i++) {
        const DialogRule &r = DIALOGS[i];
        if (!featureEnabled(r.feature) || r.title != title || r.text != text || r.option >= count || hasPending)
            continue;
        pending = {cb, param, pad, r.option, FEATURES[r.feature].name};
        hasPending = true;
        if (zm->runOnMainThread(answerTask, nullptr) == 0)
            return 0;   // never shown
        hasPending = false;   // queue full: show it after all
    }
    return ZEROM_NEXT(msgBoxHook, msgBoxRef, ui, title, text, options, count, pad, cb, param, a8, a9);
}

// ---- the autosave notice at game start: its own scene, UIScene_SaveMessage (v1.84) ----
// getMoviePath (r0 = returned wstring, r1 = this) runs when the scene is created.
// The next main-thread pass calls handlePress(this, control 0 = OK) once.
static const uint32_t FN_SAVEMESSAGE_GETMOVIEPATH = 0x816AC9D2;
static const uint32_t FN_SAVEMESSAGE_HANDLEPRESS = 0x816ACA4C;   // (this, int controlId, int childId)
static void *saveMsgRef = nullptr;
static void *saveMsgScene = nullptr;

static void pressOkTask(void *)
{
    if (!saveMsgScene)
        return;
    void *scene = saveMsgScene;
    saveMsgScene = nullptr;
    LOG("%s: pressed OK", FEATURES[F_SKIP_AUTOSAVE].name);
    reinterpret_cast<void (*)(void *, int, int)>(zm->gameTextBase + (FN_SAVEMESSAGE_HANDLEPRESS - 0x81000000u) + 1)(
        scene, 0, 0);
}

static void *saveMsgMoviePathHook(void *ret, void *self)
{
    void *r = ZEROM_NEXT(saveMsgMoviePathHook, saveMsgRef, ret, self);
    if (featureEnabled(F_SKIP_AUTOSAVE) && self && !saveMsgScene) {
        saveMsgScene = self;
        if (zm->runOnMainThread(pressOkTask, nullptr) != 0)
            saveMsgScene = nullptr;
    }
    return r;
}

// ---- settings (ux0:data/zerom/extras.txt: "<name>=0|1" lines) ----
static const char *SETTINGS = "ux0:data/zerom/extras.txt";

static void saveSettings()
{
    char lines[640];
    int n = formatSettings(lines, sizeof lines);
    if (!n) {
        LOG("Extras settings are too long");
        return;
    }
    sceIoMkdir("ux0:data/zerom", 0777);   // (fails harmlessly when it exists)
    SceUID fd = sceIoOpen(SETTINGS, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
    if (fd < 0) {
        LOG("Could not open Extras settings");
        return;
    }
    if (sceIoWrite(fd, lines, n) != n)
        LOG("Could not save all Extras settings");
    sceIoClose(fd);
}

static void loadSettings()
{
    char buf[640];
    SceUID fd = sceIoOpen(SETTINGS, SCE_O_RDONLY, 0);
    if (fd < 0)
        return;   // first start: defaults
    int n = sceIoRead(fd, buf, sizeof(buf) - 1);
    sceIoClose(fd);
    if (n <= 0)
        return;
    buf[n] = 0;
    readSettings(buf);
}

static void *gameAt(uint32_t ida) { return reinterpret_cast<void *>(zm->gameDataBase + (ida - 0x81DA4000u)); }
#include "volumes.inc"
#include "extras_menu.inc"
#include "harvest.h"
#include "harvest.inc"
#include "refill.inc"
#include "hands.inc"
#include "cursor.inc"
#include "spawn_check.inc"
#include "nap.inc"

namespace movement { static void afterStep(Player *player) { spawnCheck::tick(player); hands::chew(player); } }

static GameModInfo gameModInfo = {1, (char *)"Extras", (char *)"ZeroM", nullptr};
static GameMod gameMod;

static void startFunction(ZeroMData *data)
{
    if (data->apiVersion < 6 || !data->hookGameFunction || !data->runOnMainThread) {
        LOG("needs ZeroM v24+ (mod API v6); found v%u", (unsigned)data->apiVersion);
        return;
    }
    zm = data;
    zitems::init(data);
    if (!wsids::numbers) { LOG("Missing Workshop ID service"); return; }
    msgBoxRef = zm->hookGameFunction(FN_REQUEST_MESSAGE_BOX, (const void *)msgBoxHook);
    saveMsgRef = zm->hookGameFunction(FN_SAVEMESSAGE_GETMOVIEPATH, (const void *)saveMsgMoviePathHook);
    bool motionReady = movement::install();
    bool treeReady = tree::install();
    if (treeReady) harvest::connect();
    if (treeReady && !vein::installDrops()) LOG("vein drops stay where the ore was");
    bool keepReady = keepInventory::install();
    bool dayReady = alwaysDay::install();
    if (!nap::install()) LOG("beds stay as they are by day");
    bool sortReady = sorting::install();
    bool magnetReady = magnet::install();
    bool foodReady = foodInfo::install();
    foodInfo::describeItem = itemText::add;
    // ZeroM reads and draws the minimap, this is only its switch.
    bool mapReady = zm->apiVersion >= 9 && zm->registerService &&
                    zm->registerService("extras.minimap.v1", &FEATURES[F_MINIMAP].on) == 0;
    bool infoReady = zm->apiVersion >= 9 && zm->registerService &&
                     zm->registerService("extras.mapInfo.v1", &FEATURES[F_MAP_INFO].on) == 0;
    if (!refill::install()) LOG("a thrown last item is refilled too");
    if (!hands::install()) LOG("wheel, torch, eat, put away, aim or warning not connected");
    bool spawnsReady = spawnCheck::install();
    if (!cursor::install()) LOG("the D-pad needs a lit slot in bags and chests");
    // The same for leaving out buried land.
    bool landReady = zm->apiVersion >= 9 && zm->registerService &&
                     zm->registerService("extras.terrain.v1", &FEATURES[F_TERRAIN].on) == 0;
    if (zm->apiVersion >= 9 && zm->registerService && zm->registerService("extras.dreams.v1", &FEATURES[F_DREAMS].on) < 0) LOG("the dream switch is not connected");
    if (zm->apiVersion >= 9 && zm->registerService &&     // read by Mekanism
        (zm->registerService("extras.suitVision.v1", &FEATURES[F_SUIT_VISION].on) < 0 ||
         zm->registerService("extras.suitSpeed.v1", &FEATURES[F_SUIT_SPEED].on) < 0))
        LOG("MekaSuit switches unavailable");
    if (!volumes::install()) LOG("Volume bars unavailable");
    LOG("loaded: %s, %s%s", FEATURES[0].label, FEATURES[1].label, msgBoxRef && saveMsgRef ? "" : " (a hook FAILED)");
    LOG("%s, %s%s, %s%s", FEATURES[F_SPRINT].label, FEATURES[F_JUMP].label,
        motionReady ? "" : " (movement hook FAILED)", FEATURES[F_TREE].label,
        treeReady ? "" : " (tree hook FAILED)");
    LOG("%s%s, %s%s", FEATURES[F_KEEP_INVENTORY].label, keepReady ? "" : " (hook FAILED)",
        FEATURES[F_ALWAYS_DAY].label, dayReady ? "" : " (service FAILED)");
    LOG("%s%s, %s%s", FEATURES[F_SORT].label, sortReady ? "" : " (service FAILED)",
        FEATURES[F_VEIN].label, treeReady ? "" : " (hook FAILED)");
    LOG("%s%s, %s%s", FEATURES[F_MAGNET].label, magnetReady ? "" : " (hook FAILED)",
        FEATURES[F_FOOD].label, foodReady ? "" : " (hook or service FAILED)");
    LOG("%s%s, %s%s", FEATURES[F_MINIMAP].label, mapReady ? "" : " (service FAILED)",
        FEATURES[F_TERRAIN].label, landReady ? "" : " (service FAILED)");
    LOG("%s, %s%s, %s%s", FEATURES[F_REFILL].label, FEATURES[F_MAP_INFO].label, infoReady ? "" : " (service FAILED)",
        FEATURES[F_SPAWNS].label, spawnsReady ? "" : " (service FAILED)");
}

extern "C" {

int module_start(SceSize, const void *)
{
    loadSettings();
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
    return SCE_KERNEL_STOP_SUCCESS;   // ZeroM releases our hook before unloading us
}

int _start(SceSize, const void *) __attribute__((weak, alias("module_start")));

GameMod *getGameMod() { return &gameMod; }

} // extern "C"
