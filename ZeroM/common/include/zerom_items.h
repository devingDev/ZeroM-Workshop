#ifndef ZEROM_ITEMS_H
#define ZEROM_ITEMS_H
/* zerom_items.h: helpers for game mods that add items (Minecraft PS Vita v1.84, C++ only).
 * Header-only: every mod compiles its own copy, the ZeroM loader itself stays generic.
 *
 *   #include "gamemod.h"
 *   #include "zerom_items.h"
 *   zitems::init(zeroMData);                      // in your start function
 *   void *item = zitems::newItem();               // plain Item (or construct a tool, see NetheriteMod)
 *   zitems::setIconName(item, u"my_icon");
 *   zitems::registerItem(1010, u"my_item", item);
 *   zitems::creativeAdd(zitems::CREATIVE_MATERIALS, item);
 *
 * Every address here was read from the v1.84 eboot (IDA addresses); see ZeroM-RE for how.
 * Call registerItem from onItemsReady and creativeAdd from onCreativeReady (game main thread). */
#include <stdint.h>
#include <stddef.h>
#include "gamemod.h"
#include "item_index.h"
#include "workshop_ids.h"

namespace zitems {

static ZeroMData *zm = nullptr;   // per source file (static): call init() in every .cpp that uses these helpers
static inline void init(ZeroMData *data)
{
    zm = data;
#ifdef ZEROM_WORKSHOP_RUNTIME
    wsids::numbers = data && data->apiVersion >= 9 && data->getService ?
        static_cast<const WorkshopIds *>(data->getService(WORKSHOP_IDS_SERVICE)) : nullptr;
#endif
}

/* ---- game addresses (IDA, v1.84) ---- */
static const uint32_t IDA_TEXT = 0x81000000, IDA_DATA = 0x81DA4000;

static const uint32_t FN_OPERATOR_NEW  = 0x81B06BC4;   // import stub (ARM code)
static const uint32_t FN_ITEM_CTOR     = 0x81223B02;   // Item::Item()
static const uint32_t FN_ITEM_SETICON  = 0x8122446A;   // Item* Item::setIconName(const wstring&)
static const uint32_t FN_REGISTER_ITEM = 0x81224AD4;   // Item::registerItem(int, const wstring&, Item*)
static const uint32_t FN_ITEM_BYID     = 0x8120DBF8;   // Item* Item::byId(int), NULL when unknown
static const uint32_t FN_WSTRING_CTOR  = 0x81972508;   // std::wstring(const wchar_t*), 16-bit chars
static const uint32_t FN_WSTRING_DTOR  = 0x81972530;
static const uint32_t FN_CREATIVE_ADD  = 0x81AA7968;   // MenuBuilder: add new ItemInstance(item, 1, aux)
static const uint32_t FN_TIER_CTOR     = 0x8122507C;   // Item::Tier::Tier(level, uses, speed, damage, enchant, ordinal)

static const uint32_t ITEM_VTABLE_START = 0x81D21EF8;  // Item vtable (offset_to_top, typeinfo), address point +8
static const int ITEM_VTABLE_SLOTS = 50;

/* creative tab vectors: UIScene_CreativeMenu::s_groupItems (IDA 0x81DDE8D0 + offset) */
static const uint32_t CREATIVE_BASE = 0x81DDE8D0;
enum CreativeGroup : uint32_t {
    CREATIVE_BUILDING = 0x00, CREATIVE_DECORATION = 0x10, CREATIVE_REDSTONE = 0x20, CREATIVE_TRANSPORT = 0x30,
    CREATIVE_MATERIALS = 0x40, CREATIVE_FOOD = 0x50, CREATIVE_TOOLS = 0x60, CREATIVE_MISC = 0xB0,
};

/* Item fields (from Item::Item, setIconName, setDescriptionId, registerIcons) */
static const uint32_t ITEM_SIZE = 0x70;
static const uint32_t ITEM_MAX_STACK = 0x10, ITEM_MAX_DAMAGE = 0x14, ITEM_ICON = 0x18;
static const uint32_t ITEM_BASE_TYPE = 0x1C, ITEM_MATERIAL = 0x20;
static const uint32_t ITEM_DESC_ID = 0x48, ITEM_USE_DESC_ID = 0x4C;   // string ids (name, description)

/* Item vtable slots */
static const int SLOT_INVENTORY_TICK = 25;   // void (not_null_ptr<ItemInstance>, Level*, shared_ptr<Entity>, int slot, bool selected)
static const int SLOT_IS_FOIL = 33;          // bool (not_null_ptr<ItemInstance>)
static const int SLOT_GET_ICON_TYPE = 43;    // int (): 1 = items atlas, 0 = blocks atlas

/* ---- plumbing ---- */
template <class F> static inline F gameFn(uint32_t ida, bool thumb = true)
{
    return reinterpret_cast<F>(zm->gameTextBase + (ida - IDA_TEXT) + (thumb ? 1 : 0));
}
static inline void *gameText(uint32_t ida) { return reinterpret_cast<void *>(zm->gameTextBase + (ida - IDA_TEXT)); }
static inline void *gameData(uint32_t ida) { return reinterpret_cast<void *>(zm->gameDataBase + (ida - IDA_DATA)); }
template <class T> static inline T &field(void *obj, uint32_t off) { return *reinterpret_cast<T *>((char *)obj + off); }

struct GameWString { uint32_t raw[8]; };   // the game's std::wstring is 0x1C bytes
struct GameString {                        // RAII around a game wstring
    GameWString s;
    explicit GameString(const char16_t *text) { gameFn<void *(*)(GameWString *, const char16_t *)>(FN_WSTRING_CTOR)(&s, text); }
    ~GameString() { gameFn<void (*)(GameWString *)>(FN_WSTRING_DTOR)(&s); }
};

/* allocate with the game's operator new: the game keeps the object after ZeroM reloads */
static inline void *gameNew(size_t size) { return gameFn<void *(*)(size_t)>(FN_OPERATOR_NEW, false)(size); }

static inline void *itemById(int id) { return gameFn<void *(*)(int)>(FN_ITEM_BYID)(wsids::gameItem(id)); }

// Inverse lookup for filters, machine outputs and network storage.
static inline int itemIdOf(void *item)
{
    static ItemIdIndex ids = {};
    void *registry = gameData(0x81DC00B4);
    return wsids::localItem(ids.find(item,field<void **>(registry,0x7C),field<void **>(registry,0x80)));
}

static inline void *newItem()
{
    void *item = gameNew(ITEM_SIZE);
    if (item)
        gameFn<void *(*)(void *)>(FN_ITEM_CTOR)(item);
    return item;
}

static inline void setIconName(void *item, const char16_t *iconName)
{
    GameString s(iconName);
    gameFn<void *(*)(void *, GameWString *)>(FN_ITEM_SETICON)(item, &s.s);
}

/* true when Item::byId(id) returns the item afterwards */
static inline bool registerItem(int id, const char16_t *name, void *item)
{
    {
        GameString s(name);
        gameFn<void (*)(int, GameWString *, void *)>(FN_REGISTER_ITEM)(wsids::gameItem(id), &s.s, item);
    }
    return itemById(id) == item;
}

static inline void creativeAdd(CreativeGroup group, void *item, int aux = 0)
{
    struct { void *items; uint32_t pad[3]; } builder = {gameData(CREATIVE_BASE + group), {0, 0, 0}};
    gameFn<void (*)(void *, void *, int)>(FN_CREATIVE_ADD)(&builder, item, aux);
}

/* new Item::Tier (durability, mining speed, attack bonus, enchantability). ordinal picks the
 * vanilla tier's behaviour where the game switches on it (repair material): 3 = diamond. */
static inline void *newTier(int level, int uses, float speed, float attackBonus, int enchant, int ordinal)
{
    void *tier = gameNew(0x18);
    if (tier)
        gameFn<void *(*)(void *, int, int, float, float, int, int)>(FN_TIER_CTOR)(tier, level, uses, speed, attackBonus,
                                                                                enchant, ordinal);
    return tier;
}

/* the address point of the game's Item vtable */
static inline void **itemVtable() { return reinterpret_cast<void **>(gameText(ITEM_VTABLE_START)) + 2; }

/* copy a vtable (from its start: offset_to_top, typeinfo, slots) into game memory and return the
 * copy's address point. Replace slots, then store it at object+0. Slots pointing into your mod must
 * be undone before the mod unloads (module_stop: put the original vtable back). */
static inline void **copyVtable(void **addressPoint, int slots)
{
    void **orig = addressPoint - 2;
    void **copy = static_cast<void **>(gameNew((slots + 2) * sizeof(void *)));
    if (!copy)
        return nullptr;
    for (int i = 0; i < slots + 2; i++)
        copy[i] = orig[i];
    return copy + 2;
}

} // namespace zitems
#endif
