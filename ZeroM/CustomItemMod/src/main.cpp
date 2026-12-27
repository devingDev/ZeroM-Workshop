// CustomItemMod: adds a new item to the game.
//   Item id 1000 "zerom_gem", shown as "ZeroM Gem" (own name + description via ZeroM's string table)
//   with its own 16x16 icon (assets/zerom_gem.png, ZeroM v22+), at the end of the creative Materials tab.
//   Behaviour (own vtable): it shimmers like an enchanted item, and while you hold it, mobs and items
//   within 10 blocks are pushed away from you.
// With ZeroM v21+ (mod API v3) it is registered at game boot, right after the game creates its own
// items, so worlds that contain it load normally. After a PluginReload the item simply stays: the
// game owns it. Menu: L+Select -> Mods -> Custom Items -> "Status".
// Game v1.84 only.
//
// Everything below was read from the v1.84 eboot (IDA addresses), mostly from the diamond's
// registration in Item::staticCtor and its creative entry in UIScene_CreativeMenu::staticCtor.
#include <psp2/kernel/clib.h>
#include <psp2/kernel/modulemgr.h>
#include <stdint.h>
#include <stdlib.h>   // menuitems.h uses malloc/realloc
#include "gamemod.h"
#include "icon_zerom_gem.h"   // generated from assets/zerom_gem.png by dev.cmd (tools/png2c.py)

#define LOG(fmt, ...) sceClibPrintf("[CustomItemMod] " fmt "\n", ##__VA_ARGS__)

static ZeroMData *zeroMData = nullptr;

// ---- game addresses (IDA, v1.84) ----
static const uint32_t IDA_TEXT = 0x81000000, IDA_DATA = 0x81DA4000;

static const uint32_t FN_OPERATOR_NEW   = 0x81B06BC4;   // import stub (ARM code)
static const uint32_t FN_ITEM_CTOR      = 0x81223B02;   // Item::Item()
static const uint32_t FN_ITEM_SETICON   = 0x8122446A;   // Item* Item::setIconName(const wstring&)
static const uint32_t FN_REGISTER_ITEM  = 0x81224AD4;   // Item::registerItem(int, const wstring&, Item*)
static const uint32_t FN_ITEM_BYID      = 0x8120DBF8;   // Item* Item::byId(int), NULL when unknown
static const uint32_t FN_WSTRING_CTOR   = 0x81972508;   // std::wstring::wstring(const wchar_t*)  (16-bit chars)
static const uint32_t FN_WSTRING_DTOR   = 0x81972530;   // std::wstring::~wstring()
static const uint32_t FN_CREATIVE_ADD   = 0x81AA7968;   // MenuBuilder: add new ItemInstance(item, 1, aux)

static const uint32_t DATA_ITEMS_DIAMOND      = 0x81DA59B0;   // Items::diamond
static const uint32_t DATA_CREATIVE_MATERIALS = 0x81DDE910;   // UIScene_CreativeMenu::s_groupItems[Materials]

// Item layout (0x70 bytes, from Item::Item / setIconName / setDescriptionId / registerIcons)
static const uint32_t ITEM_SIZE        = 0x70;
static const uint32_t ITEM_MAX_STACK   = 0x10;
static const uint32_t ITEM_ICON        = 0x18;   // TextureAtlasSprite*, filled by registerIcons
static const uint32_t ITEM_BASE_TYPE   = 0x1C;
static const uint32_t ITEM_MATERIAL    = 0x20;
static const uint32_t ITEM_DESC_ID     = 0x48;   // string ids (the game's are hashes)
static const uint32_t ITEM_USE_DESC_ID = 0x4C;

// ---- this mod's item ----
static const int GEM_ITEM_ID = 1000;              // unused; valid item ids are 256..2254
static const int DIAMOND_ID = 264;
static const uint32_t STR_GEM_NAME = 0x5A4D0001;  // our own string ids ("ZM" + n), served by ZeroM
static const uint32_t STR_GEM_DESC = 0x5A4D0002;

// The game's std::wstring is 0x1C bytes (16-bit chars, 8-char inline buffer); give it room.
struct GameWString { uint32_t raw[8]; };

template <class F> static F gameFn(uint32_t ida, bool thumb = true)
{
    return reinterpret_cast<F>(zeroMData->gameTextBase + (ida - IDA_TEXT) + (thumb ? 1 : 0));
}
static void *gameData(uint32_t ida) { return reinterpret_cast<void *>(zeroMData->gameDataBase + (ida - IDA_DATA)); }
template <class T> static T &field(void *obj, uint32_t off) { return *reinterpret_cast<T *>((char *)obj + off); }
static void *itemById(int id) { return gameFn<void *(*)(int)>(FN_ITEM_BYID)(id); }

struct GameString {   // RAII around the game's wstring
    GameWString s;
    explicit GameString(const char16_t *text) { gameFn<void *(*)(GameWString *, const char16_t *)>(FN_WSTRING_CTOR)(&s, text); }
    ~GameString() { gameFn<void (*)(GameWString *)>(FN_WSTRING_DTOR)(&s); }
};

static bool createdThisLoad = false;   // true when this ZeroM session created the item (then add it to creative)

// ---- behaviour: the gem has its own vtable (a copy of Item's with two slots replaced) ----
// Item vtable (v1.84): starts at IDA 0x81D21EF8 (offset_to_top, typeinfo), address point +8, 50 slots.
static const uint32_t ITEM_VTABLE_START = 0x81D21EF8;
static const int ITEM_VTABLE_SLOTS = 50;
static const int SLOT_INVENTORY_TICK = 25;   // void inventoryTick(not_null_ptr<ItemInstance>, Level*, shared_ptr<Entity>, int slot, bool selected)
static const int SLOT_IS_FOIL = 33;          // bool isFoil(not_null_ptr<ItemInstance>)
static const double REPEL_RADIUS = 10.0;

static void *gemItem = nullptr;
static void **gemVtable = nullptr;           // address point of our copy (in game memory)

static inline double fsqrt(double x) { double r; __asm__("vsqrt.f64 %P0, %P1" : "=w"(r) : "w"(x)); return r; }
static void **itemVtable() { return reinterpret_cast<void **>(zeroMData->gameTextBase + (ITEM_VTABLE_START - IDA_TEXT) + 8); }

// Class types passed by value (not_null_ptr, shared_ptr) arrive as a pointer to the object, whose
// first word is the raw pointer (ARM C++ ABI).
static volatile int foilCalls = 0;
static bool gemIsFoil(void *self, void *itemInstance)
{
    if (foilCalls++ == 0)
        LOG("behaviour: isFoil called (the gem shimmers)");
    return true;   // always shimmers like an enchanted item
}
static volatile int tickCalls = 0, tickServerSelected = 0, tickPushed = 0;

// Every tick for each gem in an inventory. While the gem is the selected item, push nearby mobs and
// items away from its owner. Only on the server copy of the player, so the push is real game state.
static void gemInventoryTick(void *self, void *itemInstance, void *level, void *ownerRef, int slot, bool selected)
{
    if (++tickCalls % 200 == 0)   // diagnostics, a few times a minute
        LOG("behaviour: inventoryTick calls %d, held on server %d, pushes %d", tickCalls, tickServerSelected, tickPushed);
    if (!selected || !ownerRef)
        return;
    Entity *owner = *reinterpret_cast<Entity **>(ownerRef);
    if (!owner || owner != static_cast<Entity *>(zeroMData->Server))
        return;
    tickServerSelected++;
    Level *lvl = owner->getLevel();
    if (!lvl)
        return;
    const double px = owner->getX(), py = owner->getY(), pz = owner->getZ();
    for (GameSharedPtr<Entity> &sp : lvl->entities()) {   // read only: the server is mid-tick
        Entity *e = sp.ptr;
        if (!e || e == owner)
            continue;
        const double dx = e->getX() - px, dy = e->getY() - py, dz = e->getZ() - pz;
        const double d2 = dx * dx + dy * dy + dz * dz;
        if (d2 > REPEL_RADIUS * REPEL_RADIUS || d2 < 0.0001)
            continue;
        const double d = fsqrt(d2);
        const double f = 0.12 * (REPEL_RADIUS - d) / REPEL_RADIUS / d;   // stronger the closer it is
        e->push_2(dx * f, 0.03, dz * f);                                  // Entity::push(double, double, double)
        tickPushed++;
    }
}

// Give the item our vtable. The copy lives in game memory; its two slots point into this mod, so
// module_stop puts the normal Item vtable back before the mod is unloaded.
static void installBehaviour(void *item)
{
    if (!gemVtable) {
        void **orig = itemVtable() - 2;
        void **copy = gameFn<void **(*)(size_t)>(FN_OPERATOR_NEW, false)((ITEM_VTABLE_SLOTS + 2) * sizeof(void *));
        if (!copy)
            return;
        for (int i = 0; i < ITEM_VTABLE_SLOTS + 2; i++)
            copy[i] = orig[i];
        gemVtable = copy + 2;
        gemVtable[SLOT_INVENTORY_TICK] = reinterpret_cast<void *>(gemInventoryTick);
        gemVtable[SLOT_IS_FOIL] = reinterpret_cast<void *>(gemIsFoil);
    }
    field<void **>(item, 0) = gemVtable;
    gemItem = item;
}

// Create + register the item if the game doesn't have it yet. Main thread.
static void *ensureGemItem()
{
    if (void *existing = itemById(GEM_ITEM_ID)) {
        // registered earlier (before a PluginReload): the game still has it; refresh our fields
        field<uint32_t>(existing, ITEM_DESC_ID) = STR_GEM_NAME;
        field<uint32_t>(existing, ITEM_USE_DESC_ID) = STR_GEM_DESC;
        field<int>(existing, ITEM_MAX_STACK) = 64;
        installBehaviour(existing);
        return existing;
    }
    void *diamond = *reinterpret_cast<void **>(gameData(DATA_ITEMS_DIAMOND));
    if (!diamond || itemById(DIAMOND_ID) != diamond) {
        LOG("Items::diamond (%08X) doesn't match item %d: unsupported game build?", (unsigned)(uintptr_t)diamond, DIAMOND_ID);
        return nullptr;
    }

    // new Item() with the game's allocator: the game keeps it after ZeroM reloads
    void *item = gameFn<void *(*)(size_t)>(FN_OPERATOR_NEW, false)(ITEM_SIZE);
    if (!item) {
        LOG("out of memory");
        return nullptr;
    }
    gameFn<void *(*)(void *)>(FN_ITEM_CTOR)(item);
    const bool ownIcon = zeroMData->apiVersion >= 4;
    {
        // looked up in the texture atlas when it is built (game start): our own icon with ZeroM v22+
        GameString icon(ownIcon ? u"zerom_gem" : u"diamond");
        gameFn<void *(*)(void *, GameWString *)>(FN_ITEM_SETICON)(item, &icon.s);
    }
    // At boot the atlas isn't built yet (diamond's icon is NULL too; registerIcons fills ours later).
    // If it already is (created after a reload), borrow the diamond's sprite until the next game start.
    field<void *>(item, ITEM_ICON) = field<void *>(diamond, ITEM_ICON);
    field<int>(item, ITEM_BASE_TYPE) = field<int>(diamond, ITEM_BASE_TYPE);
    field<int>(item, ITEM_MATERIAL) = field<int>(diamond, ITEM_MATERIAL);
    field<uint32_t>(item, ITEM_DESC_ID) = STR_GEM_NAME;
    field<uint32_t>(item, ITEM_USE_DESC_ID) = STR_GEM_DESC;
    field<int>(item, ITEM_MAX_STACK) = 64;

    {
        GameString name(u"zerom_gem");
        gameFn<void (*)(int, GameWString *, void *)>(FN_REGISTER_ITEM)(GEM_ITEM_ID, &name.s, item);
    }
    if (itemById(GEM_ITEM_ID) != item) {
        LOG("registerItem didn't take: byId(%d) = %08X", GEM_ITEM_ID, (unsigned)(uintptr_t)itemById(GEM_ITEM_ID));
        return nullptr;
    }
    createdThisLoad = true;
    installBehaviour(item);
    LOG("registered item %d (\"zerom_gem\") at %08X", GEM_ITEM_ID, (unsigned)(uintptr_t)item);
    return item;
}

// onItemsReady: right after Item::staticCtor at boot, or next frame after a reload.
static void onItemsReady(void *)
{
    if (!ensureGemItem())
        return;
    if (!createdThisLoad)
        LOG("item %d already in the game (registered before a reload)", GEM_ITEM_ID);
}

// onCreativeReady: right after the creative lists are built, or next frame after a reload.
static void onCreativeReady(void *)
{
    void *item = ensureGemItem();
    if (!item)
        return;
    if (!createdThisLoad) {
        LOG("creative entry already exists from an earlier load");
        return;
    }
    // MenuBuilder is just { vector<const ItemBuilder*>* mItems }
    struct { void *items; uint32_t pad[3]; } builder = {gameData(DATA_CREATIVE_MATERIALS), {0, 0, 0}};
    gameFn<void (*)(void *, void *, int)>(FN_CREATIVE_ADD)(&builder, item, 0);
    LOG("added item %d to creative Materials (end of the tab)", GEM_ITEM_ID);
}

static void showStatus(void *)
{
    void *item = itemById(GEM_ITEM_ID);
    LOG("item %d: %s (%08X), icon %08X", GEM_ITEM_ID, item ? "registered" : "missing", (unsigned)(uintptr_t)item,
        item ? (unsigned)(uintptr_t)field<void *>(item, ITEM_ICON) : 0u);
}

// ---- menu ----
static Entry entries[1];
static Tab tabs[1];

static void fillMenu()
{
    tabs[0].name = (char *)"Custom Items";
    tabs[0].entries = entries;
    tabs[0].entry_count = 1;
    tabs[0].current_selected_entry = 0;
    entries[0].name = (char *)"Status";
    entries[0].func = showStatus;
    entries[0].funcArg = nullptr;
    entries[0].enabled = false;
    entries[0].isModEntry = false;
}

static GameModInfo gameModInfo = {4, (char *)"Custom Items", (char *)"Bizzy", nullptr};
static GameMod gameMod;

static void startFunction(ZeroMData *zmData)
{
    zeroMData = zmData;
    if (zmData->apiVersion < 3) {
        LOG("needs ZeroM v21+ (mod API v3); found v%u", (unsigned)zmData->apiVersion);
        return;
    }
    zmData->registerString(STR_GEM_NAME, (const uint16_t *)u"ZeroM Gem");
    zmData->registerString(STR_GEM_DESC, (const uint16_t *)u"Hold it to push mobs and items away from you.");
    if (zmData->apiVersion >= 4)
        zmData->registerItemIcon((const uint16_t *)u"zerom_gem", ZEROM_GEM);   // before the atlas is built
    zmData->onItemsReady(onItemsReady, nullptr);
    zmData->onCreativeReady(onCreativeReady, nullptr);
    LOG("loaded (ZeroM mod API v%u)", (unsigned)zmData->apiVersion);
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
    // our vtable's slots point into this module: give the item the normal Item vtable back
    if (gemItem && zeroMData)
        field<void **>(gemItem, 0) = itemVtable();
    return SCE_KERNEL_STOP_SUCCESS;
}

int _start(SceSize, const void *) __attribute__((weak, alias("module_start")));

GameMod *getGameMod() { return &gameMod; }

} // extern "C"
