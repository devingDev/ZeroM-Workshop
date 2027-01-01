// Made by Bizzy
#ifndef GAMEMODINFO_H
#define GAMEMODINFO_H
#include <stdint.h>
#include "menuitems.h"
#include "player.h"

// you do NOT change this file for your mod!

/* A function ZeroM runs for a mod on the game's server tick. */
typedef void (*ZeroMTask)(void* arg);

#define ZEROM_API_VERSION 9

typedef struct {
    struct Player* Player; // the local (client) player, NULL when not in a world ("struct": valid C++ too)
    void* Server;   // the ServerPlayer (cast to ServerPlayer* in C++), NULL when not in a world

    /* ---- API v2 (ZeroM v20+): only use these when apiVersion >= 2 ---- */
    uint32_t apiVersion;
    uint32_t gameTextBase;   // runtime address of the game's code segment (IDA address - 0x81000000 + this)
    uint32_t gameDataBase;   // runtime address of the game's data segment (IDA address - 0x81DA4000 + this)
    /* Queue `task(arg)` to run once on the next ServerPlayer tick (the server thread). Use it
     * for anything that changes server state, e.g. ServerPlayer::setGameMode. Returns 0 when
     * queued, -1 when the queue is full. */
    int (*runOnServerTick)(ZeroMTask task, void* arg);

    /* ---- API v3 (ZeroM v21+): only use these when apiVersion >= 3 ---- */
    /* Make L10N::GetString(id) return `text` (16-bit chars, e.g. u"My Item"; ZeroM copies it).
     * Use your own ids for item names/descriptions (Item fields +0x48/+0x4C). Returns 0 on success.
     * Register on the startup thread. Finish replacements before the game reads the same ID.
     * ZeroM v35 copies at most 159 UTF-16 code units plus NUL. All mods share 320 IDs. */
    int (*registerString)(uint32_t id, const uint16_t* text);
    /* Run `task` once the game's item registry is built. At game boot that is right after
     * Item::staticCtor (before any world loads, so saved custom items survive); if the game is
     * already past that point (e.g. after a PluginReload), on the next frame instead.
     * Always on the game's main thread. Returns 0 when queued. */
    int (*onItemsReady)(ZeroMTask task, void* arg);
    /* Same, for the creative inventory lists (UIScene_CreativeMenu::staticCtor). */
    int (*onCreativeReady)(ZeroMTask task, void* arg);

    /* ---- API v4 (ZeroM v22+): only use these when apiVersion >= 4 ---- */
    /* Give the item texture atlas a 16x16 icon called `name` (16-bit chars, e.g. u"my_gem"; use the
     * same name in Item::setIconName). rgba: 16*16*4 bytes, R,G,B,A per pixel (copied). Call it from
     * your start function: the atlas is built during game start. Up to 64 icons in total; free cells:
     * 278 in the items atlas from ZeroM v24 (6 before), 2 in the blocks atlas. Returns the slot or -1. */
    int (*registerItemIcon)(const uint16_t* name, const uint8_t* rgba);

    /* ---- API v5 (ZeroM v23+): only use these when apiVersion >= 5 ---- */
    /* Like registerItemIcon, with a choice of atlas: 1 = items atlas (6 free cells in total),
     * 0 = blocks atlas (2 free cells; your item's getIconType() must return 0, see CustomItemMod /
     * NetheriteMod for a vtable copy that does that). */
    int (*registerItemIconEx)(const uint16_t* name, const uint8_t* rgba, int atlasType);

    /* ---- API v6 (ZeroM v24+): only use these when apiVersion >= 6 ---- */
    /* When the game loads the image `path` from the texture pack (e.g. u"armor/netherite_1"; no
     * leading '/', no extension), it gets these pixels: w*h*4 bytes, R,G,B,A (copied). Also replaces
     * the game's own images. Call it from your start function. Returns an index or -1. */
    int (*registerImage)(const uint16_t* path, const uint8_t* rgba, int width, int height);
    /* The armour item (an ArmorItem you made) is worn with the textures armor/<modelName>_1 and
     * armor/<modelName>_2 (leggings) instead of its model index's; give them with registerImage.
     * Call it from onItemsReady after creating the item. Returns an index or -1. */
    int (*registerArmorModel)(void* armorItem, const uint16_t* modelName);
    /* Run task(arg) once on the game's main thread, next frame (where the UI runs, e.g. to answer a
     * dialog). Returns 0, or -1 when the queue is full. */
    int (*runOnMainThread)(ZeroMTask task, void* arg);
    /* Hook a game function by its IDA address (Thumb code, e.g. 0x815DE500). Returns a reference:
     * call the original with ZEROM_NEXT(yourHook, ref, args...) (below). NULL on failure. ZeroM
     * releases the hook before your mod is unloaded. */
    void* (*hookGameFunction)(uint32_t idaAddress, const void* hook);

    /* ---- API v7 (ZeroM v28+): only use these when apiVersion >= 7 ---- */
    /* The buttons held right now (SCE_CTRL_* bits from psp2/ctrl.h), as the game reads them: real presses
     * and the ones `dev run "press ..."` sends. Poll it (e.g. every tick) to react to buttons while one of
     * the game's screens is open. Callable from any thread. */
    uint32_t (*getButtons)(void);

    /* ---- API v8 (ZeroM v29+): only use these when apiVersion >= 8 ---- */
    /* The analog sticks now, like getButtons: lx | ly << 8 | rx << 16 | ry << 24, each 0..255 (128 = centre;
     * y: 0 = up). Includes `dev run "stick ..."` / "rstick ..." input. */
    uint32_t (*getSticks)(void);
    /* Run task(arg) when ZeroM stops (PluginReload unload / reload), BEFORE it releases the hooks made with
     * hookGameFunction: undo game state that only works while your hooks exist. Your module_stop runs
     * later, after the hooks are gone. Returns 0, or -1 when the list is full (16). */
    int (*onUnload)(ZeroMTask task, void* arg);

    /* ---- API v9 (ZeroM v30+): only use these when apiVersion >= 9 ---- */
    /* Mods talking to each other: publish a pointer (usually a struct of functions, see
     * common/include/pipez_api.h) under a 1 to 31 byte ASCII name such as "pipez.storage".
     * Register up to 32 services at startup. Registering a name again replaces its pointer.
     * ZeroM clears the table on unload. Returns 0, or -1 for an invalid name or a full table. */
    int (*registerService)(const char* name, void* api);
    /* The pointer published under `name`, or NULL. Workshop gets first pass, then other mods.
     * Order within each pass depends on the filesystem. Look services up when you need them. */
    void* (*getService)(const char* name);
} ZeroMData;

/* Call the original of a function hooked with hookGameFunction (ref = what it returned), with the
 * same arguments as your hook:   return ZEROM_NEXT(myHook, ref, a, b, c);   (taiHEN hook chain) */
typedef struct ZeroMHookUser { uintptr_t next; void* func; void* old; } ZeroMHookUser;
#define ZEROM_NEXT(this_func, ref, ...) ({     ZeroMHookUser* zh_ = (ZeroMHookUser*)(*(uintptr_t*)(ref));     zh_->next ? ((__typeof__(&this_func))((ZeroMHookUser*)zh_->next)->func)(__VA_ARGS__)               : ((__typeof__(&this_func))zh_->old)(__VA_ARGS__); })
typedef struct {
    uint32_t version;
    char* modName;
    char* modAuthor;
    void* data;
} GameModInfo;
typedef void (*StartFunction)(ZeroMData* zeroMData);
typedef struct {
    Tab* tabs;
    int tab_count;
    int current_shown_tab;
    GameModInfo* gameModInfo;
    StartFunction startFunction;
} GameMod;



#endif
