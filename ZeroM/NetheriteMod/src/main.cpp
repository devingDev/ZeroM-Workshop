// NetheriteMod: Netherite ingot, tools and armour for Minecraft PS Vita v1.84.
//   Tools: the game's own classes (SwordItem, PickaxeItem, ...) on a new Item::Tier: level 4,
//   2031 uses, enchantability 15 (Java Edition values).
//   Armour: the game's ArmorItem on a new ArmorMaterial "netherite": durability 37, protection
//   3/6/8/3, toughness 3, enchantability 15 (Java values), worn with the Java netherite textures.
//   Creative inventory: tools + armour at the end of Tools & Combat, the ingot at the end of Materials.
//   Crafting (no ancient debris / smithing table on the Vita, so):
//     Netherite Scrap  = Diamond surrounded by 8 Nether Quartz          (crafting table)
//     Netherite Ingot  = 4 Netherite Scrap + 4 Gold Ingots (shapeless, Java's recipe)
//     Netherite X      = Diamond X + Netherite Ingot (shapeless; replaces the smithing table)
//   Crafting menu: tools/armour cycle after diamond in their slots (Tools & Weapons, Armour; left stick
//   up/down cycles a slot); scrap + ingot share the last slot of Tools & Weapons. A slot groups the
//   recipes whose results have the same base type (Item +0x1C, 0 = a slot per recipe), a tab has at
//   most 12 slots (more are dropped).
//   Ancient Debris (debris.cpp): block 253, generated in the Nether, smelts into Netherite Scrap.
//   Images: assets/*.png from the Java Edition 1.16.5 client (Mojang's textures: keep them private),
//   item ids 1001..1011.
// Needs ZeroM v24+ (mod API v6: big items atlas, registerImage, registerArmorModel).
#include <psp2/kernel/clib.h>
#include <psp2/kernel/modulemgr.h>
#include <stdint.h>
#include <stdlib.h>   // menuitems.h uses malloc/realloc
#include "gamemod.h"
#include "zerom_items.h"
#include "netherite_icons.h"   // generated from assets/*.png by dev.cmd (tools/png2c.py)
#include "debris.h"            // Ancient Debris: block, nether generation, smelting

#define LOG(fmt, ...) sceClibPrintf("[NetheriteMod] " fmt "\n", ##__VA_ARGS__)

using namespace zitems;

// our string ids ("ZN" + n), served by ZeroM's string table
enum : uint32_t {
    STR_INGOT = 0x5A4E0001, STR_INGOT_DESC, STR_SWORD, STR_SHOVEL, STR_PICKAXE, STR_AXE, STR_HOE,
    STR_HELMET, STR_CHESTPLATE, STR_LEGGINGS, STR_BOOTS, STR_SCRAP, STR_SCRAP_DESC,
};

// ---- tools ----
struct ToolDef {
    int id;
    const char16_t *regName, *displayName;   // regName is also the icon name
    uint32_t strId;
    uint32_t ctor, size;   // the game's class constructor (this, const Tier*) and object size
    int diamondId;         // copy description, type and material from the diamond version
    const uint8_t *icon;
};
static const ToolDef TOOLS[] = {
    {1002, u"netherite_sword",   u"Netherite Sword",   STR_SWORD,   0x8144BD08, 0x78, 276, NETHERITE_SWORD},
    {1003, u"netherite_shovel",  u"Netherite Shovel",  STR_SHOVEL,  0x813C5168, 0x88, 277, NETHERITE_SHOVEL},
    {1004, u"netherite_pickaxe", u"Netherite Pickaxe", STR_PICKAXE, 0x81360096, 0x88, 278, NETHERITE_PICKAXE},
    {1005, u"netherite_axe",     u"Netherite Axe",     STR_AXE,     0x810134C4, 0x88, 279, NETHERITE_AXE},
    {1006, u"netherite_hoe",     u"Netherite Hoe",     STR_HOE,     0x81225138, 0x78, 293, NETHERITE_HOE},
};
static const int NUM_TOOLS = sizeof(TOOLS) / sizeof(TOOLS[0]);

// ---- armour (v1.84: ArmorItem::staticCtor, Item::staticCtor) ----
static const uint32_t FN_ARMOR_MATERIAL_CTOR = 0x810108F0;  // (this, const wstring& name, int durability,
                                                            //  const int* protection, int enchant, SoundEvent*, float toughness)
static const uint32_t ARMOR_MATERIAL_SIZE = 0x30;           // keeps the protection pointer: must stay valid
static const uint32_t FN_ARMOR_ITEM_CTOR = 0x81010826;      // (this, ArmorMaterial*, int modelIndex, EquipmentSlot*)
static const uint32_t ARMOR_ITEM_SIZE = 0x8C;
static const uint32_t DIAMOND_PROTECTION = 0x81C8BF30;      // const int[4] {feet 3, legs 6, chest 8, head 3}: netherite's too
static const uint32_t SOUND_EQUIP_DIAMOND = 0x81DA6628;     // SoundEvent* (data)
static const uint32_t SLOT_HEAD = 0x81DA58A4, SLOT_CHEST = 0x81DA58A0, SLOT_LEGS = 0x81DA589C, SLOT_FEET = 0x81DA5898;
static const int MODEL_DIAMOND = 3;   // model index (cloth chain iron diamond gold turtle); ZeroM swaps the texture

struct ArmorDef {
    int id;
    const char16_t *regName, *displayName;   // regName is also the icon name
    uint32_t strId, slot;
    int diamondId;
    const uint8_t *icon;
};
static const ArmorDef ARMOR[] = {
    {1007, u"netherite_helmet",     u"Netherite Helmet",     STR_HELMET,     SLOT_HEAD,  310, NETHERITE_HELMET},
    {1008, u"netherite_chestplate", u"Netherite Chestplate", STR_CHESTPLATE, SLOT_CHEST, 311, NETHERITE_CHESTPLATE},
    {1009, u"netherite_leggings",   u"Netherite Leggings",   STR_LEGGINGS,   SLOT_LEGS,  312, NETHERITE_LEGGINGS},
    {1010, u"netherite_boots",      u"Netherite Boots",      STR_BOOTS,      SLOT_FEET,  313, NETHERITE_BOOTS},
};
static const int NUM_ARMOR = sizeof(ARMOR) / sizeof(ARMOR[0]);

static const int INGOT_ID = 1001;
static const int SCRAP_ID = 1011;
static const int IRON_INGOT_ID = 265, GOLD_INGOT_ID = 266, DIAMOND_ID = 264, QUARTZ_ID = 406;

// ---- crafting (v1.84 Recipes; 4J argument lists: the type string says what follows, one letter per
//      argument: s pattern row, c key char, i Item*, t Tile*, z ItemInstance*, g crafting menu group,
//      e.g. u"ssscicig". Groups: 'T' tools & weapons, 'A' armour, 'F' food, 'D' decoration/materials,
//      'S' structures) ----
static const uint32_t RECIPES_INSTANCE = 0x81DA6570;      // Recipes* (data), made in RunStaticCtors
static const uint32_t FN_ADD_SHAPED = 0x813AB3FC;         // (Recipes*, ItemInstance* result, const wchar_t* types, ...)
static const uint32_t FN_ADD_SHAPELESS = 0x813AB91C;      // same arguments
static const uint32_t FN_BUILD_INGREDIENTS = 0x813AD1D8;  // (Recipes*): rebuilds the crafting menu's recipe lists
static const uint32_t FN_ITEMINSTANCE_CTOR = 0x8120DB44;  // (this, Item*, count, aux) (0x8120D90E is the Tile* one)
static const uint32_t ITEMINSTANCE_SIZE = 0x48;
typedef void (*AddRecipeFn)(void *recipes, void *result, const char16_t *types, ...);

static void *netheriteTier = nullptr;
static void *netheriteMaterial = nullptr;
static void *ingot = nullptr;
static void *tools[NUM_TOOLS];
static void *armor[NUM_ARMOR];
static bool createdThisLoad = false;   // only then add creative entries (no duplicates after a reload)

// copy icon (if the atlas is already built), creative type/material and use text from a vanilla item
static void likeVanilla(void *item, void *vanilla, uint32_t nameId)
{
    field<void *>(item, ITEM_ICON) = field<void *>(vanilla, ITEM_ICON);
    field<int>(item, ITEM_BASE_TYPE) = field<int>(vanilla, ITEM_BASE_TYPE);
    field<int>(item, ITEM_MATERIAL) = field<int>(vanilla, ITEM_MATERIAL);
    field<uint32_t>(item, ITEM_DESC_ID) = nameId;
    field<uint32_t>(item, ITEM_USE_DESC_ID) = field<uint32_t>(vanilla, ITEM_USE_DESC_ID);
}

static void *makeIngot()
{
    if (void *existing = itemById(INGOT_ID))   // still there from before a PluginReload
        return existing;
    void *iron = itemById(IRON_INGOT_ID);
    void *item = newItem();
    if (!item || !iron)
        return nullptr;
    setIconName(item, u"netherite_ingot");
    likeVanilla(item, iron, STR_INGOT);   // base type "ingot": shares one crafting menu slot with the scrap
    field<uint32_t>(item, ITEM_USE_DESC_ID) = STR_INGOT_DESC;
    if (!registerItem(INGOT_ID, u"netherite_ingot", item)) {
        LOG("registering the ingot failed");
        return nullptr;
    }
    createdThisLoad = true;
    return item;
}

static void *makeScrap()
{
    if (void *existing = itemById(SCRAP_ID))
        return existing;
    void *iron = itemById(IRON_INGOT_ID);
    void *item = newItem();
    if (!item || !iron)
        return nullptr;
    setIconName(item, u"netherite_scrap");
    likeVanilla(item, iron, STR_SCRAP);
    field<uint32_t>(item, ITEM_USE_DESC_ID) = STR_SCRAP_DESC;
    if (!registerItem(SCRAP_ID, u"netherite_scrap", item)) {
        LOG("registering the scrap failed");
        return nullptr;
    }
    createdThisLoad = true;
    return item;
}

static void *itemInstance(void *item, int count)
{
    void *ii = gameNew(ITEMINSTANCE_SIZE);
    if (ii)
        gameFn<void *(*)(void *, void *, int, int)>(FN_ITEMINSTANCE_CTOR)(ii, item, count, 0);
    return ii;
}

// once per game start (recipes stay in the game over a PluginReload)
static void addRecipes(void *scrap)
{
    void *recipes = *static_cast<void **>(gameData(RECIPES_INSTANCE));
    void *quartz = itemById(QUARTZ_ID), *gold = itemById(GOLD_INGOT_ID), *diamond = itemById(DIAMOND_ID);
    if (!recipes || !scrap || !ingot || !quartz || !gold || !diamond) {
        LOG("recipes not added (recipes %08X)", (unsigned)(uintptr_t)recipes);
        return;
    }
    AddRecipeFn shaped = gameFn<AddRecipeFn>(FN_ADD_SHAPED), shapeless = gameFn<AddRecipeFn>(FN_ADD_SHAPELESS);
    int n = 0;
    shaped(recipes, itemInstance(scrap, 1), u"ssscicig", u"QQQ", u"QDQ", u"QQQ", (int)u'Q', quartz, (int)u'D', diamond,
           (int)u'T');
    shapeless(recipes, itemInstance(ingot, 1), u"iiiiiiiig", scrap, scrap, scrap, scrap, gold, gold, gold, gold, (int)u'T');
    n += 2;
    for (int i = 0; i < NUM_TOOLS; i++)
        if (tools[i] && itemById(TOOLS[i].diamondId)) {
            shapeless(recipes, itemInstance(tools[i], 1), u"iig", itemById(TOOLS[i].diamondId), ingot, (int)u'T');
            n++;
        }
    for (int i = 0; i < NUM_ARMOR; i++)
        if (armor[i] && itemById(ARMOR[i].diamondId)) {
            shapeless(recipes, itemInstance(armor[i], 1), u"iig", itemById(ARMOR[i].diamondId), ingot, (int)u'A');
            n++;
        }
    gameFn<void (*)(void *)>(FN_BUILD_INGREDIENTS)(recipes);   // so the crafting menu lists them
    LOG("%d crafting recipes added", n);
}

static void *makeTool(const ToolDef &t)
{
    if (void *existing = itemById(t.id))
        return existing;
    void *diamond = itemById(t.diamondId);
    if (!diamond || !netheriteTier) {
        LOG("diamond item %d missing: unsupported game build?", t.diamondId);
        return nullptr;
    }
    void *item = gameNew(t.size);
    if (!item)
        return nullptr;
    gameFn<void *(*)(void *, void *)>(t.ctor)(item, netheriteTier);   // e.g. new SwordItem(tier)
    setIconName(item, t.regName);
    likeVanilla(item, diamond, t.strId);
    if (!registerItem(t.id, t.regName, item)) {
        LOG("registering %d failed", t.id);
        return nullptr;
    }
    createdThisLoad = true;
    return item;
}

static void *newArmorMaterial()
{
    void *m = gameNew(ARMOR_MATERIAL_SIZE);
    if (!m)
        return nullptr;
    GameString name(u"netherite");
    void *sound = *static_cast<void **>(gameData(SOUND_EQUIP_DIAMOND));
    gameFn<void *(*)(void *, GameWString *, int, const int *, int, void *, float)>(FN_ARMOR_MATERIAL_CTOR)(
        m, &name.s, 37, static_cast<const int *>(gameText(DIAMOND_PROTECTION)), 15, sound, 3.0f);
    return m;
}

static void *makeArmor(const ArmorDef &a)
{
    if (void *existing = itemById(a.id))
        return existing;
    void *diamond = itemById(a.diamondId);
    if (!diamond || !netheriteMaterial) {
        LOG("diamond item %d missing: unsupported game build?", a.diamondId);
        return nullptr;
    }
    void *item = gameNew(ARMOR_ITEM_SIZE);
    if (!item)
        return nullptr;
    void *slot = *static_cast<void **>(gameData(a.slot));
    gameFn<void *(*)(void *, void *, int, void *)>(FN_ARMOR_ITEM_CTOR)(item, netheriteMaterial, MODEL_DIAMOND, slot);
    setIconName(item, a.regName);
    likeVanilla(item, diamond, a.strId);
    if (!registerItem(a.id, a.regName, item)) {
        LOG("registering %d failed", a.id);
        return nullptr;
    }
    createdThisLoad = true;
    return item;
}

// right after Item::staticCtor at game start (or next frame after a reload); main thread
static void onItemsReady(void *)
{
    if (!itemById(TOOLS[0].id))
        netheriteTier = newTier(4, 2031, 6.0f, 67.0f, 15, 3);
    if (!itemById(ARMOR[0].id))
        netheriteMaterial = newArmorMaterial();
    ingot = makeIngot();
    void *scrap = makeScrap();
    int tl = 0, ar = 0;
    for (int i = 0; i < NUM_TOOLS; i++)
        tl += (tools[i] = makeTool(TOOLS[i])) != nullptr;
    for (int i = 0; i < NUM_ARMOR; i++)
        if ((armor[i] = makeArmor(ARMOR[i])) != nullptr) {
            zm->registerArmorModel(armor[i], (const uint16_t *)u"netherite");   // worn: armor/netherite_1/_2
            ar++;
        }
    LOG("%s: ingot %08X, %d/%d tools, %d/%d armour", createdThisLoad ? "registered" : "already in the game",
        (unsigned)(uintptr_t)ingot, tl, NUM_TOOLS, ar, NUM_ARMOR);
    void *debrisItem = debrisCreate();
    if (createdThisLoad) {
        addRecipes(scrap);
        debrisRecipes(scrap);
    }
    if (debrisItem)
        debrisHooks(zm);
}

static void onCreativeReady(void *)
{
    if (!createdThisLoad)
        return;   // entries exist from an earlier load
    if (ingot)
        creativeAdd(CREATIVE_MATERIALS, ingot);
    if (void *scrap = itemById(SCRAP_ID))
        creativeAdd(CREATIVE_MATERIALS, scrap);
    if (void *d = debrisItemPtr())
        creativeAdd(CREATIVE_BUILDING, d);
    for (int i = 0; i < NUM_TOOLS; i++)
        if (tools[i])
            creativeAdd(CREATIVE_TOOLS, tools[i]);
    for (int i = 0; i < NUM_ARMOR; i++)
        if (armor[i])
            creativeAdd(CREATIVE_TOOLS, armor[i]);
    LOG("added to the creative inventory (Materials, Tools & Combat)");
}

// ---- dev helper: travel like standing in a nether portal. Entity::handleInsidePortal(const BlockPos&)
//      (vtable +0x1CC) only marks the player as inside a portal; the game's own tick then changes the
//      dimension (Overworld <-> Nether) at a safe point and builds a portal at the arrival point. The
//      mark is cleared every tick, so it is set for ~100 server ticks (survival needs 80). ----
static int portalTicks = 0;
static void portalTask(void *)
{
    void *sp = zm ? zm->Server : nullptr;
    if (!sp) {
        LOG("not in a world");
        portalTicks = 0;
        return;
    }
    uint32_t pos[3];
    gameFn<void *(*)(void *, int, int, int)>(0x8105D7FC)(pos, (int)field<double>(sp, 0x118),   // BlockPos(x, y, z)
                                                         (int)field<double>(sp, 0x120), (int)field<double>(sp, 0x128));
    reinterpret_cast<void (*)(void *, void *)>((*static_cast<void ***>(sp))[0x1CC / 4])(sp, pos);
    if (--portalTicks > 0)
        zm->runOnServerTick(portalTask, nullptr);
}
static void usePortal(void *)
{
    if (!zm || portalTicks > 0)
        return;
    portalTicks = 100;
    if (zm->runOnServerTick(portalTask, nullptr) != 0)
        portalTicks = 0;
    LOG("travelling through a nether portal...");
}

static void scanTask(void *) { debrisScan(zm ? zm->Server : nullptr); }
static void scanDebris(void *)
{
    if (zm)
        zm->runOnServerTick(scanTask, nullptr);
}

// ---- mod plumbing ----
static Entry entries[3];
static Tab tabs[1];
static void status(void *)
{
    for (int i = 0; i < NUM_TOOLS; i++)
        LOG("item %d: %08X", TOOLS[i].id, (unsigned)(uintptr_t)itemById(TOOLS[i].id));
    for (int i = 0; i < NUM_ARMOR; i++)
        LOG("item %d: %08X", ARMOR[i].id, (unsigned)(uintptr_t)itemById(ARMOR[i].id));
    LOG("item %d (ingot): %08X", INGOT_ID, (unsigned)(uintptr_t)itemById(INGOT_ID));
    LOG("ancient debris: block %08X, item %d: %08X", (unsigned)(uintptr_t)debrisBlock(), 253,
        (unsigned)(uintptr_t)itemById(253));
}
static void fillMenu()
{
    tabs[0].name = (char *)"Netherite";
    tabs[0].entries = entries;
    tabs[0].entry_count = 3;
    tabs[0].current_selected_entry = 0;
    entries[0].name = (char *)"Status";
    entries[0].func = status;
    entries[0].funcArg = nullptr;
    entries[0].enabled = false;
    entries[0].isModEntry = false;
    entries[1].name = (char *)"Use a nether portal (to the Nether and back)";
    entries[1].func = usePortal;
    entries[1].funcArg = nullptr;
    entries[1].enabled = false;
    entries[1].isModEntry = false;
    entries[2].name = (char *)"Find ancient debris nearby (log)";
    entries[2].func = scanDebris;
    entries[2].funcArg = nullptr;
    entries[2].enabled = false;
    entries[2].isModEntry = false;
}

static GameModInfo gameModInfo = {1, (char *)"Netherite", (char *)"Bizzy", nullptr};
static GameMod gameMod;

static void startFunction(ZeroMData *zmData)
{
    if (zmData->apiVersion < 6) {
        LOG("needs ZeroM v24+ (mod API v6); found v%u", (unsigned)zmData->apiVersion);
        return;
    }
    init(zmData);
    zmData->registerString(STR_INGOT, (const uint16_t *)u"Netherite Ingot");
    zmData->registerString(STR_INGOT_DESC, (const uint16_t *)u"A very strong metal from the depths. Makes the best tools.");
    zmData->registerItemIconEx((const uint16_t *)u"netherite_ingot", NETHERITE_INGOT, 1);
    zmData->registerString(STR_SCRAP, (const uint16_t *)u"Netherite Scrap");
    zmData->registerString(STR_SCRAP_DESC, (const uint16_t *)u"Four of them and four gold ingots make a netherite ingot.");
    zmData->registerItemIconEx((const uint16_t *)u"netherite_scrap", NETHERITE_SCRAP, 1);
    for (int i = 0; i < NUM_TOOLS; i++) {
        zmData->registerString(TOOLS[i].strId, (const uint16_t *)TOOLS[i].displayName);
        zmData->registerItemIconEx((const uint16_t *)TOOLS[i].regName, TOOLS[i].icon, 1);   // items atlas
    }
    for (int i = 0; i < NUM_ARMOR; i++) {
        zmData->registerString(ARMOR[i].strId, (const uint16_t *)ARMOR[i].displayName);
        zmData->registerItemIconEx((const uint16_t *)ARMOR[i].regName, ARMOR[i].icon, 1);
    }
    // worn textures, asked for by the game as armor/netherite_1 (layer 1) and _2 (leggings)
    zmData->registerImage((const uint16_t *)u"armor/netherite_1", NETHERITE_LAYER_1, NETHERITE_LAYER_1_W, NETHERITE_LAYER_1_H);
    zmData->registerImage((const uint16_t *)u"armor/netherite_2", NETHERITE_LAYER_2, NETHERITE_LAYER_2_W, NETHERITE_LAYER_2_H);
    debrisStart(zmData);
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
    return SCE_KERNEL_STOP_SUCCESS;   // nothing of ours left in the game's objects (no vtable copies)
}

int _start(SceSize, const void *) __attribute__((weak, alias("module_start")));

GameMod *getGameMod() { return &gameMod; }

} // extern "C"
