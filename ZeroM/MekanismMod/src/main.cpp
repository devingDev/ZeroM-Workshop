#define ZEROM_WORKSHOP_RUNTIME 1
#include "zerom_crops.h"
// Workshop machines for Minecraft PS Vita 1.84. See docs/MEKANISM_UI.md
// for the screen pipeline and docs/GAME_RE_NOTES.md for the native layouts.
//
// Use dev ids and common/include/zerom_blocks.h for world allocations.
// machines.h owns the metadata order, item IDs (1100..1150) and timing.
// Block items for IDs >= 256 use the ID + 0x300. Keep all saved IDs stable.
//
// The three machine families (281..283) use furnace block entities for
// native world saves and slot synchronization. Only a recognized server
// machine runs our processing tick. Its controller connection is checked
// every ten ticks, staggered by position. Pipez owns the route cache.
// Internal energy is measured in joules (5 J = 2 FE).
//
// The menu still has the native input, secondary slot and output. FUI
// layouts in ui/ show only the roles used by that machine. menu_inputs.inc
// handles placement, Triangle and hopper inputs. menu_feedback.inc and
// gauge_view.inc supply the captions and resource levels. Older items
// stored in hidden positions are recoverable on a dedicated screen.
// Automation and the UI share recipes.inc and the processing rules.
//
// The Coke Oven is the first source of steel. Powered steel, chemistry,
// fission, mining and equipment follow. For the player route and controls
// see docs/WORKSHOP.md. For build, device and fixture commands see DEV.md.
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/io/fcntl.h>
#include <stdint.h>
#include <stdlib.h>   // menuitems.h uses malloc/realloc
#include "gamemod.h"
#include "static_icons.h"
#include "zerom_items.h"
#include "zerom_workshop_keys.h"
#include "container_slots.h"
#include "pipez_api.h"
#include "screen_machine.h"   // generated from ui/machine.json by dev.cmd (tools/fui_screen.py)
#include "screen_factory.h"   // ui/factory.json
#include "screen_gas.h"
#include "screen_industry.h"
#include "icon_zerom_suit_1.h"
#include "icon_zerom_suit_2.h"
#include "screen_generator.h"
#include "screen_farm.h"

using namespace zitems;

template <class F> static inline F vslot(void *obj, int slot) { return reinterpret_cast<F>((*static_cast<void ***>(obj))[slot]); }

#define LOG(fmt, ...) sceClibPrintf("[MekanismMod] " fmt "\n", ##__VA_ARGS__)

// the compiler turns some loops into these calls; the mod links without libc
extern "C" void *memset(void *d, int c, size_t n) { return sceClibMemset(d, c, n); }
extern "C" void *memcpy(void *d, const void *src, size_t n) { return sceClibMemcpy(d, src, n); }

#include "workshop_art.h"
#include "gauges.h"
#include "mobs.h"
#include "flight.h"

// ---- v1.84 addresses (see docs/GAME_RE_NOTES.md) ----
static const uint32_t FN_CLAY_CTOR = 0x8141E998;           // StainedHardenedClayBlock::StainedHardenedClayBlock(this)
static const uint32_t CLAY_SIZE = 0xCC;
static const uint32_t CLAY_VTABLE_START = 0x81D5AC64;      // 145 slots
static const int BLOCK_VTABLE_SLOTS = 145;
static const int SLOT_RANDOM_TICK = 59, SLOT_ON_REMOVE = 67, SLOT_USE = 85;
static const int SLOT_STATE_TO_DATA = 9;
static const int SLOT_SET_DESCRIPTION_ID = 0x1AC / 4;
static const int SLOT_GET_STATE_DEFINITION = 0x228 / 4;
static const int SLOT_STATE_GET_BLOCK = 0xB8 / 4;
static const uint32_t BLOCK_IS_TICKING = 0x49;             // byte (Block::setTicking): the chunk random-ticks the block
static const uint32_t BLOCK_IS_ENTITY = 0x4A;              // byte: LevelChunk gives the block a block entity
static const uint32_t FN_BLOCK_SET_ICON_NAME = 0x810615B6;
static const uint32_t FN_BLOCK_SET_DESTROY_TIME = 0x8105F9C8;
static const uint32_t FN_BLOCK_SET_EXPLODEABLE = 0x8105F782;
static const uint32_t FN_REGISTER_BLOCK = 0x8106216A;      // (int id, const wstring& name, Block*): ids up to 318
static const uint32_t BLOCK_REGISTRY = 0x81DB83D0;
static const uint32_t STATE_TABLE = 0x81DB83D4;
static const uint32_t BLOCK_CRAFT_MATERIAL = 0x4C, BLOCK_CRAFT_TYPE = 0x50;   // crafting menu grouping (like Item +0x20/+0x1C)
static const uint32_t FN_MULTIBLOCKITEM_CTOR = 0x812EED6A;
static const uint32_t MULTIBLOCKITEM_SIZE = 0x84;
static const uint32_t MBI_NAME_FN = 0x7C, MBI_DESC_FN = 0x80;
static const uint32_t FN_REGISTER_BLOCK_ITEM = 0x812248AC; // (Block*, Item*): item id = block id (+0x300 from 256)
static const uint32_t FN_VANILLA_NAME_MAPPER = 0x81224B4E, FN_VANILLA_DESC_MAPPER = 0x81224B5E;
static const uint32_t FN_BLOCKPOS_CTOR = 0x8105D7FC;
static const uint32_t FN_LEVEL_GET_BLOCK_STATE = 0x8126A50A;
static const uint32_t FN_SET_BLOCK_AND_UPDATE = 0x812697AE;
static const int LEVEL_GET_BLOCK_ENTITY = 2;               // Level vtable: (shared_ptr<BlockEntity>* out, this, const BlockPos&)
static const uint32_t LEVEL_IS_CLIENT = 0x170;
static const uint32_t FN_LEVEL_GET_SEED = 0x81262FAC;      // (Level*) -> int64
static const uint32_t LEVEL_DATA = 0x158;                  // Level -> LevelData*
static const int LEVELDATA_GET_GAME_TIME = 0x34 / 4;       // LevelData vtable: int64 getGameTime()
static const uint32_t FN_ITEMINSTANCE_CTOR = 0x8120DB44;   // (this, Item*, count, aux), 0x48 bytes
static const uint32_t FN_ITEMINSTANCE_COPY = 0x8120E2F0;   // (shared_ptr* out, ItemInstance*)
static const uint32_t FN_GET_CONTAINER_AT = 0x812464B8;    // (shared_ptr<Container>* out, Level*, double x, y, z)
static const uint32_t II_COUNT = 0x08, II_ITEM = 0x10, II_TAG = 0x14, II_AUX = 0x1C;
static const int ITEM_GET_MAX_STACK = 10;                  // Item vtable
static const uint32_t SERVER_INSTANCE = 0x81DABBB0;        // MinecraftServer* (data)
static const uint32_t FN_SERVER_GET_LEVEL = 0x81807E84;    // (server, dim) -> ServerLevel*
static const uint32_t RECIPES_INSTANCE = 0x81DA6570;
static const uint32_t FN_ADD_SHAPED = 0x813AB3FC, FN_BUILD_INGREDIENTS = 0x813AD1D8;
static const uint32_t FURNACE_RECIPES = 0x81DA5900;        // FurnaceRecipes* (data)
static const uint32_t FN_ADD_SMELTING = 0x811FFF90;        // (recipes, ItemInstance* in, ItemInstance* out, float xp)
// the furnace parts the machines use
static const uint32_t FN_DYNAMIC_CAST = 0x81969EDE;        // __dynamic_cast(ptr, srcType, dstType, hint)
static const uint32_t TI_ENTITY_BLOCK = 0x81CF3AE0;        // typeinfo for EntityBlock
static const uint32_t FN_FURNACE_NEW_BE = 0x811DA66A;      // FurnaceBlock::newBlockEntity(shared_ptr* out, this, Level*, int): `this` unused
static const uint32_t FN_FURNACE_USE = 0x811D9D20;         // FurnaceBlock::use: opens the furnace screen on the block entity
static const uint32_t FN_FURNACE_ON_REMOVE = 0x811DAA3C;   // FurnaceBlock::onRemove: drops the contents (no BE: nothing)
static const uint32_t FN_FURNACE_BE_TICK = 0x811FE43C;     // FurnaceBlockEntity::tick(this)
static const uint32_t FN_FURNACE_CAN_PLACE = 0x811FF178;   // canPlaceItem(this, slot, shared_ptr<ItemInstance>*)
static const uint32_t FN_FUEL_SLOT_MAY_PLACE = 0x8120320A; // FurnaceFuelSlot::mayPlace(this, shared_ptr<ItemInstance>*) -> bool
static const uint32_t FN_FURNACE_GET_RESULT = 0x811F9E56;  // FurnaceRecipes::getResult(this, shared_ptr<ItemInstance>*) -> ItemInstance* (empty/null: none)
static const uint32_t FN_FURNACE_DISPLAY_NAME = 0x811FFE76; // the furnace's InteractionObject slot 6 (out, this): the screen's title
                                                           // struct {wstring text, wstring, 2 bytes} built from BE +0x74
static const uint32_t FN_WSTRING_ASSIGN = 0x8196AE14;      // wstring::assign(this, const wchar_t*, length)
static const uint32_t FN_FURNACE_QUICK_MOVE = 0x811F9F8E;  // FurnaceMenu::quickMoveStack(shared_ptr* out, menu, player, slot)
static const uint32_t MENU_SLOTS = 0x18, FURNACE_MENU_CONTAINER = 0xD4;   // vector<Slot*> first/last; shared_ptr<Container>
static const uint32_t SLOT_INDEX = 0x04, SLOT_CONTAINER = 0x08;
static const uint32_t ITEM_EMPTY = 0x81DC0084;             // shared_ptr<ItemInstance> ItemInstance::EMPTY (data)
// the furnace screen (client side): labels + the flame
static const uint32_t FN_FURNACE_SCENE_TICK = 0x81667478;  // UIScene_FurnaceMenu vtable slot (scene): updates flame + arrow
static const uint32_t FN_FURNACE_MENU_SET_DATA = 0x811F98A4; // FurnaceMenu::setData(menu, id, value): 0 burn, 1 burn length, 2 cook, 3 total
static const uint32_t SCENE_INGREDIENT_LABEL = 0x4D8, SCENE_FUEL_LABEL = 0x534;   // UIControl_Label in UIScene_FurnaceMenu
static const uint32_t FN_UISTRING_CTOR = 0x8168C316;       // (UIString* out, const wchar_t*)
static const uint32_t FN_UISTRING_DTOR = 0x8168C492;       // (UIString*)
static const uint32_t FN_LABEL_SET = 0x8161A028;           // UIControl_Label set text (label, UIString*)
static const uint32_t FN_FURNACE_MOVIE_PATH = 0x81667388;  // UIScene_FurnaceMenu::getMoviePath(wstring* out, scene)
static const uint32_t FN_UI_FILE_LOOKUP = 0x815DB7A0;      // (array {data, length}* out, ui controller, wstring* name):
                                                           // the bytes of "<name>Vita.fui" in MediaPSVita.arc
static const uint32_t FURNACE_BE_VTABLE = 0x81D1D1A8;      // address point; before it 2 virtual base offsets, offset-to-top, typeinfo
static const int BE_VT_HEADER = 4, BE_VT_SLOTS = 59, BE_SLOT_TICK = 8;
static const uint32_t FN_GAME_NOOP = 0x813A890E;           // `bx lr` (RandomizableLockableContainerBlockEntity::startOpen)
static const uint32_t MACHINE_EXTRA = CLAY_SIZE;           // our machine block has 12 extra bytes: version, BE vtable copy and persistence index
static const uint32_t VT_MAGIC = 0x5A4B5639;  // v9 adds live tank links and cube fractions
// FurnaceBlockEntity fields (save: BurnTime +0x64, CookTime +0x6C, CookTimeTotal +0x70; the screen shows them)
static const uint32_t FN_OVERWORLD_POSTPROCESS = 0x8136CC36; // OverworldLevelSource::postProcess(this, chunkX, chunkZ)
static const uint32_t OVERWORLD_SRC_LEVEL = 0x64, OVERWORLD_SRC_RANDOM = 0x28;
static const uint32_t FN_OREFEATURE_CTOR = 0x81369B12;     // (this, BlockState*, int size): natural stone predicate; 0x18 bytes
struct SharedPtr { void *ptr; void *ctrl; uint32_t pad[2]; };

static void *oreBlock = nullptr, *oreItem = nullptr, *machineBlock = nullptr, *machineItem = nullptr;
static void *gasBlock = nullptr, *gasItem = nullptr;
static void *workshop = nullptr, *workshopItem = nullptr;
static void **machineVtable = nullptr;
static void *origSlots[3];       // terracotta's use / onRemove / randomTick
static bool createdThisLoad = false;
static void **beVtable = nullptr;   // our machines' block entities: FurnaceBlockEntity's vtable, own tick slot
static void *uraniumFeature = nullptr, *oreFeature = nullptr, *postProcessRef = nullptr, *beTickRef = nullptr, *dynCastRef = nullptr,
            *mayPlaceRef = nullptr, *autoPlaceRef = nullptr, *displayNameRef = nullptr, *quickMoveRef = nullptr, *sceneTickRef = nullptr,
            *setDataRef = nullptr, *moviePathRef = nullptr, *uiLookupRef = nullptr;

// ---- our items ----
static void *items[NUM_ITEMS];
static int flightMeter = -1;
static void *ourItem(int id) { return id >= FIRST_ITEM && id < ITEMS_END ? items[id - FIRST_ITEM] : nullptr; }

// ---- plumbing ----
static void release(SharedPtr &p)
{
    int *c = static_cast<int *>(p.ctrl);
    if (c && __atomic_fetch_sub(&c[1], 1, __ATOMIC_ACQ_REL) == 1) {
        vslot<void (*)(void *)>(c, 0)(c);
        if (__atomic_fetch_sub(&c[2], 1, __ATOMIC_ACQ_REL) == 1)
            vslot<void (*)(void *)>(c, 1)(c);
    }
    p.ptr = p.ctrl = nullptr;
}
static inline bool isEmptyStack(const SharedPtr &p)
{
    return !p.ptr || field<int>(p.ptr, II_COUNT) <= 0 || !field<void *>(p.ptr, II_ITEM);
}
static BlockPos makePos(int x, int y, int z)
{
    BlockPos p;
    gameFn<void *(*)(BlockPos *, int, int, int)>(FN_BLOCKPOS_CTOR)(&p, x, y, z);
    return p;
}
static void *stateAt(void *level, int x, int y, int z)
{
    if (y < 0 || y > 255)
        return nullptr;
    BlockPos p = makePos(x, y, z);
    return gameFn<void *(*)(void *, BlockPos *)>(FN_LEVEL_GET_BLOCK_STATE)(level, &p);
}
static int blockIdAt(void *level, int x, int y, int z)
{
    void *st = stateAt(level, x, y, z);
    return st ? wsids::localState(field<int>(st, 8)) >> 4 : -1;   // BlockState +8: id << 4 | data
}
static void *stateById(int id, int data) { return (*static_cast<void ***>(gameData(STATE_TABLE)))[(wsids::gameBlock(id) << 4 | data) + 1]; }
static int dataOfState(void *block, void *state) { return vslot<int (*)(void *, void *)>(block, SLOT_STATE_TO_DATA)(block, state); }
static void *blockOfState(void *state) { return state ? vslot<void *(*)(void *)>(state, SLOT_STATE_GET_BLOCK)(state) : nullptr; }
static int typeOfState(void *state)
{
    void *block = blockOfState(state);
    if (!block)
        return -1;
    if (block == workshop) {
        int data = dataOfState(block, state);
        return data == V_CLOCHE ? M_CLOCHE : data == V_FARM ? M_FARM : data == V_GRAVE ? M_GRAVE : data == V_SOLAR || (data >= V_SOLAR2 && data <= V_SOLAR4) ? M_SOLAR : data == V_STAR ? M_STAR : data == V_DRILL ? M_DRILL : data == V_FOUNDRY ? M_FOUNDRY : M_OVEN;
    }
    if (block == gasBlock) {
        int type = M_GAS + dataOfState(block, state);
        return type >= M_GAS && type < M_OVEN ? type : M_GAS;
    }
    return block == machineBlock ? dataOfState(block, state) : -1;
}
static bool isClient(void *level) { return !level || field<bool>(level, LEVEL_IS_CLIENT); }
static int64_t gameTime(void *level)
{
    void *ld = field<void *>(level, LEVEL_DATA);
    return ld ? vslot<int64_t (*)(void *)>(ld, LEVELDATA_GET_GAME_TIME)(ld) : 0;
}
static void *levelOfDim(int dim)
{
    void *server = *static_cast<void **>(gameData(SERVER_INSTANCE));
    return server ? gameFn<void *(*)(void *, int)>(FN_SERVER_GET_LEVEL)(server, dim) : nullptr;
}
static int dimOf(void *level)
{
    for (int d = -1; d <= 1; d++)
        if (levelOfDim(d) == level)
            return d;
    return 0;
}
static void *newStack(void *item, int count, int aux)   // a raw ItemInstance the game keeps (recipes)
{
    void *ii = gameNew(0x48);
    if (ii)
        gameFn<void *(*)(void *, void *, int, int)>(FN_ITEMINSTANCE_CTOR)(ii, item, count, aux);
    return ii;
}
static SharedPtr sharedStack(void *item, int count, int aux)   // a proper shared ItemInstance
{
    alignas(8) unsigned char raw[0x48];
    sceClibMemset(raw, 0, sizeof raw);
    gameFn<void *(*)(void *, void *, int, int)>(FN_ITEMINSTANCE_CTOR)(raw, item, count, aux);
    SharedPtr st = {nullptr, nullptr, {0, 0}};
    gameFn<void (*)(SharedPtr *, void *)>(FN_ITEMINSTANCE_COPY)(&st, raw);
    return st;
}
static int &stackCount(const SharedPtr &p) { return field<int>(p.ptr, II_COUNT); }
static int maxStackOf(void *item)
{
    int n = vslot<int (*)(void *)>(item, ITEM_GET_MAX_STACK)(item);
    return n < 1 ? 1 : n > 64 ? 64 : n;
}
static const PipezStorageApi *storage()
{
    if (zm->apiVersion < 9 || !zm->getService)
        return nullptr;
    const PipezStorageApi *api = static_cast<const PipezStorageApi *>(zm->getService(PIPEZ_LOCAL_STORAGE));
    if (!api || api->version < 2)
        return nullptr;
    api->excludeBlock(MACHINE_BLOCK_ID);
    if (workshop) api->excludeBlock(ZM_BLOCK_WORKSHOP);
    if (gasBlock)
        api->excludeBlock(GAS_BLOCK_ID);
    return api;
}

// ---- the furnace block entity's container (a virtual base: offset in vtable[-3], as FurnaceBlock::use finds it) ----
static void *containerOf(void *be) { return static_cast<char *>(be) + (*static_cast<int **>(be))[-3]; }
static Slot stackView(const SharedPtr &it)
{
    if (isEmptyStack(it)) return {};
    return {field<void *>(it.ptr, II_ITEM), field<int>(it.ptr, II_AUX), field<int>(it.ptr, II_COUNT),
            field<void *>(it.ptr, II_TAG) != nullptr};
}
static Slot readSlot(void *c, int i)
{
    SharedPtr it = {nullptr, nullptr, {0, 0}};
    vslot<void (*)(SharedPtr *, void *, unsigned)>(c, C_GET_ITEM)(&it, c, (unsigned)i);
    Slot s = stackView(it);
    release(it);
    return s;
}
static void takeFromSlot(void *c, int i, int n)
{
    SharedPtr removed = {nullptr, nullptr, {0, 0}};
    vslot<void (*)(SharedPtr *, void *, unsigned, int)>(c, C_REMOVE_ITEM)(&removed, c, (unsigned)i, n);
    release(removed);
}
// adds n items (item + aux) to slot i (empty or holding the same kind; the caller checked the room)
static void addToSlot(void *c, int i, void *item, int aux, int n)
{
    SharedPtr it = {nullptr, nullptr, {0, 0}};
    vslot<void (*)(SharedPtr *, void *, unsigned)>(c, C_GET_ITEM)(&it, c, (unsigned)i);
    if (!isEmptyStack(it)) {
        field<int>(it.ptr, II_COUNT) += n;
        release(it);
    } else {
        release(it);
        SharedPtr st = sharedStack(item, n, aux);
        vslot<void (*)(void *, unsigned, SharedPtr *)>(c, C_SET_ITEM)(c, (unsigned)i, &st);
        release(st);
    }
    vslot<void (*)(void *)>(c, C_SET_CHANGED)(c);
}
static bool copyTaggedStack(void *src, int si, void *dst, int di)
{
    SharedPtr original = {}, copy = {};
    vslot<void (*)(SharedPtr *, void *, unsigned)>(src, C_GET_ITEM)(&original, src, (unsigned)si);
    if (!isEmptyStack(original) && field<void *>(original.ptr, II_TAG))
        gameFn<void (*)(SharedPtr *, void *)>(FN_ITEMINSTANCE_COPY)(&copy, original.ptr);
    bool ok = !isEmptyStack(copy) && field<void *>(copy.ptr, II_TAG);
    if (ok) {
        vslot<void (*)(void *, unsigned, SharedPtr *)>(dst, C_SET_ITEM)(dst, (unsigned)di, &copy);
        vslot<void (*)(void *)>(dst, C_SET_CHANGED)(dst);
    }
    release(copy);
    release(original);
    return ok;
}
#include "stack_transfer.inc"
static void *anyItem(int id) { return id >= FIRST_ITEM && id < ITEMS_END ? ourItem(id) : itemById(id); }

// ---- text ----
static int appendAscii(char16_t *buf, int len, int cap, const char *text)
{
    while (*text && len < cap - 1)
        buf[len++] = (char16_t)(unsigned char)*text++;
    buf[len] = 0;
    return len;
}
#include "format.h"

static void tellW(void *player, const char16_t *text)   // chat line (ClientboundChatPacket type 0)
{
    GameString str(text);
    vslot<void (*)(void *, int, int *, unsigned, GameWString *, unsigned)>(player, 2)(player, 0, nullptr, 0, &str.s, 1);
}
static void tell(void *player, const char *text)
{
    char16_t buf[200];
    appendAscii(buf, 0, 200, text);
    tellW(player, buf);
}

#include "recipes.inc"
#include "../../common/include/block_labels.h"
#include "../../common/include/page_pictures.h"
static_assert(sizeof MACHINE_NAMES / sizeof *MACHINE_NAMES == NUM_MACHINES,"block labels");

// the extra slots' container: a SimpleContainer. Mark its owning chunk dirty on a menu change.
static const uint32_t FN_SIMPLECONTAINER_CTOR = 0x813EA402;     // (this, int nameId, const wstring&, bool custom, int size)
static const uint32_t REFCOUNT_SIMPLECONTAINER_VT = 0x81D8AF3C; // std::_Ref_count<SimpleContainer> vtable
static const int SIMPLECONTAINER_SIZE = 0x50, SC_SLOTS = 26, SC_PREFIX = 32;
static const unsigned SC_ITEMS = 0x28, SC_COUNT = 0x2C, SC_STRIDE = 12;
static void **extraVt = nullptr, **extraVtFrom = nullptr;
static void *origExtraSetChanged = nullptr;
namespace persistence { static void wakeFactory(void *be, void *extra); }
static void extraSetChanged(void *self)
{
    reinterpret_cast<void (*)(void *)>(origExtraSetChanged)(self);
    if (void *be = field<void *>(self, SIMPLECONTAINER_SIZE)) {
        persistence::wakeFactory(be,self);
        void *c = containerOf(be);
        vslot<void (*)(void *)>(c, C_SET_CHANGED)(c);
    }
}
static void *newExtra(void **ctrlOut)
{
    void *c = gameNew(SIMPLECONTAINER_SIZE + sizeof(void *));
    void **ctrl = static_cast<void **>(gameNew(0x10));
    if (!c || !ctrl)
        return nullptr;
    sceClibMemset(c, 0, SIMPLECONTAINER_SIZE + sizeof(void *));
    {
        GameString t(u"Machine");
        gameFn<void *(*)(void *, uint32_t, GameWString *, bool, int)>(FN_SIMPLECONTAINER_CTOR)(c, 0, &t.s, true, EXTRA_ROOM);
    }
    void **vt = *static_cast<void ***>(c);
    if (vt != extraVtFrom) {
        void **copy = static_cast<void **>(gameNew((SC_PREFIX + SC_SLOTS) * sizeof(void *)));
        if (!copy)
            return nullptr;
        sceClibMemcpy(copy, vt - SC_PREFIX, (SC_PREFIX + SC_SLOTS) * sizeof(void *));
        extraVt = copy + SC_PREFIX;
        extraVtFrom = vt;
        origExtraSetChanged = vt[C_SET_CHANGED];
        extraVt[C_SET_CHANGED] = reinterpret_cast<void *>(extraSetChanged);
    }
    *static_cast<void ***>(c) = extraVt;
    ctrl[0] = gameText(REFCOUNT_SIMPLECONTAINER_VT);
    reinterpret_cast<int *>(ctrl)[1] = 1;
    reinterpret_cast<int *>(ctrl)[2] = 1;
    ctrl[3] = c;
    *ctrlOut = ctrl;
    return c;
}
static void releaseExtra(Upgrades &u)
{
    if (u.extra) {
        field<void *>(u.extra, SIMPLECONTAINER_SIZE) = nullptr;
        SharedPtr sp = {u.extra, u.extraCtrl, {0, 0}};
        release(sp);
    }
    u.extra = u.extraCtrl = nullptr;
}
static void *extrasOf(Upgrades *u)   // the record's extra container, made on first use
{
    if (u && !u->extra)
        u->extra = newExtra(&u->extraCtrl);
    return u ? u->extra : nullptr;
}
// EU 1.84 SimpleContainer::getItem (0x813EA89C) copies the entry at
// items + 12*i and increments even the shared empty stack's refcount.
// Check identity only on our private, fixed-size extra containers. Never
// dereference a borrowed stack or cache a slot between ticks. Anything
// other than the empty sentinel still takes the native owning reference.
static inline bool emptyExtra(void *c, unsigned i)
{
    if (i >= MAX_EXTRA || !extraVt || field<void **>(c, 0) != extraVt ||
        field<unsigned>(c, SC_COUNT) != EXTRA_ROOM)
        return false;
    void *items = field<void *>(c, SC_ITEMS);
    void *empty = field<void *>(gameData(ITEM_EMPTY), 0);
    return items && empty && field<void *>(items, i * SC_STRIDE) == empty;
}
static inline Slot readExtraSlot(void *c, int i)
{
    return emptyExtra(c, i) ? Slot{} : readSlot(c, i);
}
static void syncUpgrades(Upgrades *u)   // the counts are the upgrade slots' stacks
{
    if (!u || !u->extra)
        return;
    for (int k = 0; k < NUM_UP; k++) {
        Slot s = readExtraSlot(u->extra, k);
        int n = s.item && s.item == ourItem(UP_ITEM[k]) ? s.count : 0;
        u->n[k] = n > UP_MAX[k] ? UP_MAX[k] : n;
    }
}
#include "persistence.inc"

static void useWorld(void *level)
{
    // Derived dimensions share the overworld's LevelData.
    void *overworld = levelOfDim(0);
    void *ld = field<void *>(overworld ? overworld : level, LEVEL_DATA);
    persistence::active = persistence::records ? persistence::records->worlds.get(ld, true) : nullptr;
}
// Pipez face rules are scoped to the world. Removal of a controller
// also retires its own energy and gas pools so rebuilding a base is safe.
static int pipeFaces(void *level,int x,int y,int z,int value)
{
    if (!level || isClient(level) || !persistence::ready) return -1;
    useWorld(level);
    auto *w = persistence::active;
    if (!w) return -1;
    if (value == -3) {
        if (NetEnergy *pool = w->controller(dimOf(level),x,y,z,false))
            persistence::records->tanks.disconnect(pool);
        w->removeController(dimOf(level),x,y,z);
        value = -2;
    }
    if (!w->pipeCount && value < 0) return -1;
    return w->rule(dimOf(level),x,y,z,value);
}

// The Waystone table of this server world and the dimension of `level`.
static waystone::Table *waystoneTable(void *level, int *dim)
{
    if (!level || isClient(level) || !persistence::ready) return nullptr;
    useWorld(level);
    if (!persistence::active) return nullptr;
    if (dim) *dim = dimOf(level);
    return &persistence::active->waystones;
}
static bigTorch::Table *torchTable(void *level, int *dim) { return waystoneTable(level,dim) ? &persistence::active->torches : nullptr; }

// Last death in this server world: {set, dimension, x, y, z}. The minimap writes and reads it.
static int *deathRecord(void *level)
{
    if (!level || isClient(level) || !persistence::ready) return nullptr;
    useWorld(level);
    return persistence::active ? persistence::active->death : nullptr;
}

static NetEnergy *netAt(int dim, int x, int y, int z, bool create)
{
    auto *w = persistence::active;
    return w ? w->controller(dim,x,y,z,create) : nullptr;
}

// Only resolve a potentially linked cube after selecting this server world.
// Never look up the transmitter's block from the player's current dimension.
static int *wirelessBalance(void *level, void *be)
{
    auto *w = persistence::active;
    if (!w || !w->wireless.paired || !level || !be) return nullptr;
    const auto &p = field<BlockPos>(be,BE_POS);
    const auto &stored = w->wireless.pos;
    if (p.x != stored.x || p.z != stored.z || p.y != stored.y) return nullptr;
    return levelOfDim(w->wireless.dim) == level ? &w->wireless.stored : nullptr;
}

// the network next to x y z (a PipezMod network block on one of the six sides) with a controller
static NetEnergy *connect(const PipezStorageApi *api, void *level, int x, int y, int z,
                          const Upgrades *u, int *channels, PipePorts *ports)
{
    if (!api)
        return nullptr;
    if (api->version >= 3 && api->route) {
        int ctrl[3];
        int mask = api->version >= 7 && api->routeResources ?
            api->routeResources(level,x,y,z,ctrl,u->sides,ports) : api->version >= 4 && api->routeSides ?
            api->routeSides(level,x,y,z,ctrl,u->sides) : api->route(level,x,y,z,ctrl);
        if (channels)
            *channels = mask;
        return (mask & PIPE_ALL) ? netAt(dimOf(level), ctrl[0], ctrl[1], ctrl[2], true) : nullptr;
    }
    if (channels)
        *channels = PIPE_ALL;
    for (int d = 0; d < 6; d++) {
        int nx = x + DX[d], ny = y + DY[d], nz = z + DZ[d];
        int ctrl[3];
        if (api->isNetworkBlock(level, nx, ny, nz) && api->open(level, nx, ny, nz, ctrl) > 0)
            return netAt(dimOf(level), ctrl[0], ctrl[1], ctrl[2], true);
    }
    return nullptr;
}

// The menu lends us its cursor stack. Only the container overload owns a reference.
static bool furnaceResult(const SharedPtr &it, Op &op)
{
    void *fr = *static_cast<void **>(gameData(FURNACE_RECIPES));
    void *res = fr && !isEmptyStack(it) ? gameFn<void *(*)(void *, const SharedPtr *)>(FN_FURNACE_GET_RESULT)(fr, &it) : nullptr;
    if (!res || field<int>(res, II_COUNT) <= 0 || !field<void *>(res, II_ITEM))
        return false;
    op = {-1, field<void *>(res, II_ITEM), field<int>(res, II_AUX), field<int>(res, II_COUNT), 0, 0};
    return true;
}
static bool furnaceResult(void *c, Op &op, int slot = SLOT_IN)
{
    SharedPtr it = {};
    vslot<void (*)(SharedPtr *, void *, unsigned)>(c, C_GET_ITEM)(&it, c, (unsigned)slot);
    bool valid = furnaceResult(it,op);
    release(it);
    return valid;
}
// every IO_DELAY ticks: exchange items with the network (output out, inputs in) and refill the energy buffer
static Upgrades *upgradesOf(void *be, bool create)
{
    Upgrades *u = persistence::records ? persistence::records->machines.get(be, create) : nullptr;
    syncUpgrades(u);
    return u;
}
static Upgrades *bindMachine(void *be, void *level, int type)
{
    Upgrades *u = persistence::records ? persistence::records->machines.get(be, true) : nullptr;
    if (!u || !persistence::ready)
        return nullptr;
    if (u->legacy)
        persistence::importMachine(*u, be, level, type);
    if (u->extra && (field<void *>(u->extra, SIMPLECONTAINER_SIZE) != be || field<void **>(u->extra, 0) != extraVt)) {
        if (extraVt)
            field<void **>(u->extra, 0) = extraVt;
        field<void *>(u->extra, SIMPLECONTAINER_SIZE) = be;
        u->idleFactory = false;   // changes while detached may have missed the callback
    }
    return u;
}
static bool mineBlock(void *level, int x, int y, int z, int expected)
{
    void *state = stateAt(level, x,y,z);
    void *air = stateById(0, 0);
    if (!air || !state || wsids::localState(field<int>(state, 8)) != expected)
        return false;
    BlockPos p = makePos(x,y,z);
    gameFn<void (*)(void *, const BlockPos *, void *)>(FN_SET_BLOCK_AND_UPDATE)(level, &p, air);
    return stateAt(level, x,y,z) == air;
}
static void recordWorkshopWork(int type, const Upgrades &u, void *c, bool controller, bool directCharge);
static void recordWorkshopOutput(int type, void *item, int aux, int count);
static void *volatile openBe = nullptr;
// Server-side only. Do not keep sampling the last factory (or probing water
// beside a Separator) once its menu has been replaced by the inventory.
static void *machineMenu;
static bool menuSeen;
static void checkMachineMenu()
{
    void *player = zm->Server;
    if (!player || !machineMenu) return;
    if (field<void *>(player, 0x628) == machineMenu) {
        menuSeen = true;
    } else if (menuSeen) {
        openBe = machineMenu = nullptr;
        menuSeen = false;
    }
}
#define WORKSHOP_RECORD_OUTPUT recordWorkshopOutput
#include "processing.inc"
#include "sounds.inc"
#include "menu_inputs.inc"
#include "menu_feedback.inc"
#include "ghosts.inc"
#include "menu_navigation.h"
#include "../../common/include/dpad.h"
#undef WORKSHOP_RECORD_OUTPUT
static SharedPtr blockEntityAt(void *level, const BlockPos *pos);
static void machineChanged(void *be)
{
    void *c = containerOf(be);
    vslot<void (*)(void *)>(c, C_SET_CHANGED)(c);
}
#include "local_supply.inc"
#include "neighbours.inc"

// the machine whose screen is open (set by the title hook on the server when a furnace screen opens: ours or
// not), and what its labels show; the server thread writes, the client's screen reads plain values
static volatile int openType = -1, openEnergy = 0, openEnergyMax = 0, openInf = 0, openUses = 0,
                    openNet = -1, openBurn = 0, openRate = 0,   // openRate: FE/t used (generator: made)
                    openCapacity = 400, openUp[NUM_UP] = {0, 0, 0};   // buffer size in ticks, upgrades
static volatile int openH2, openO2, openWater, openWork, openStatus, openY, openEthylene;
namespace mobCards { static void onItems(); }
static volatile int openCard, openSteps, openNeed;   // the open Mob Farm: card data, exchanges per job, FE/t it needs
static const mobs::Drop *volatile openAim;
static volatile int openCropYield;
static const char *volatile openCrop;   // what the open Cloche grows
static volatile int openRoutes, openPipeWater, openDirect, openGasCapacity, openWaterCapacity, openNetCapacity;
static volatile int storedH2, storedO2, storedEthylene, openReserves[NUM_INF];
static volatile bool openWireless, openRecovery, openSlow;     // openSlow: the big Coke Oven
static volatile int openWorking, openOvenLoad;
static volatile uint8_t openLaneFill[MAX_LANES];
static const char *volatile openInfuseTip;
static const char *volatile openFuelTip;
static volatile OvenStep openOven;
static unsigned screenRevision;
static int describeResources(void *level, int x, int y, int z, WorkshopResources *out)
{
    if (!level || !out || isClient(level) || !persistence::ready) return 0;
    useWorld(level);
    if (!persistence::active) return 0;
    NetEnergy *pool = netAt(dimOf(level),x,y,z,false);
    *out = persistence::records->tanks.totals(pool,(uint32_t)gameTime(level));
    return 1;
}

#include "../../common/include/zerom_daylight.h"
#include "../../common/include/block_status.h"
#include "solar.inc"
#include "drill.inc"
#include "block_status.inc"

static void snapshotNetwork(const NetEnergy *net, const supply::Exchange &tx, uint32_t now)
{
    const int channels = tx.channels();
    openNet = net && (channels & PIPE_RF) ? toFE(net->energy) : -1;
    openNetCapacity = toFE(net ? net->maxEnergy() : NET_CAPACITY);
    WorkshopResources r = {};
    if (tx.controller && (tx.routed & (PIPE_GAS | PIPE_FLUID)))
        r = persistence::records->tanks.totals(tx.controller,now);
    openH2 = tx.direct & PIPE_GAS ? net->hydrogen : r.hydrogen;
    openO2 = tx.direct & PIPE_GAS ? net->oxygen : r.oxygen;
    openEthylene = tx.direct & PIPE_GAS ? net->ethylene : r.ethylene;
    openGasCapacity = tx.direct & PIPE_GAS ? net->maxGas() : r.gasCapacity;
    openPipeWater = tx.direct & PIPE_FLUID ? net->water : r.water;
    openWaterCapacity = tx.direct & PIPE_FLUID ? tx.fluid.count * RESERVE_CAP : r.waterCapacity;
    openDirect = tx.direct;
    openRoutes = channels;
}
static void snapshotOpen(void *be, int type, const Upgrades *up)
{
    const Tank *tank = type == M_INFUSE && up ? &up->tank : nullptr;
    openCapacity = capacityOf(up) * lanesOf(type);
    for (int k = 0; k < NUM_UP; k++)
        openUp[k] = up ? up->n[k] : 0;
    openEnergy = toFE(field<int>(be, BE_BURN) * J_PER_TICK);
    openEnergyMax = toFE(openCapacity * J_PER_TICK);
    openBurn = (field<int>(be, BE_BURN) + 19) / 20;   // keep the last partial second visible
    openWorking = isFactory(type) && up ? up->working : 0;
    if (isFactory(type)) {
        int duration = opTicksOf(up);
        for (int i = 0; i < lanesOf(type); ++i)
            openLaneFill[i] = up ? gauges::lanePixels(up->lane[i], duration) : 0;
    }
    openStatus = up ? up->status : IDLE;
    if (networkBar(type)) {
        openRate = up ? toFE(up->rate) : 0;
        openWater = up ? (up->source ? -1 : up->water) : 0;
    } else {
        openRate = (isFactory(type) ? openWorking > 0 : openStatus == RUNNING)
                       ? (int)(toFE(J_PER_TICK) * usageOf(up) * (isFactory(type) && up ? up->working : 1) + 0.5f)
                       : 0;
    }
    if (type == M_GENERATOR || type == M_BIO) {
        openFuelTip = openBurn ? nullptr : feedback::fuelHint(type,readSlot(containerOf(be),SLOT_SECOND),up && up->source);
    } else if (industrial(type)) {
        if (type == M_OVEN) {
            openOven = ovenPrompt(containerOf(be), up ? up->status : IDLE);
            openSlow = slowOven(field<void *>(be,BE_LEVEL),be);
            openSteps = ovenSteps(containerOf(be),openSlow);
            openOvenLoad = ovenLoad(containerOf(be),openSlow,openOven == MAKING_STEEL);
        }
        if (type == M_CLOCHE) {
            Crop other{};
            auto c = cropOf(readSlot(containerOf(be),SLOT_IN),&other);
            openCropYield = c ? c->yield : 0;
            openCrop = c ? c->name : nullptr;
        }
        if (type == M_FARM) {
            const FarmPlan p = farmPlan(readSlot(containerOf(be),SLOT_IN),up && up->extra ? readExtraSlot(up->extra,FILTER_FIRST) : Slot{});
            openCard = p.card.data();
            openAim = p.aim;
            openSteps = up ? farmSteps(*up,p.card.rank()) : FARM_STEPS;
            openNeed = (int)(toFE(J_PER_TICK) * usageOf(up) + 0.5f);
        }
        int *balance = type == M_ULT_CUBE ? wirelessBalance(field<void *>(be,BE_LEVEL),be) : nullptr;
        openWireless = balance != nullptr;
        openWork = balance ? *balance : !up ? 0 : type == M_FLUID_TANK ? up->reserve.water : up->work;
        openY = field<int>(be, BE_POS + 4);
        if (type == M_CHEM_TANK) {
            storedH2 = up ? up->reserve.hydrogen : 0;
            storedO2 = up ? up->reserve.oxygen : 0;
            storedEthylene = up ? up->reserve.ethylene : 0;
        }
    }
    if (tank) {
        openInfuseTip = feedback::infusionTip(containerOf(be),*tank,openEnergy > 0);
        openInf = tank->amount > 0 ? tank->type : INF_NONE;
        for (int material = INF_CARBON; material < NUM_INF; ++material)
            openReserves[material] = tank->amountOf(material);
        openUses = infusionUses(containerOf(be), *tank);
    }
    __atomic_add_fetch(&screenRevision, 1u, __ATOMIC_RELEASE);
}

namespace cokeOven {
static void *asBrick(void *state);
static void *picture(void *source, const BlockPos *pos, void *face, int code);
static void removed(void *level, const BlockPos *pos, int code);
static bool keep(void *level, int x, int y, int z, int face);
static void glow(void *level, int x, int y, int z, bool on);
static int faceIndex(void *face);
}
namespace reactorShell {
static void keep(void *level, int x, int y, int z, const Upgrades &u);
static bool loaded(void *level, int x, int z);
static void loosen(void *level, int x, int y, int z);
static void *picture(void *source, const BlockPos *pos, int side, int code);
}
namespace foundryBlock {
static void tick(void *be, void *level);
static void use(void *level, const BlockPos *pos, void *state, void *player);
static void pourOut(Upgrades &u);
static void loosen(void *level, int x, int y, int z);
static int kindIn(const Slot &s);
static void *picture(void *source, const BlockPos *pos, int side, int code);
}
static void *playerLevel(int &x, int &y, int &z);
namespace autocraft {
static bool serves(void *level, const NetEnergy *net, int type, int channels);
static void hand(const PipezStorageApi *api, void *level, int type, void *be, void *c, Tank *tank, Upgrades &up);
static void record(int x, int y, int z, int type, void *c, const Tank *tank, Upgrades &up, int status);
static bool wanted(int type);
}
static void machineBeTick(void *be, void *level, int type)
{
    if (be == openBe) checkMachineMenu();
    void *c = containerOf(be);
    int x = field<int>(be, BE_POS), y = field<int>(be, BE_POS + 4), z = field<int>(be, BE_POS + 8);
    if (field<int>(be, BE_BURN_MAX) < field<int>(be, BE_BURN))   // after loading: the flame's scale
        field<int>(be, BE_BURN_MAX) = field<int>(be, BE_BURN);
    Upgrades *u = bindMachine(be, level, type);
    if (!u)
        return;
    Tank *tank = type == M_INFUSE ? &u->tank : nullptr;
    const int64_t tick = gameTime(level);
    bool exchange = (tick + (x * 7 + z * 13 + y)) % IO_DELAY == 0;
    if (exchange) {   // spread the machines over the ticks
        useWorld(level);
        void *own = type == M_OVEN ? stateAt(level,x,y,z) : nullptr;
        const int face = own ? coke::facing(wsids::localState(field<int>(own,8))) : 0;       // the big oven, see coke_oven.inc
        if (face && !cokeOven::keep(level,x,y,z,face)) return;
        const PipezStorageApi *api = storage();
        int channels = 0;
        PipePorts ports = {};
        supply::Access access = {};
        NetEnergy *grid = connect(api,level,x,y,z,u,&channels,&ports);
        NetEnergy *net = access.open(level,{x,y,z},type,grid,channels,ports,(uint32_t)tick);
        channels = access.tx.channels();
        if (net) {
            const bool ordered = autocraft::serves(level,grid,type,channels);
            const int status = u->status;
            if (ordered) {
                autocraft::hand(api,level,type,be,c,tank,*u);
                holdPull = autocraft::wanted(type);
            }
            routedIo(api, level, type, be, c, *net, tank, *u, channels);
            holdPull = false;
            if (ordered) autocraft::record(x,y,z,type,c,tank,*u,status);
            recordWorkshopWork(type,*u,c,grid != nullptr,access.tx.charging());
        } else if (industrial(type) || usesGas(type)) {
            NetEnergy offline = {};
            routedIo(api, level, type, be, c, offline, tank, *u, channels & PIPE_WATER_SOURCE);
        } else if (networkBar(type)) {
            field<int>(be, BE_COOK) = 0;
            u->channels = 0;
            u->rate = 0;
            u->source = false;
        }
        if (isCube(type) && !(channels & PIPE_RF))
            supply::Access::evenOut(level,{x,y,z},type,*u,type == M_ULT_CUBE ? wirelessBalance(level,be) : nullptr,ports);
        neighbours::hand(level,x,y,z,type,c,*u,channels);
        access.close(true);
        if (type == M_CHEM_TANK || type == M_FLUID_TANK) {
            const bool gas = type == M_CHEM_TANK;
            bool linked = channels & (gas ? PIPE_GAS : PIPE_FLUID);
            persistence::records->tanks.update(*u,gas,linked ? grid : nullptr,(uint32_t)tick);
            if (!linked && u->tankLink && u->tankLink->attached((uint32_t)tick) && u->status==LOCAL_TANK)
                u->status = DIRECT_TANK;
        }
        machineChanged(be);
        if (face) cokeOven::glow(level,x,y,z,u->status == RUNNING);
        if (type == M_REACTOR) reactorShell::keep(level,x,y,z,*u);
        if (be == openBe)
            snapshotNetwork(net,access.tx,(uint32_t)tick);
    }
    if (isFactory(type))
        tickFactory(type, be, *u, exchange);
    else if (!networkBar(type))
        u->status = process(type, be, c, tank);
    // Only local processors and factories can change between exchanges.
    // The current tick already holds the machine record and its upgrade counts.
    if (be == openBe && (exchange || !networkBar(type)))
        snapshotOpen(be, type, u);
    if (exchange)
        sounds::run(level, type, x, y, z, *u);
}

// Our block entities never run the furnace's tick: when its burn time crosses 0 it calls FurnaceBlock::setLit,
// which crashes on our block. FurnaceBlockEntity::tick is hooked; a block entity of ours gets its own vtable
// (beVtable, in game memory) on its first tick, whose tick slot is ours, or a game `bx lr` while the mods are
// unloaded (a reload: ZeroM's hooks are off for a moment).
static bool tickIfOurs(void *be)
{
    void *level = field<void *>(be, BE_LEVEL);
    if (!level || !machineBlock)
        return false;
    void *st = stateAt(level, field<int>(be, BE_POS), field<int>(be, BE_POS + 4), field<int>(be, BE_POS + 8));
    int type = typeOfState(st);
    if (type < 0)
        return false;
    if (!isClient(level) && type >= 0 && type < NUM_MACHINES)
        machineBeTick(be, level, type);
    else if (type == M_DRILL && !isClient(level))
        drill::tick(be,level);
    else if (type == M_FOUNDRY) { if (!isClient(level)) foundryBlock::tick(be,level); }
    else if (type >= M_SOLAR && !isClient(level))
        solar::tick(be,level,type);
    return true;
}
static void furnaceTickHook(void *be)
{
    if (tickIfOurs(be)) {
        if (beVtable)
            field<void **>(be, 0) = beVtable;
        return;
    }
    ZEROM_NEXT(furnaceTickHook, beTickRef, be);
}
static void ourBeTick(void *be)   // beVtable's tick slot
{
    if (tickIfOurs(be))
        return;
    field<void **>(be, 0) = static_cast<void **>(gameText(FURNACE_BE_VTABLE));   // not in our block any more
    gameFn<void (*)(void *)>(FN_FURNACE_BE_TICK)(be);
}
static void makeBeVtable(bool canStore)
{
    if (!beVtable && machineBlock && field<uint32_t>(machineBlock, MACHINE_EXTRA) == VT_MAGIC)
        beVtable = field<void **>(machineBlock, MACHINE_EXTRA + 4);   // from before a reload
    if (!beVtable) {
        void **orig = static_cast<void **>(gameText(FURNACE_BE_VTABLE)) - BE_VT_HEADER;
        void **copy = static_cast<void **>(gameNew((BE_VT_HEADER + BE_VT_SLOTS) * sizeof(void *)));
        if (!copy)
            return;
        for (int i = 0; i < BE_VT_HEADER + BE_VT_SLOTS; i++)
            copy[i] = orig[i];
        beVtable = copy + BE_VT_HEADER;
        if (canStore) {   // only a block we made has the extra fields
            field<void **>(machineBlock, MACHINE_EXTRA + 4) = beVtable;
            field<uint32_t>(machineBlock, MACHINE_EXTRA) = VT_MAGIC;
        }
    }
    beVtable[BE_SLOT_TICK] = reinterpret_cast<void *>(ourBeTick);
}

// A real furnace keeps its original rules. Our second slot is fuel, an
// infusion material, a coolant bucket or a filter sample, depending on type.
static bool fuelSlotMayPlace(void *self, SharedPtr *stack)
{
    int type = openType;
    if (type < 0) return ZEROM_NEXT(fuelSlotMayPlace, mayPlaceRef, self, stack);
    return !openRecovery && stack && menuInputs::second(type,stackView(*stack));
}

// the machine type of a furnace block entity in our block (server side), -1 otherwise
static int ownTypeOfBe(void *be)
{
    // only block entities wearing our vtable (ours, server side, ticked once) are looked at: the client's furnace
    // screen has a container that isn't in a level (reading its "level" crashed the game)
    if (!be || !beVtable || field<void **>(be, 0) != beVtable)
        return -1;
    void *level = field<void *>(be, BE_LEVEL);
    if (!level || isClient(level) || !machineBlock)
        return -1;
    void *st = stateAt(level, field<int>(be, BE_POS), field<int>(be, BE_POS + 4), field<int>(be, BE_POS + 8));
    return typeOfState(st);
}
static int machineTypeOfBe(void *be)
{
    const int type = ownTypeOfBe(be);
    return type < NUM_MACHINES ? type : -1;
}
// Both direct and sided insertion go through this predicate. Always inspect
// the receiving block entity. The player can have a different machine open.
static bool machineCanPlace(void *be, int slot, SharedPtr *stack)
{
    int type = machineTypeOfBe(be);
    if (type < 0 && ownTypeOfBe(be) == M_FOUNDRY) return stack && slot != SLOT_OUT && foundryBlock::kindIn(stackView(*stack)) >= 0;
    if (type < 0) return ZEROM_NEXT(machineCanPlace,autoPlaceRef,be,slot,stack);
    return stack && menuInputs::automated(type,slot,stackView(*stack),[&]() {
        Op op;
        return furnaceResult(*stack,op);
    });
}
static void *beOfContainer(void *c)   // Container* (a virtual base) -> the block entity (offset-to-top)
{
    return c ? static_cast<char *>(c) + (*static_cast<int **>(c))[-2] : nullptr;
}
static const char16_t *const MACHINE_TITLES[NUM_MACHINES] = {u"Enrichment Chamber", u"Crusher", u"Energized Smelter",
                                                              u"Heat Generator", u"Metallurgic Infuser", u"Basic Enriching Factory", u"Advanced Enriching Factory", u"Elite Enriching Factory", u"Basic Crushing Factory", u"Advanced Crushing Factory", u"Elite Crushing Factory", u"Basic Smelting Factory", u"Advanced Smelting Factory", u"Elite Smelting Factory", u"Bio-Generator",
    u"Electrolytic Separator", u"Gas-Burning Generator", u"Fission Reactor", u"Builder", u"Waste Barrel",
    u"Basic Energy Cube", u"Advanced Energy Cube", u"Elite Energy Cube", u"Ultimate Energy Cube", u"Purification Chamber", u"Chemical Injection", u"Dissolution Chamber", u"Chemical Washer", u"Crystallizer",
    u"Reaction Chamber", u"Fluid Tank", u"Chemical Tank", u"Coke Oven", u"Garden Cloche", u"Mob Farm"};

// the screen's title: ServerPlayer::openContainer casts the container to InteractionObject and sends slot 6's
// struct (getDisplayName is a different, unused path here)
static int titlesLogged = 0, quickMovesLogged = 0;
// The client can build its menu before the server constructor returns.
// Publish the type before sending the open packet so both copies use the
// same input limit and extra slots. A real furnace has type -1.
static int pendingClientType = -1;
static void displayNameHook(void *out, void *be)
{
    ZEROM_NEXT(displayNameHook, displayNameRef, out, be);
    int type = machineTypeOfBe(be);
    openType = -1;   // a furnace screen opens: ours (below) or a real furnace
    openBe = type >= 0 ? be : nullptr;
    __atomic_store_n(&pendingClientType, type, __ATOMIC_RELEASE);
    if (titlesLogged < 3)
        LOG("title(%08X): ours %d", (unsigned)(uintptr_t)be, type);
    if (type < 0 || !out)
        return;
    if (titlesLogged++ < 3)
        LOG("title of a %s: was size %d / %d, flags %d %d", MACHINE_NAMES[type], field<int>(out, 0x14), field<int>(out, 0x1C + 0x14),
            field<uint8_t>(out, 0x38), field<uint8_t>(out, 0x39));
    openNet = -1, openInf = INF_NONE, openUses = 0;
    openInfuseTip = nullptr;
    openRecovery = feedback::needsRecovery(type,containerOf(be));
    for (volatile int &amount : openReserves) amount = 0;
    Upgrades *u = upgradesOf(be, false);
    // Seed the first frame now. Subsequent updates use the periodic exchange.
    int channels = 0;
    const BlockPos &pos = field<BlockPos>(be,BE_POS);
    void *level = field<void *>(be,BE_LEVEL);
    PipePorts ports = {};
    supply::Access access = {};
    const bool ready = u && level && !isClient(level) && type != M_OVEN;
    if (ready) useWorld(level);
    uint32_t now = ready ? (uint32_t)gameTime(level) : 0;
    NetEnergy *grid = ready ? connect(storage(),level,pos.x,pos.y,pos.z,u,&channels,&ports) : nullptr;
    NetEnergy *net = access.open(level,pos,type,grid,channels,ports,now,true);
    snapshotNetwork(net,access.tx,now);
    access.close(false);
    snapshotOpen(be,type,u);
    openType = type;
    const char16_t *t = MACHINE_TITLES[type];
    int len = 0;
    while (t[len])
        len++;
    gameFn<void (*)(void *, const char16_t *, int)>(FN_WSTRING_ASSIGN)(out, t, len);
}

// triangle (quick move) from the inventory into one of our machines: the furnace only sends smeltable items to
// the input and fuel to the second slot (iron ingots, redstone, enriched items went nowhere)
static void emptyStack(SharedPtr *out)
{
    SharedPtr *e = static_cast<SharedPtr *>(gameData(ITEM_EMPTY));
    out->ptr = e->ptr, out->ctrl = e->ctrl;
    if (int *c = static_cast<int *>(out->ctrl))
        __atomic_fetch_add(&c[1], 1, __ATOMIC_ACQ_REL);
}
// ---- extra slots in the menu: Slots 39+ on our extra container (server) or a dummy one (client) ----
static const uint32_t FN_FURNACE_MENU_CTOR = 0x811F8B3C;   // FurnaceMenu::FurnaceMenu(this, sp<Inventory>*, sp<Container>*)
static const uint32_t FN_SLOT_CTOR = 0x813EB6B4;           // Slot::Slot(this, sp<Container>* (caller keeps it), index, x, y)
static const uint32_t FN_MENU_ADD_SLOT = 0x8101614C;       // AbstractContainerMenu::addSlot(menu, Slot*)
static const int SLOT_OBJ_SIZE = 0x20, SLOT_VT_SLOTS = 20, SLOT_VT_PREFIX = 2;
static const int SLOT_MAY_PLACE = 6, SLOT_MAX_STACK = 11, SLOT_MAX_STACK_ITEM = 12;
struct ExtraSlotMethods {
    void **original;
    void *table[SLOT_VT_PREFIX + SLOT_VT_SLOTS];
    void **methods() { return table + SLOT_VT_PREFIX; }
};
enum SlotRules { EXTRA_SLOT, INPUT_SLOT, SAMPLE_SLOT, SLOT_RULES };
static ExtraSlotMethods *slotTables[SLOT_RULES];
static void *menuCtorRef = nullptr;
static volatile int clientMenuExtra = 0;       // extra slots of the last client menu (the screen shows them)
static void *clientExtra = nullptr, *clientExtraCtrl = nullptr;
static void *clientMenu = nullptr;   // the open screen's menu (the last client menu made)
static int menuSlotCount(void *menu)
{
    void **first = field<void **>(menu, MENU_SLOTS), **last = field<void **>(menu, MENU_SLOTS + 4);
    return first ? (int)(last - first) : 0;
}
static void *menuSlot(void *menu, int i) { return i >= 0 && i < menuSlotCount(menu) ? field<void **>(menu, MENU_SLOTS)[i] : nullptr; }
static bool ingredientMayPlace(void *, SharedPtr *stack)
{
    int type = openType;
    return !openRecovery && stack && !isFactory(type) && menuInputs::ingredient(type,stackView(*stack),[&]() {
        Op op;
        return furnaceResult(*stack,op);
    });
}
static bool extraMayPlace(void *slot, SharedPtr *stack)
{
    return !openRecovery && stack && menuInputs::extra(openType,field<int>(slot,SLOT_INDEX),stackView(*stack),[&]() {
        Op op;
        return furnaceResult(*stack,op);
    });
}
static int extraMaxStack(void *slot)
{
    int k = field<int>(slot, SLOT_INDEX);
    return k < NUM_UP ? UP_MAX[k] : k < FILTER_FIRST + NUM_FILTERS ? 1 : 64;
}
static int extraMaxStackItem(void *slot, SharedPtr *stack)
{
    int limit = extraMaxStack(slot);
    if (!stack || isEmptyStack(*stack))
        return limit;
    int itemLimit = maxStackOf(field<void *>(stack->ptr, II_ITEM));
    return limit < itemLimit ? limit : itemLimit;
}
static int sampleMaxStack(void *) { return 1; }
static int sampleMaxStackItem(void *, SharedPtr *) { return 1; }
// The client and server may both create the first slot. Publish the complete table
// in one step so a menu never observes a partial copy or a second set of hooks.
static ExtraSlotMethods *slotMethods(void **original, SlotRules rules = EXTRA_SLOT)
{
    ExtraSlotMethods **cache = &slotTables[rules];
    ExtraSlotMethods *current = __atomic_load_n(cache, __ATOMIC_ACQUIRE);
    if (current)
        return current->original == original ? current : nullptr;
    auto *copy = static_cast<ExtraSlotMethods *>(gameNew(sizeof(ExtraSlotMethods)));
    if (!copy)
        return nullptr;
    copy->original = original;
    sceClibMemcpy(copy->table, original - SLOT_VT_PREFIX, sizeof copy->table);
    copy->methods()[SLOT_MAY_PLACE] = reinterpret_cast<void *>(rules == EXTRA_SLOT ? extraMayPlace : ingredientMayPlace);
    if (rules == SAMPLE_SLOT) {
        copy->methods()[SLOT_MAX_STACK] = reinterpret_cast<void *>(sampleMaxStack);
        copy->methods()[SLOT_MAX_STACK_ITEM] = reinterpret_cast<void *>(sampleMaxStackItem);
    } else if (rules == EXTRA_SLOT) {
        copy->methods()[SLOT_MAX_STACK] = reinterpret_cast<void *>(extraMaxStack);
        copy->methods()[SLOT_MAX_STACK_ITEM] = reinterpret_cast<void *>(extraMaxStackItem);
    }
    if (__atomic_compare_exchange_n(cache, &current, copy, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        return copy;
    persistence::dispose(copy);
    return current->original == original ? current : nullptr;
}
static void limitIngredient(void *menu, int type)
{
    void *slot = menuSlot(menu,SLOT_IN);
    if (!slot || field<int>(slot,SLOT_INDEX) != SLOT_IN) return;
    SlotRules rules = menuInputs::inputLimit(type) == 1 ? SAMPLE_SLOT : INPUT_SLOT;
    if (ExtraSlotMethods *methods = slotMethods(field<void **>(slot,0),rules))
        field<void **>(slot,0) = methods->methods();
}
static void addExtraSlots(void *menu, void *c, void *ctrl, int n)
{
    for (int k = 0; k < n; k++) {
        void *slot = gameNew(SLOT_OBJ_SIZE);
        if (!slot)
            return;
        sceClibMemset(slot, 0, SLOT_OBJ_SIZE);
        SharedPtr sp = {c, ctrl, {0, 0}};
        __atomic_fetch_add(&static_cast<int *>(ctrl)[1], 1, __ATOMIC_ACQ_REL);
        gameFn<void *(*)(void *, SharedPtr *, int, int, int)>(FN_SLOT_CTOR)(slot, &sp, k, 0, 0);
        release(sp);
        if (ExtraSlotMethods *methods = slotMethods(field<void **>(slot, 0)))
            field<void **>(slot, 0) = methods->methods();
        gameFn<void *(*)(void *, void *)>(FN_MENU_ADD_SLOT)(menu, slot);
    }
}
static void *menuCtorHook(void *menu, void *inventory, void *container)
{
    void *r = ZEROM_NEXT(menuCtorHook, menuCtorRef, menu, inventory, container);
    if (menuSlotCount(menu) != MENU_EXTRA_FIRST)
        return r;   // not the layout we know
    void *be = beOfContainer(field<void *>(menu, FURNACE_MENU_CONTAINER));
    int type = machineTypeOfBe(be);
    if (type >= 0) {   // server: one of our machines
        limitIngredient(menu,type);
        machineMenu = menu;
        menuSeen = false;
        int n = extraSlotsOf(type);
        Upgrades *u = n ? upgradesOf(be, true) : nullptr;
        void *c = extrasOf(u);
        if (c)
            addExtraSlots(menu, c, u->extraCtrl, n);
        return r;
    }
    // not ours: the screen's menu (made right after the server's) or a real furnace. Its block entity's level
    // is not always the client level (that check missed sometimes: no slots -> crash), so: the next menu
    // after one of ours gets the same extra slots
    type = __atomic_exchange_n(&pendingClientType, -1, __ATOMIC_ACQ_REL);
    clientMenuExtra = 0;
    clientMenu = menu;
    if (type < 0) return r;
    limitIngredient(menu,type);
    int n = extraSlotsOf(type);
    if (n <= 0)
        return r;
    if (!clientExtra)
        clientExtra = newExtra(&clientExtraCtrl);
    if (clientExtra) {
        for (int i = 0; i < MAX_EXTRA; i++)   // the server sends the contents
            if (readSlot(clientExtra, i).item)
                takeFromSlot(clientExtra, i, 64);
        addExtraSlots(menu, clientExtra, clientExtraCtrl, n);
    }
    clientMenuExtra = menuSlotCount(menu) - MENU_EXTRA_FIRST;
    return r;
}
// moves a stack between two menu slots' containers (merging first); returns the number moved
static int moveStack(void *fromSlot, void *toSlot, int max, bool toPlayer = false)
{
    void *src = field<void *>(fromSlot, SLOT_CONTAINER), *dst = field<void *>(toSlot, SLOT_CONTAINER);
    int si = field<int>(fromSlot, SLOT_INDEX), di = field<int>(toSlot, SLOT_INDEX);
    return transferMachineStack(src, si, dst, di, max, toPlayer);
}
// triangle on an extra slot: back into the inventory (stacks first, then empty slots)
static bool quickMoveOutOfExtra(void *menu, int index)
{
    if (index < MENU_EXTRA_FIRST || !menuSlot(menu, index))
        return false;
    void *from = menuSlot(menu, index);
    for (int pass = 0; pass < 2; pass++)
        for (int i = 3; i < MENU_EXTRA_FIRST; i++) {
            void *to = menuSlot(menu, i);
            if (!to)
                continue;
            Slot d = readSlot(field<void *>(to, SLOT_CONTAINER), field<int>(to, SLOT_INDEX));
            if ((pass == 0) != (d.item != nullptr))
                continue;
            moveStack(from, to, 64, true);
            if (!readSlot(field<void *>(from, SLOT_CONTAINER), field<int>(from, SLOT_INDEX)).item)
                return true;
        }
    return true;
}
static void quickMoveToLane(void *menu, void *from, int type, const Slot &s)
{
    int lanes = lanesOf(type);
    int left = s.count;
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < lanes; ++i) {
            void *to = menuSlot(menu,MENU_EXTRA_FIRST+LANE_IN+i);
            if (!to) continue;
            Slot d = readSlot(field<void *>(to,SLOT_CONTAINER),field<int>(to,SLOT_INDEX));
            if (!pass ? (d.item != s.item || d.aux != s.aux || d.tagged) : d.item != nullptr)
                continue; // merge before filling an empty lane
            left -= moveStack(from,to,64);
            if (left <= 0) return;
        }
    }
}
static bool quickMoveIntoMachine(void *menu, int index)
{
    if (index < 3 || index >= MENU_EXTRA_FIRST) return false;
    void *c = field<void *>(menu,FURNACE_MENU_CONTAINER);
    int type = menu == clientMenu ? openType : machineTypeOfBe(beOfContainer(c));
    if (type < 0) return false; // actual furnace
    if (openRecovery) return true; // retrieval only, no hidden upgrades or lanes
    if (quickMovesLogged++ < 3)
        LOG("quick move slot %d, container %08X: ours %d", index, (unsigned)(uintptr_t)c, type);
    void *from = menuSlot(menu,index);
    if (!from) return true;
    void *src = field<void *>(from,SLOT_CONTAINER);
    int si = field<int>(from,SLOT_INDEX);
    Slot s = readSlot(src,si);
    int target = menuInputs::destination(type,s,[&]() {
        Op op;
        return furnaceResult(src,op,si);
    });
    target = menuInputs::orFuel(type,target,s,readSlot(c,SLOT_IN));
    if (target == MENU_EXTRA_FIRST + LANE_IN)
        quickMoveToLane(menu,from,type,s);
    else if (target >= MENU_EXTRA_FIRST) {
        if (void *to = menuSlot(menu,target))
            moveStack(from,to,UP_MAX[target-MENU_EXTRA_FIRST]);
    } else if (target >= 0)
        transferMachineStack(src,si,c,target,target == SLOT_IN ? menuInputs::inputLimit(type) : 64);
    return true; // an incompatible item must not fall through to furnace routing
}
static void quickMoveHook(SharedPtr *out, void *menu, void *player, int index)
{
    if (menu && (quickMoveOutOfExtra(menu, index) || quickMoveIntoMachine(menu, index))) {
        emptyStack(out);   // "nothing more to move": the caller stops repeating
        return;
    }
    ZEROM_NEXT(quickMoveHook, quickMoveRef, out, menu, player, index);
}

// ---- the screen of one of our machines (client side) ----
// Our FUI movies retain the original furnace controls. The slot, arrow
// and energy controls keep their native input and animation behavior.
static void setLabel(void *label, const char16_t *text)
{
    alignas(8) unsigned char str[0x40];
    sceClibMemset(str, 0, sizeof str);
    gameFn<void (*)(void *, const char16_t *)>(FN_UISTRING_CTOR)(str, text);
    gameFn<void (*)(void *, void *)>(FN_LABEL_SET)(label, str);
    gameFn<void (*)(void *)>(FN_UISTRING_DTOR)(str);
}
static void labelText(char16_t *out, int cap, const char *fmt, int a, int b)
{
    char buf[64], na[16], nb[16];
    fmtThousands(na, a);
    fmtThousands(nb, b);
    sceClibSnprintf(buf, sizeof buf, fmt, na, nb);
    appendAscii(out, 0, cap, buf);
}
static char16_t shownTop[48], shownBottom[48];
static void *shownScene = nullptr;
static bool sameText(const char16_t *a, const char16_t *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static void extendScene(void *scene);
namespace gauges {
static bool update(void *scene, int type);
static void clear();
}
static volatile bool ownScreen = false;   // the open machine shows our screen (its flame is the energy bar)
static void ovenLabels(char16_t *top, char *bottom, int size)
{
    static const struct { const char *action, *tip; } prompts[] = {
        {"Coke first, then steel", "8 s each, no power needed"},
        {"Baking Coal Coke", "Next, move Coke to the left."},
        {"Coal Coke ready", "Move the Coke to the left slot."},
        {"Add Coal Coke on the left", "Bake coal in the centre first."},
        {"Put iron in the centre", "One iron and one Coke make steel."},
        {"Making Steel", "1 Iron Ingot + 1 Coal Coke"},
        {"Steel ready", "Take steel from the right."},
        {"Output blocked", "Empty the slot on the right."},
        {"Check the centre slot", "Use coal or an iron ingot."},
    };
    static_assert(sizeof prompts / sizeof *prompts == OVEN_WRONG + 1, "missing Coke Oven prompt");
    OvenStep step = openOven;
    const auto &prompt = prompts[(unsigned)step <= OVEN_WRONG ? step : BAKE_COAL];
    if (step == MAKING_COKE || step == MAKING_STEEL) {
        char line[48];
        sceClibSnprintf(line, sizeof line, "%s x%d   %ds", step == MAKING_STEEL ? "Steel" : "Coal Coke",
                        (int)openOvenLoad, ovenSeconds(openSteps,openWork));
        appendAscii(top, 0, 48, line);
    } else appendAscii(top, 0, 48, prompt.action);
    const char *hint = prompt.tip;
    if (openSlow) {
        if (step == BAKE_COAL) hint = "Load up to 3 coal in the centre";
        if (step == MAKING_COKE) hint = "While it bakes, smelt 3 iron.";
        if (step == MAKING_STEEL) hint = "Smelt 5 sand for cables and Grid.";
        if (step == TAKE_STEEL) hint = "1 for power, 2 for the Infuser.";
    }
    sceClibSnprintf(bottom, size, "%s", hint);
}
static void farmLabels(char16_t *top, char *out, int size)
{
    const mobs::Card card = mobs::card(openCard);
    const mobs::Drop *aim = openAim;
    const char *mob = card.mob < 0 ? "Mob" : mobs::MOBS[card.mob].name, *rank = mobs::RANK_NAMES[card.rank()];
    char line[48];
    switch (openStatus) {
    case RUNNING:
        sceClibSnprintf(line,sizeof line,"%s  %d%%",aim ? aim->name : mob,100*openWork/(openSteps > 0 ? openSteps : 1));
        appendAscii(top,0,48,line);
        if (card.next()) sceClibSnprintf(out,size,"%s %d/%d kills   %d FE/t",rank,card.kills,card.next(),openRate);
        else sceClibSnprintf(out,size,"%s, 2 at a time   %d FE/t",rank,openRate);
        return;
    case NEED_CARD: sceClibSnprintf(out,size,"Carry a card and kill a mob"); return;
    case CARD_BLANK: sceClibSnprintf(out,size,"Carry it, then kill a mob"); return;
    case CARD_NEW: sceClibSnprintf(out,size,"%s: %d of %d so far",mob,card.kills,mobs::NEED[mobs::BRONZE]); return;
    case AIM_WRONG: sceClibSnprintf(out,size,"Aim takes one drop of this mob"); return;
    case AIM_RANK:
        sceClibSnprintf(out,size,"Aiming here needs %s",mobs::RANK_NAMES[aim ? mobs::aimRank(*aim) : (int)mobs::SILVER]);
        return;
    case NO_BIO: case NO_COKE:
        sceClibSnprintf(out,size,mobs::killsPerCycle(card.rank()) > 1 ? "Two, one for each kill" : "One for every kill");
        return;
    case NO_RF: case NO_POWER: sceClibSnprintf(out,size,"Supply %d FE/t or more",openNeed); return;
    case BLOCKED: sceClibSnprintf(out,size,"Empty the drops or link items"); return;
    default: sceClibSnprintf(out,size,"%s card",rank); return;
    }
}
static void updateMachineLabels(void *scene)
{
    int type = openType;
    if (!scene || type < 0 || type >= NUM_MACHINES)
        return;
    static unsigned lastRevision;
    unsigned revision = __atomic_load_n(&screenRevision, __ATOMIC_ACQUIRE);
    if (shownScene == scene && lastRevision == revision) return;
    lastRevision = revision;
    if (ownScreen)
        extendScene(scene);
    bool meters = ownScreen && gauges::update(scene, type);
    char16_t top[48], bottom[48];
    static const char *const INF_LABEL[NUM_INF] = {"Infuse: empty", "Carbon", "Redstone", "Diamond"};
    if (openRecovery) {
        appendAscii(top, 0, 48, "Remove old items");
        appendAscii(bottom, 0, 48, "Then reopen this machine");
    } else if (industrial(type)) {
        char buf[48];
        appendAscii(top, 0, 48, workText(openStatus));
        if ((type == M_CHEM_TANK || type == M_FLUID_TANK) && openStatus == BUFFERING)
            appendAscii(top,0,48,"Network tank");
        if (isCube(type) && openStatus == NO_RF)
            appendAscii(top,0,48,"Standalone RF");
        if (type == M_OVEN)
            ovenLabels(top,buf,sizeof buf);
        else if (type == M_CLOCHE) {
            const char *crop = openCrop;
            if (openStatus == RUNNING && crop) {
                sceClibSnprintf(buf,sizeof buf,"Growing %s  %d%%",crop,100*openWork/CLOCHE_STEPS);
                appendAscii(top,0,48,buf);
                sceClibSnprintf(buf,sizeof buf,"%d FE/t   %d every 30 s",openRate,openCropYield);
            } else if (openStatus == CROP_STOCKED || openStatus == BIO_STOCKED)
                sceClibSnprintf(buf,sizeof buf,"Resumes below %d in storage",CLOCHE_STOCK);
            else if (openStatus == NEED_WATER)
                sceClibSnprintf(buf,sizeof buf,"Use a Sink or Fluid Tank");
            else if (openStatus == NO_RF || openStatus == NO_POWER)
                sceClibSnprintf(buf,sizeof buf,"Supply 8 FE/t to grow");
            else if (openStatus == BLOCKED)
                sceClibSnprintf(buf,sizeof buf,"Empty the output or link items");
            else
                sceClibSnprintf(buf,sizeof buf,"One plant keeps growing");
        } else if (type == M_FARM) {
            farmLabels(top,buf,sizeof buf);
        } else if (type == M_FLUID_TANK && meters)
            sceClibSnprintf(buf,sizeof buf," ");      // the bucket in the slot says it
        else if (type == M_FLUID_TANK)
            sceClibSnprintf(buf,sizeof buf,"%d / 16000 mB",openWork);
        else if (type == M_CHEM_TANK && meters)
            sceClibSnprintf(buf,sizeof buf,openStatus == LOCAL_TANK ? "Gas Pipe to Separator" : "16,000 mB per gas");
        else if (type == M_CHEM_TANK) {
            if (openStatus != NO_GAS) {
                sceClibSnprintf(buf,sizeof buf,"H2 %d  O2 %d",storedH2,storedO2);
                appendAscii(top,0,48,buf);
            }
            sceClibSnprintf(buf,sizeof buf,"Ethylene %d mB",storedEthylene);
        } else if (type == M_PRC && meters)
            sceClibSnprintf(buf,sizeof buf," ");
        else if (type == M_PRC)
            sceClibSnprintf(buf,sizeof buf,"Ethylene %d mB",openWork);
        else if (isCube(type)) {
            if (meters) {
                char capacity[16];
                fmtThousands(capacity,cubeCapacity(type));
                sceClibSnprintf(buf,sizeof buf,openWireless ? "Linked   Max %s kFE" : "Capacity %s kFE",capacity);
            } else if (openWireless) sceClibSnprintf(buf,sizeof buf,"Linked   %d kFE",openWork);
            else sceClibSnprintf(buf, sizeof buf, "%d / %d kFE", openWork, cubeCapacity(type));
        }
        else if (chemical(type))
            sceClibSnprintf(buf, sizeof buf, "Filter left   %d FE/t", openRate);
        else if (type == M_REACTOR) {
            if (meters)
                sceClibSnprintf(buf,sizeof buf,"Fuel %d%%    +%d FE/t",100*openWork/REACTOR_CYCLES,openRate);
            else if (openWater < 0)
                sceClibSnprintf(buf, sizeof buf, "Water source   +%d FE/t", openRate);
            else
                sceClibSnprintf(buf, sizeof buf, "%d mB   +%d FE/t", openWater, openRate);
        } else if (type == M_BUILDER) {
            int y = openY - 2 - openWork / QUARRY_LAYER;
            sceClibSnprintf(buf, sizeof buf, "7x7   Y %d   %d FE/t", y > 0 ? y : 0, openRate);
        } else if (openStatus == NO_WASTE)
            sceClibSnprintf(buf,sizeof buf," ");
        else
            sceClibSnprintf(buf, sizeof buf, "Decay in %d s", (DECAY_CYCLES - openWork + 1) / 2);
        appendAscii(bottom, 0, 48, buf);
    } else if (usesGas(type)) {
        const auto link = feedback::gasLink(openRoutes);
        if (link.action) {
            appendAscii(top, 0, 48, link.action);
            appendAscii(bottom, 0, 48, link.detail);
        } else if (meters) {
            if (type == M_GAS) {
                labelText(top, 48, openNet >= openNetCapacity ? "Grid full   %s FE" :
                          openDirect & PIPE_RF ? "Cube %s FE" : "Net %s FE", openNet, 0);
                labelText(bottom, 48, "Producing %s FE/t", openRate, 0);
            } else {
                appendAscii(top, 0, 48, openStatus == RUNNING ?
                            (openDirect & PIPE_GAS ? "Filling tank" : "Filling network") : workText(openStatus));
                if (openStatus == NEED_WATER)
                    appendAscii(bottom, 0, 48, "Sink or bucket");
                else if (openStatus == WAIT_GAS_JOB)
                    appendAscii(bottom, 0, 48, "Burner connected");
                else
                    labelText(bottom, 48, "Using %s FE/t", openRate, 0);
            }
        } else {
            char buf[48];
            sceClibSnprintf(buf, sizeof buf, "H2 %d  O2 %d mB", openH2, openO2);
            appendAscii(bottom, 0, 48, buf);
            if (type == M_GAS)
                labelText(top, 48, "Net %s FE  +%s FE/t", openNet, openRate);
            else if (openStatus != RUNNING && openStatus != IDLE)
                appendAscii(top, 0, 48, workText(openStatus));
            else if (openWater < 0)
                appendAscii(top, 0, 48, "Water source");
            else
                labelText(top, 48, "Water %s mB", openWater, 0);
        }
    } else if (isGenerator(type)) {
        if (const char *hint = feedback::powerHint(openRoutes))
            appendAscii(top, 0, 48, hint);
        else if (openNet >= openNetCapacity)
            labelText(top, 48, "Grid full   %s FE", openNet, 0);
        else
            labelText(top, 48, openDirect & PIPE_RF ? "Cube %s FE" : "Net %s FE", openNet, 0);
        if (const char *tip = openFuelTip)
            appendAscii(bottom, 0, 48, tip);
        else
            labelText(bottom, 48, "Fuel %s s", openBurn, 0);
    } else {
        labelText(top, 48, "Energy %s FE", openEnergy, 0);   // the label holds about 16 characters
        if (type == M_INFUSE) {
            int inf = openInf;
            if (openStatus == BLOCKED || openStatus == NO_POWER) {
                appendAscii(bottom, 0, 48, workText(openStatus));
            } else if (const char *tip = openInfuseTip) {
                appendAscii(bottom, 0, 48, tip);
            } else if (inf <= INF_NONE || inf >= NUM_INF) {
                bool any = openReserves[INF_CARBON] || openReserves[INF_REDSTONE] || openReserves[INF_DIAMOND];
                appendAscii(bottom, 0, 48, any ? "Check reserves" : INF_LABEL[0]);
            }
            else {
                char buf[48];
                int uses = openUses, amount = openReserves[inf];
                if (uses >= 0)
                    sceClibSnprintf(buf, sizeof buf, "%s %d use%s", INF_LABEL[inf], uses, uses == 1 ? "" : "s");
                else if (amount == INFUSE_MAX)
                    sceClibSnprintf(buf, sizeof buf, "%s full", INF_LABEL[inf]);
                else
                    sceClibSnprintf(buf, sizeof buf, "%s %d pts", INF_LABEL[inf], amount);
                appendAscii(bottom, 0, 48, buf);
            }
        } else if (isFactory(type)) {
            char buf[48];
            if (openWorking)
                sceClibSnprintf(buf, sizeof buf, "%d/%d lanes active",openWorking,lanesOf(type));
            else if (!(openRoutes & PIPE_RF) && !openEnergy)
                sceClibSnprintf(buf, sizeof buf, "%d lanes - Need RF",lanesOf(type));
            else if (openStatus == NO_POWER || openStatus == BLOCKED || openStatus == BAD_INPUT)
                sceClibSnprintf(buf, sizeof buf, "%s",workText(openStatus));
            else
                sceClibSnprintf(buf, sizeof buf, "%d lanes idle",lanesOf(type));
            appendAscii(bottom, 0, 48, buf);
        } else if (openStatus == RUNNING)
            labelText(bottom, 48, "Using %s FE/t", openRate, 0);
        else if (openStatus == NO_POWER)
            appendAscii(bottom, 0, 48, "Add fuel or RF");
        else if (openStatus == NEED_INPUT)
            appendAscii(bottom, 0, 48, " ");         // the faint items in the slots say it
        else
            appendAscii(bottom, 0, 48, workText(openStatus));
    }
    if (scene != shownScene) {   // a new screen: its labels still say Ingredient / Fuel
        shownScene = scene;
        shownTop[0] = shownBottom[0] = 0;
    }
    if (!sameText(top, shownTop)) {
        setLabel(static_cast<char *>(scene) + SCENE_INGREDIENT_LABEL, top);
        sceClibMemcpy(shownTop, top, sizeof top);
    }
    if (!sameText(bottom, shownBottom)) {
        setLabel(static_cast<char *>(scene) + SCENE_FUEL_LABEL, bottom);
        sceClibMemcpy(shownBottom, bottom, sizeof bottom);
    }
}
static void sceneTickHook(void *scene)
{
    // The native tick finishes constructing a new scene before binding.
    ZEROM_NEXT(sceneTickHook, sceneTickRef, scene);
    updateMachineLabels(scene);
}
// ---- our own screen files (FUI, tools/fui.py) ----
// Per-machine overrides keep their ZmMek<n>Vita.fui filenames under ux0:data/zerom.
// Built-in screens use ZmWks<n> to share identical layouts across machine types.
// The game copies the UI bytes when it loads them.
struct UiFile {
    char16_t name[24];
    void *data;
    int length;
};
static UiFile uiFiles[NUM_MACHINES];
static const char16_t *const SCREEN_NAMES[NUM_MACHINES] = {u"ZmMek0", u"ZmMek1", u"ZmMek2", u"ZmMek3", u"ZmMek4",
    u"ZmMekA", u"ZmMekB", u"ZmMekC", u"ZmMekD", u"ZmMekE", u"ZmMekF", u"ZmMekG", u"ZmMekH", u"ZmMekI", u"ZmMekJ", u"ZmMekK", u"ZmMekL", u"ZmMekM", u"ZmMekN", u"ZmMekO",
    u"ZmMekP", u"ZmMekQ", u"ZmMekR", u"ZmMekS", u"ZmMekT", u"ZmMekU", u"ZmMekV", u"ZmMekW", u"ZmMekX", u"ZmMekY", u"ZmMekZ", u"ZmMek5", u"ZmMek6", u"ZmMek7", u"ZmMek8"};
static bool sameText16(const char16_t *a, const char16_t *b, int len)
{
    for (int i = 0; i < len; i++)
        if (a[i] != b[i])
            return false;
    return b[len] == 0;
}
#define MACHINE_UI(id) {SCREEN_ZmMek##id, sizeof SCREEN_ZmMek##id, GAUGES_ZmMek##id, MOVIE_ZmMek##id}
static const struct {
    const unsigned char *data;
    int length;
    const char *gauges;
    const char16_t *layout;
} BUILT_IN_SCREENS[] = {
    MACHINE_UI(0), MACHINE_UI(1), MACHINE_UI(2), MACHINE_UI(3), MACHINE_UI(4), MACHINE_UI(A),
    MACHINE_UI(B), MACHINE_UI(C), MACHINE_UI(D), MACHINE_UI(E), MACHINE_UI(F), MACHINE_UI(G),
    MACHINE_UI(H), MACHINE_UI(I), MACHINE_UI(J), MACHINE_UI(K), MACHINE_UI(L), MACHINE_UI(M),
    MACHINE_UI(N), MACHINE_UI(O), MACHINE_UI(P), MACHINE_UI(Q), MACHINE_UI(R), MACHINE_UI(S),
    MACHINE_UI(T), MACHINE_UI(U), MACHINE_UI(V), MACHINE_UI(W), MACHINE_UI(X), MACHINE_UI(Y),
    MACHINE_UI(Z), MACHINE_UI(5), MACHINE_UI(6), MACHINE_UI(7), MACHINE_UI(8),
};
#undef MACHINE_UI
static_assert(sizeof BUILT_IN_SCREENS / sizeof BUILT_IN_SCREENS[0] == NUM_MACHINES, "missing machine screen");
static UiFile *uiFile(const char16_t *name, int len)
{
    for (UiFile &f : uiFiles)
        if (f.data && sameText16(name, f.name, len))
            return &f;
    for (UiFile &f : uiFiles) {
        if (f.data)
            continue;
        if (len >= 24)
            return nullptr;
        char path[96];
        int n = sceClibSnprintf(path, sizeof path, "ux0:data/zerom/");
        for (int i = 0; i < len && n < 90; i++)
            path[n++] = (char)name[i];
        path[n] = 0;
        SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
        if (fd < 0) {   // the screen built into the mod
            for (int t = 0; t < NUM_MACHINES; t++)
                if (len == 14 && sameText16(name, SCREEN_NAMES[t], 6) && name[6] == u'V') {
                    for (int i = 0; i < len; i++)
                        f.name[i] = name[i];
                    f.name[len] = 0;
                    f.data = const_cast<unsigned char *>(BUILT_IN_SCREENS[t].data);
                    f.length = BUILT_IN_SCREENS[t].length;
                    return &f;
                }
            sceClibPrintf("[MekanismMod] screen file %s: missing (%08X)\n", path, fd);
            return nullptr;
        }
        int size = (int)sceIoLseek(fd, 0, SCE_SEEK_END);
        sceIoLseek(fd, 0, SCE_SEEK_SET);
        void *data = size > 0 && size < 4 << 20 ? gameNew(size) : nullptr;   // kept: a few KB per screen
        if (!data || sceIoRead(fd, data, size) != size) {
            sceIoClose(fd);
            return nullptr;
        }
        sceIoClose(fd);
        for (int i = 0; i < len; i++)
            f.name[i] = name[i];
        f.name[len] = 0;
        f.data = data, f.length = size;
        sceClibPrintf("[MekanismMod] screen file %s: %d bytes\n", path, size);
        return &f;
    }
    return nullptr;
}
static void *uiLookupHook(void *out, void *controller, void *name)
{
    int cap = field<int>(name, 0x18), len = field<int>(name, 0x14);
    const char16_t *text = cap >= 8 ? field<const char16_t *>(name, 4) : reinterpret_cast<const char16_t *>(static_cast<char *>(name) + 4);
    if (len == 14 && text[0] == u'Z' && text[1] == u'm' && text[2] == u'W' && sameText16(text + 6, u"Vita.fui", 8)) {
        for (const auto &layout : BUILT_IN_SCREENS) {
            if (!sameText16(text, layout.layout, 6)) continue;
            field<const unsigned char *>(out, 0) = layout.data;
            field<int>(out, 4) = layout.length;
            return out;
        }
    }
    if (len > 5 && text[0] == u'Z' && text[1] == u'm' && text[2] == u'M' && text[3] == u'e' && text[4] == u'k')
        if (UiFile *f = uiFile(text, len)) {
            field<void *>(out, 0) = f->data;
            field<int>(out, 4) = f->length;
            return out;
        }
    return ZEROM_NEXT(uiLookupHook, uiLookupRef, out, controller, name);
}
static bool useOwnScreens = true;
static void moviePathHook(void *out, void *scene)
{
    ZEROM_NEXT(moviePathHook, moviePathRef, out, scene);
    int type = openType;
    ownScreen = false;
    gauges::clear();
    shownScene = nullptr;   // a screen is being made: its labels need our texts again (it may reuse an address)
    if (!useOwnScreens || type < 0 || type >= NUM_MACHINES)
        return;
    if (openRecovery) {
        // An old machine or hopper may have filled a slot now hidden by
        // the layout. Offer all three native slots for safe retrieval.
        gameFn<void (*)(void *, const char16_t *, int)>(FN_WSTRING_ASSIGN)(
            out, BUILT_IN_SCREENS[M_CRYSTAL].layout, 6);
        ownScreen = true;
        return;
    }
    char16_t want[24];
    int len = 0;
    for (; SCREEN_NAMES[type][len]; len++)
        want[len] = SCREEN_NAMES[type][len];
    want[len] = 0;
    sceClibMemcpy(want + len, u"Vita.fui", 9 * sizeof(char16_t));
    UiFile *file = uiFile(want, len + 8);
    if (!file)   // no file for this machine: the furnace screen
        return;
    const auto &builtIn = BUILT_IN_SCREENS[type];
    const char16_t *movie = file->data == builtIn.data ? builtIn.layout : SCREEN_NAMES[type];
    gameFn<void (*)(void *, const char16_t *, int)>(FN_WSTRING_ASSIGN)(out, movie, len);
    ownScreen = true;
}

// ---- the energy bar's hover text: section 9 of our screens ----
// The container screens hit-test the pointer against every section from first (iface+0x54) to max (iface+0x58,
// exclusive); a section that is no slot list shows GetSectionHoverText(section). Our screens get a copy of the
// interface vtable (IUIScene_AbstractContainerMenu, virtual base at scene+0x668; its thunks read offsets in
// front of it, so those 0x84 bytes are copied too) with section 9 = the energy bar (the FurnaceFire control's
// rectangle). The copies live in game memory; on unload their slots get the game's functions back.
static const int IFACE_OFFSET = 0x668, IFACE_PREFIX = 0x84, IFACE_SLOTS = 32, BAR_SECTION = 9, LIST_SECTION = 10;
// the upgrade slots: a slot list "Upgrades" in our .fui, set up like the scene's own lists (mapElementsAndNames)
static const uint32_t FN_SLOTLIST_CTOR = 0x81631A40, FN_CONTROL_SETUP = 0x815E35D0, FN_SLOTLIST_ADD = 0x81631A18,
                      FN_STD_STRING_CTOR = 0x819778C8, FN_SCENE_ADD_CONTROL = 0x81AA00B0, FN_GAME_DELETE = 0x81B06A84;
static const int SLOTLIST_SIZE = 0x5C, SCENE_MAIN_PANEL = 0xFC, SCENE_CONTROLS = 0xB4, CTRL_RENDER_NODE = 0x2C;
static void addHoverLine(void *vec, const char *text);
#include "gauge_view.inc"
#include "ghost_view.inc"
// Our slot lists: named slot lists in the .fui showing extra slots `first`..`first + count - 1` (menu slots
// 39 + first..), as sections 10, 11, ... (a list the menu has no slots for stays off). Factories add more.
struct ExtraList {
    const char *name;
    int first, count, cols;   // extra slot range, columns (lanes lists: the factory's lanes, one row)
    void *ctrl;               // our UIControl_SlotList (kept, set up again for each screen)
    int shown;                // slots shown now (0: off)
};
static ExtraList extraLists[] = {
    {"Upgrades", 0, NUM_UP, 1, nullptr, 0},
    {"Filter", NUM_UP, 8, 4, nullptr, 0},
    {"Inputs", LANE_IN, MAX_LANES, MAX_LANES, nullptr, 0},
    {"Outputs", LANE_OUT, MAX_LANES, MAX_LANES, nullptr, 0},
};
static const int NUM_LISTS = sizeof extraLists / sizeof extraLists[0];
static ExtraList *listOf(int section)
{
    int k = section - LIST_SECTION;
    return k >= 0 && k < NUM_LISTS && !gauges::row(section) ? &extraLists[k] : nullptr;
}
static bool readout(int s) { return s == BAR_SECTION || gauges::row(s); }
static bool ours(int section) { return readout(section) || listOf(section); }
static const int IFACE_CURRENT = 0x48, IFACE_MAX = 0x58, SCENE_FIRE = 0x590;
static const int CTRL_X = 0x34, CTRL_Y = 0x38, CTRL_W = 0x3C, CTRL_H = 0x40;
static const uint32_t FN_HTML_STRING_CTOR = 0x8120C024;    // (this, wstring* text, colour, italic, indent, size)
static const uint32_t FN_HTML_VECTOR_PUSH = 0x819B7024;    // vector<HtmlString>::push_back(vector*, HtmlString*)
static const int HTML_WHITE = 0x1B5, HTML_STRING_SIZE = 0x28;
enum { IF_IS_SLOT_LIST = 0, IF_CAN_FOCUS = 1, IF_COLUMNS = 3, IF_ROWS = 4, IF_DIRECTION = 5, IF_POSITION = 6,
       IF_ITEM_DATA = 7, IF_START_OFFSET = 17, IF_TREE_FOCUS = 18, IF_SET_FOCUS = 19, IF_SELECT_SLOT = 20, IF_HOVER_TEXT = 23, IF_GET_SLOT = 25,
       IF_SLOT_EMPTY = 26, IF_TOOLTIPS = 28 };
struct IfaceCopy {
    void **orig;    // the game's vtable (address point)
    void **copy;    // ours (address point)
};
static IfaceCopy ifaceCopies[4];
static void **ifaceOrig(void *iface)
{
    void **vt = field<void **>(iface, 0);
    for (IfaceCopy &c : ifaceCopies)
        if (c.copy == vt)
            return c.orig;
    return vt;
}
template <typename F> static F origIface(void *iface, int slot) { return reinterpret_cast<F>(ifaceOrig(iface)[slot]); }
static void *sceneOf(void *iface) { return static_cast<char *>(iface) - IFACE_OFFSET; }
static char *barControl(void *iface) { return static_cast<char *>(sceneOf(iface)) + SCENE_FIRE; }
// The bars are places to look at, not slots: the stick glides over them, the D-pad stops on them. The game
// centres the pointer on whatever may have the focus, so a bar has it only at the moment a press lands there.
static DpadWatch dpad;
static int landing = -1;
static const int IFACE_COLUMN = 0x4C, IFACE_ROW = 0x50;
static bool barShown(void *i, int s)          // passive machines keep the power bar off the stage
{
    return gauges::row(s) || (s == BAR_SECTION && field<int>(i,IFACE_MAX) > BAR_SECTION && field<float>(barControl(i),CTRL_X) >= 0);
}
static bool barFocus(void *i, int s)
{
    if (landing == s) { landing = -1; return true; }
    return field<int>(i,IFACE_CURRENT) == -1 && barShown(i,s);        // Extras asks this when the D-pad starts between slots
}
static void barTick(void *i, int s)           // the game measures every section once in a tick, before it looks at the press
{
    if (s == BAR_SECTION && zm->getButtons) dpad.look(zm->getButtons(),uint32_t(sceKernelGetProcessTimeWide()));
    // It cancels a press on a section without slots unless this says "no slot".
    if (field<int>(i,IFACE_CURRENT) == s) field<int>(i,IFACE_COLUMN) = field<int>(i,IFACE_ROW) = -1;
}

static bool ifIsSlotList(void *i, int s)
{
    if (listOf(s))
        return true;
    return readout(s) ? false : origIface<bool (*)(void *, int)>(i, IF_IS_SLOT_LIST)(i, s);
}
static const int FURNACE_SECTION_IN = 6, FURNACE_SECTION_OUT = 8;
static unsigned ifCanFocus(void *i, int s)
{
    if (ExtraList *l = listOf(s))
        return l->shown > 0;
    if (!openRecovery && s >= FURNACE_SECTION_IN && s <= FURNACE_SECTION_OUT) {
        int slot = origIface<int (*)(void *,int)>(i,IF_START_OFFSET)(i,s);
        if (unsigned(slot) < 3 && (feedback::captions(openType).hidden() & (1u << slot)))
            return 0;
    }
    return readout(s) ? barFocus(i,s) : origIface<unsigned (*)(void *, int)>(i, IF_CAN_FOCUS)(i, s);
}
static int ifColumns(void *i, int s)
{
    if (ExtraList *l = listOf(s))
        return l->cols;
    return readout(s) ? 1 : origIface<int (*)(void *, int)>(i, IF_COLUMNS)(i, s);
}
static int ifRows(void *i, int s)
{
    if (ExtraList *l = listOf(s))
        return l->shown > 0 ? (l->shown + l->cols - 1) / l->cols : 1;
    return readout(s) ? 1 : origIface<int (*)(void *, int)>(i, IF_ROWS)(i, s);
}
static int ifStartOffset(void *i, int s)
{
    if (ExtraList *l = listOf(s))
        return MENU_EXTRA_FIRST + l->first;
    if (readout(s)) return 0;
    return origIface<int (*)(void *, int)>(i, IF_START_OFFSET)(i, s);
}
static unsigned ifDirection(void *i, int s, int tap, int *x, int *y)
{
    // Only switch lists at a D-pad boundary. From a bar only the D-pad itself moves on: a nudge of the stick stays.
    landing = -1;
    if (tap >= machineNav::UP && tap <= machineNav::RIGHT && x && y && (!readout(s) || dpad.pressed(tap))) {
        feedback::Captions roles = feedback::captions(openType);
        bool recovery = openRecovery;
        int lanes = extraLists[2].shown;
        machineNav::Layout layout{
            recovery || roles.second, recovery || roles.input, recovery || roles.output,
            lanes == extraLists[3].shown ? lanes : 0, extraLists[0].shown, extraLists[1].shown == NUM_FILTERS,
            lanes ? 0 : extraLists[3].shown, extraLists[1].shown == 1, barShown(i,BAR_SECTION), gauges::count
        };
        const bool gauge = gauges::row(s);
        machineNav::Cell next;
        if (layout.cross(gauge ? machineNav::GAUGES : s,tap,*x,gauge ? s - gauges::first : *y,next)) {
            *x = next.x;
            *y = next.y;
            if (next.section == machineNav::GAUGES) next.section = gauges::first + next.y;
            if (readout(next.section)) landing = next.section;
            return next.section;
        }
    }
    if (ours(s))
        return s;
    return origIface<unsigned (*)(void *, int, int, int *, int *)>(i, IF_DIRECTION)(i, s, tap, x, y);
}
static void ifPosition(void *i, int s, float *pos)
{
    if (auto *r = gauges::row(s)) {
        pos[0] = r->x;
        pos[1] = r->y;
        return;
    }
    if (ExtraList *l = listOf(s)) {
        pos[0] = l->ctrl ? field<float>(l->ctrl, CTRL_X) : 0;
        pos[1] = l->ctrl ? field<float>(l->ctrl, CTRL_Y) : 0;
        return;
    }
    if (s != BAR_SECTION)
        return origIface<void (*)(void *, int, float *)>(i, IF_POSITION)(i, s, pos);
    pos[0] = field<float>(barControl(i), CTRL_X);
    pos[1] = field<float>(barControl(i), CTRL_Y);
}
static void ifItemData(void *i, int s, int item, float *pos, float *size)
{
    if (readout(s)) barTick(i,s);
    if (ExtraList *l = listOf(s)) {   // a slot list: relative to the section
        int rows = ifRows(i, s);
        size[0] = l->ctrl ? field<float>(l->ctrl, CTRL_W) / l->cols : 1;
        size[1] = l->ctrl ? field<float>(l->ctrl, CTRL_H) / rows : 1;
        pos[0] = (item % l->cols) * size[0];
        pos[1] = (item / l->cols) * size[1];
        return;
    }
    if (gauges::row(s)) {
        ifPosition(i, s, pos);
        size[0] = gauges::machine == M_GAS || isCube(gauges::machine) ? 219 : 234;
        size[1] = 16;
        return;
    }
    if (s != BAR_SECTION)
        return origIface<void (*)(void *, int, int, float *, float *)>(i, IF_ITEM_DATA)(i, s, item, pos, size);
    pos[0] = field<float>(barControl(i), CTRL_X);   // a section that is no slot list: absolute
    pos[1] = field<float>(barControl(i), CTRL_Y);
    size[0] = field<float>(barControl(i), CTRL_W);
    size[1] = field<float>(barControl(i), CTRL_H);
}
static bool ifTreeFocus(void *i, int s)
{
    return readout(s) ? true : origIface<bool (*)(void *, int)>(i, IF_TREE_FOCUS)(i, s);
}
static void ifSetFocus(void *i, int s, int pad)
{
    if (!ours(s))
        origIface<void (*)(void *, int, int)>(i, IF_SET_FOCUS)(i, s, pad);
}
// the furnace's setSectionSelectedSlot highlights through its own list of the section: none for ours (null ->
// crash when the pointer reached the upgrade slots)
static void ifSelectSlot(void *i, int s, int x, int y, bool pointer)
{
    if (!ours(s))
        origIface<void (*)(void *, int, int, int, bool)>(i, IF_SELECT_SLOT)(i, s, x, y, pointer);
}
static void *ifGetSlot(void *i, int s, int index)
{
    if (ExtraList *l = listOf(s))
        return clientMenu && (unsigned)index < (unsigned)l->shown ? menuSlot(clientMenu, MENU_EXTRA_FIRST + l->first + index) : nullptr;
    return readout(s) ? nullptr : origIface<void *(*)(void *, int, int)>(i, IF_GET_SLOT)(i, s, index);
}
static bool ifSlotEmpty(void *i, int s, int index)
{
    if (listOf(s)) {
        void *slot = ifGetSlot(i, s, index);
        return !slot || !readSlot(field<void *>(slot, SLOT_CONTAINER), field<int>(slot, SLOT_INDEX)).item;
    }
    return readout(s) ? true : origIface<bool (*)(void *, int, int)>(i, IF_SLOT_EMPTY)(i, s, index);
}
static void addHoverLine(void *vec, const char *text)
{
    char16_t wide[64];
    appendAscii(wide, 0, 64, text);
    alignas(8) unsigned char html[HTML_STRING_SIZE];
    sceClibMemset(html, 0, sizeof html);
    {
        GameString str(wide);
        gameFn<void (*)(void *, void *, int, bool, bool, int)>(FN_HTML_STRING_CTOR)(html, &str.s, HTML_WHITE, false,
                                                                                  false, 0);
    }
    gameFn<void (*)(void *, void *)>(FN_HTML_VECTOR_PUSH)(vec, html);   // copies it
    gameFn<void (*)(void *)>(zitems::FN_WSTRING_DTOR)(html);          // our HtmlString's text
}
static void *ifHoverText(void *i, int s)
{
    if (!readout(s))
        return origIface<void *(*)(void *, int)>(i, IF_HOVER_TEXT)(i, s);
    void *vec = gameNew(16);   // vector<HtmlString>: the game deletes it
    if (!vec) return nullptr;
    sceClibMemset(vec, 0, 16);
    if (auto *r = gauges::row(s)) {
        gauges::hover(vec, *r);
        return vec;
    }
    char line[64], a[16], b[16];
    if (openType == M_OVEN) {
        sceClibSnprintf(line,sizeof line,"%s",openSlow ? "Up to 3 at once. Coke 90s, steel 60s" : "Passive heat, 8 seconds per operation");
    } else if (openType == M_BARREL) {
        sceClibSnprintf(line,sizeof line,"Passive decay, 60 seconds per core");
    } else if (openType == M_CHEM_TANK || openType == M_FLUID_TANK) {
        sceClibSnprintf(line,sizeof line,"Passive tank, no RF needed.");
    } else if (isCube(openType) && !(openRoutes & PIPE_RF)) {
        sceClibSnprintf(line,sizeof line,"Link a generator with RF Cable.");
    } else if (networkBar(openType)) {
        if (const char *hint = feedback::powerHint(openRoutes)) {
            sceClibSnprintf(line,sizeof line,"%s",hint);
        } else {
            fmtThousands(a, openNet > 0 ? openNet : 0);
            fmtThousands(b, openNetCapacity);
            sceClibSnprintf(line, sizeof line, openDirect & PIPE_RF ? "Cube %s / %s FE" : "Network %s / %s FE", a, b);
        }
        addHoverLine(vec, line);
        sceClibSnprintf(line, sizeof line, (openType == M_SEPARATOR || openType == M_BUILDER || openType == M_CLOCHE || openType == M_FARM || openType == M_PRC || chemical(openType) ||
            (isCube(openType) && openStatus == CHARGING)) ? "Using: %d FE/t" : "Producing: %d FE/t", openRate);
    } else {
        fmtThousands(a, openEnergy);
        fmtThousands(b, openEnergyMax);
        sceClibSnprintf(line, sizeof line, "Energy: %s / %s FE", a, b);
        addHoverLine(vec, line);
        sceClibSnprintf(line, sizeof line, "Using: %d FE/t", openRate);
    }
    addHoverLine(vec, line);
    if (usesGas(openType) && feedback::gasLink(openRoutes).action) {
        if (!(openRoutes & PIPE_RF)) addHoverLine(vec,"RF Cable to cube or controller.");
        if (!(openRoutes & PIPE_GAS)) addHoverLine(vec,"Gas Pipe to tank or controller.");
    }
    if (!gauges::count && openType == M_INFUSE) {
        for (int i = INF_CARBON; i < NUM_INF; ++i) {
            sceClibSnprintf(line,sizeof line,"Stored %s %d / %d",INFUSE_NAMES[i],openReserves[i],INFUSE_MAX);
            addHoverLine(vec,line);
        }
    }
    if (openType == M_SEPARATOR) {
        if (openStatus == WAIT_GAS_JOB)
            addHoverLine(vec, "A burner is connected. Start a gas job.");
        if (!gauges::count && openWater < 0)
            addHoverLine(vec, "Water source");
        else if (!gauges::count) {
            sceClibSnprintf(line,sizeof line,"Water %d / %d mB",openWater,WATER_CAPACITY);
            addHoverLine(vec,line);
        }
    }
    if (!gauges::count && (usesGas(openType) || openType == M_PRC)) {
        sceClibSnprintf(line,sizeof line,"Ethylene %d / %d mB",openEthylene,openGasCapacity);
        addHoverLine(vec,line);
        sceClibSnprintf(line, sizeof line, "Hydrogen %d / %d mB", openH2, openGasCapacity);
        addHoverLine(vec, line);
        sceClibSnprintf(line, sizeof line, "Oxygen %d / %d mB", openO2, openGasCapacity);
        addHoverLine(vec, line);
    }
    if (!isGenerator(openType) && (openUp[UP_SPEED] || openUp[UP_ENERGY] || openUp[UP_MUFFLING])) {
        sceClibSnprintf(line, sizeof line, "Upgrades: speed %d, energy %d, muffling %d", openUp[UP_SPEED],
                        openUp[UP_ENERGY], openUp[UP_MUFFLING]);
        addHoverLine(vec, line);
    }
    return vec;
}
// The furnace's default overrideTooltips is a no-op. Its caller owns
// the hovered stack. Leave other actions and the tutorial untouched.
static unsigned ifTooltips(void *, int section, const SharedPtr *stack,
                           int carried, int occupied, int, int,
                           int *, int *, int *triangle, int *, int *, int *, int *)
{
    int type = openType;
    if ((section != 4 && section != 5) || carried || !occupied || !stack ||
        !triangle || *triangle < feedback::QUICK || *triangle > feedback::FUEL ||
        (unsigned)type >= NUM_MACHINES) return 0;
    // A native smelting result was already looked up for this very prompt.
    int target = openRecovery ? -1 : menuInputs::destination(type,stackView(*stack),[&]() {
        return *triangle == feedback::INGREDIENT;
    });
    if (target >= 0) target = menuInputs::orFuel(type,target,stackView(*stack),ghosts::inMenu(SLOT_IN));
    *triangle = feedback::moveTip(type,target);
    return 0;
}
static const struct { int slot; const void *fn; } IFACE_OVERRIDES[] = {
    {IF_IS_SLOT_LIST, (const void *)ifIsSlotList}, {IF_CAN_FOCUS, (const void *)ifCanFocus},
    {IF_COLUMNS, (const void *)ifColumns},         {IF_ROWS, (const void *)ifRows},
    {IF_DIRECTION, (const void *)ifDirection},     {IF_POSITION, (const void *)ifPosition},
    {IF_ITEM_DATA, (const void *)ifItemData},      {IF_TREE_FOCUS, (const void *)ifTreeFocus},
    {IF_SET_FOCUS, (const void *)ifSetFocus},      {IF_HOVER_TEXT, (const void *)ifHoverText},
    {IF_GET_SLOT, (const void *)ifGetSlot},        {IF_SLOT_EMPTY, (const void *)ifSlotEmpty},
    {IF_START_OFFSET, (const void *)ifStartOffset}, {IF_SELECT_SLOT, (const void *)ifSelectSlot},
    {IF_TOOLTIPS, (const void *)ifTooltips},
};
// our slot lists in the .fui: UIControl_SlotLists of ours showing menu slots 39.. (drawn by name
// "slot_<index>" like every slot), set up like mapElementsAndNames does; skipped when the menu lacks the slots
static void setupList(void *scene, ExtraList &l)
{
    l.shown = 0;
    const bool farm = openType == M_FARM;
    if (l.first == 0) {
        l.count = upgradeSlotsOf(openType);    // none on a generator
    } else if (l.first == FILTER_FIRST) {
        l.count = farm ? 1 : NUM_FILTERS;      // the farm's Aim slot
        l.cols = farm ? 1 : 4;
    } else if (l.first == LANE_OUT && farm) {
        l.count = l.cols = MAX_LANES;
    } else {                                   // a factory's lanes
        if (!isFactory(openType))
            return;
        l.count = l.cols = lanesOf(openType);
    }
    int n = clientMenuExtra - l.first < l.count ? clientMenuExtra - l.first : l.count;
    if (n <= 0 || !clientMenu || menuSlotCount(clientMenu) < MENU_EXTRA_FIRST + l.first + n)
        return;
    if (!l.ctrl)
        l.ctrl = gameNew(SLOTLIST_SIZE);
    if (!l.ctrl)
        return;
    sceClibMemset(l.ctrl, 0, SLOTLIST_SIZE);
    gameFn<void *(*)(void *)>(FN_SLOTLIST_CTOR)(l.ctrl);
    void *parent = field<void *>(static_cast<char *>(scene) + SCENE_MAIN_PANEL, CTRL_RENDER_NODE);
    alignas(8) unsigned char name[0x20];
    sceClibMemset(name, 0, sizeof name);
    gameFn<void *(*)(void *, const char *)>(FN_STD_STRING_CTOR)(name, l.name);   // < 16 chars: no heap
    field<int>(l.ctrl, 4) = 0x10;   // as the scene sets its slot lists before setupControl
    bool ok = gameFn<bool (*)(void *, void *, void *, void *)>(FN_CONTROL_SETUP)(l.ctrl, scene, parent, name);
    field<int>(l.ctrl, 0x58) = 0;
    if (!ok || !field<void *>(l.ctrl, CTRL_RENDER_NODE)) {
        sceClibPrintf("[MekanismMod] screen: no \"%s\" list\n", l.name);
        return;
    }
    void *ctrl = l.ctrl;
    gameFn<void (*)(void *, void **)>(FN_SCENE_ADD_CONTROL)(static_cast<char *>(scene) + SCENE_CONTROLS, &ctrl);
    gameFn<void (*)(void *, int, int)>(FN_SLOTLIST_ADD)(l.ctrl, MENU_EXTRA_FIRST + l.first, n);
    l.shown = n;
}
static int setupLists(void *scene)   // returns the number of sections (max section + 1)
{
    int last = BAR_SECTION;
    for (int k = 0; k < NUM_LISTS; k++) {
        setupList(scene, extraLists[k]);
        if (extraLists[k].shown)
            last = LIST_SECTION + k;
    }
    return last + 1;
}
// our screen opened: the energy bar becomes section 9 (hover text)
static void extendScene(void *scene)
{
    void *iface = static_cast<char *>(scene) + IFACE_OFFSET;
    void **vt = field<void **>(iface, 0);
    if (reinterpret_cast<intptr_t>(vt[-2]) != -IFACE_OFFSET) {   // offset to top: not the layout we know
        sceClibPrintf("[MekanismMod] screen: interface not at +0x%X (%p): no hover text\n", IFACE_OFFSET, vt[-2]);
        return;
    }
    IfaceCopy *slot = nullptr;
    for (IfaceCopy &c : ifaceCopies) {
        if (c.copy == vt)
            return;   // already ours
        if (c.orig == vt || (!slot && !c.orig))
            slot = &c;
    }
    if (!slot)
        return;
    if (!slot->orig) {
        char *mem = static_cast<char *>(gameNew(IFACE_PREFIX + IFACE_SLOTS * 4));
        if (!mem) return;
        sceClibMemcpy(mem, reinterpret_cast<char *>(vt) - IFACE_PREFIX, IFACE_PREFIX + IFACE_SLOTS * 4);
        slot->orig = vt;
        slot->copy = reinterpret_cast<void **>(mem + IFACE_PREFIX);
    }
    for (const auto &o : IFACE_OVERRIDES)
        slot->copy[o.slot] = const_cast<void *>(o.fn);
    field<void **>(iface, 0) = slot->copy;
    if (openRecovery) {
        for (ExtraList &l : extraLists) l.shown = 0;
        gauges::recoveryCaptions(scene);
        return;
    }
    int sections = gauges::bind(scene, openType, setupLists(scene));
    if (field<int>(iface, IFACE_MAX) == BAR_SECTION)
        field<int>(iface, IFACE_MAX) = sections;
}
static void restoreSceneCopies()   // unload: an open screen keeps working with the game's functions
{
    for (IfaceCopy &c : ifaceCopies)
        if (c.copy)
            for (const auto &o : IFACE_OVERRIDES)
                c.copy[o.slot] = c.orig[o.slot];
}

// the client's copy of the furnace values (0 burn, 1 burn length, 2 cook, 3 cook total) while a machine is open:
// on the furnace screen no flame; on ours the flame is the energy bar: the buffer (machines) or the network's
// energy (generator: bar and arrow swap, the arrow shows the fuel left)
static void setDataHook(void *menu, int id, int value)
{
    int type = openType;
    if (type >= 0 && !ownScreen) {
        if (id == 0)
            value = 0;
    } else if (isGenerator(type)) {
        id ^= 2;
    } else if (type >= 0 && !networkBar(type)) {
        if (id == 1 || (id == 0 && value > openCapacity))
            value = openCapacity;
    }
    ZEROM_NEXT(setDataHook, setDataRef, menu, id, value);
}

// ---- block entities for blocks 281 and 282: the EntityBlock stand-in (see PipezMod's Disk Drive) ----
static void *fakeEntityBlockVt[3][5];   // offset-to-top, typeinfo, dtor, dtor, newBlockEntity
static struct { void **vptr; } fakeEntityBlock[3];
static void fakeDtor(void *) {}
static void machineNewBlockEntity(SharedPtr *out, void *, void *level, int data)
{
    gameFn<void (*)(SharedPtr *, void *, void *, int)>(FN_FURNACE_NEW_BE)(out, nullptr, level, data);
    // Even an immediate save before the first tick must write the empty marker.
    if (out->ptr && persistence::ready && !isClient(level))
        persistence::records->machines.get(out->ptr, true);
}
static void *dynCastHook(const void *ptr, const void *src, const void *dst, int hint)
{
    if (ptr && (ptr == machineBlock || ptr == gasBlock || ptr == workshop) && dst == gameText(TI_ENTITY_BLOCK))
        return &fakeEntityBlock[ptr == workshop ? 2 : ptr == gasBlock];
    return ZEROM_NEXT(dynCastHook, dynCastRef, ptr, src, dst, hint);
}
static void entityInstall()
{
    if (!machineBlock || !machineVtable)
        return;
    // Build the shared extra-slot vtable on the main thread, before save, load
    // and menu callbacks on different threads can all try to initialize it.
    if (!clientExtra)
        clientExtra = newExtra(&clientExtraCtrl);
    if (!clientExtra || !beVtable) {
        LOG("machine containers unavailable");
        return;
    }
    if (!dynCastRef)
        dynCastRef = zm->hookGameFunction(FN_DYNAMIC_CAST, reinterpret_cast<const void *>(dynCastHook));
    if (!beTickRef)
        beTickRef = zm->hookGameFunction(FN_FURNACE_BE_TICK, reinterpret_cast<const void *>(furnaceTickHook));
    if (!mayPlaceRef)
        mayPlaceRef = zm->hookGameFunction(FN_FUEL_SLOT_MAY_PLACE, reinterpret_cast<const void *>(fuelSlotMayPlace));
    if (!autoPlaceRef)
        autoPlaceRef = zm->hookGameFunction(FN_FURNACE_CAN_PLACE, reinterpret_cast<const void *>(machineCanPlace));
    if (!displayNameRef)
        displayNameRef = zm->hookGameFunction(FN_FURNACE_DISPLAY_NAME, reinterpret_cast<const void *>(displayNameHook));
    if (!quickMoveRef)
        quickMoveRef = zm->hookGameFunction(FN_FURNACE_QUICK_MOVE, reinterpret_cast<const void *>(quickMoveHook));
    if (!menuCtorRef)
        menuCtorRef = zm->hookGameFunction(FN_FURNACE_MENU_CTOR, reinterpret_cast<const void *>(menuCtorHook));
    if (!sceneTickRef)
        sceneTickRef = zm->hookGameFunction(FN_FURNACE_SCENE_TICK, reinterpret_cast<const void *>(sceneTickHook));
    if (!setDataRef)
        setDataRef = zm->hookGameFunction(FN_FURNACE_MENU_SET_DATA, reinterpret_cast<const void *>(setDataHook));
    if (!moviePathRef)
        moviePathRef = zm->hookGameFunction(FN_FURNACE_MOVIE_PATH, reinterpret_cast<const void *>(moviePathHook));
    if (!uiLookupRef)
        uiLookupRef = zm->hookGameFunction(FN_UI_FILE_LOOKUP, reinterpret_cast<const void *>(uiLookupHook));
    ghosts::install();
    persistence::ready = dynCastRef && beTickRef && persistence::install();
    if (!persistence::ready) {
        LOG("machine block entities: hooks FAILED");
        return;
    }
    void *families[] = {machineBlock, gasBlock, workshop};
    for (int i = 0; i < 3; ++i) {
        void *block = families[i];
        if (!block)
            continue;
        void **vt = fakeEntityBlockVt[i];
        vt[0] = reinterpret_cast<void *>(static_cast<char *>(block) - reinterpret_cast<char *>(&fakeEntityBlock[i]));
        vt[1] = machineVtable[-1];
        vt[2] = vt[3] = reinterpret_cast<void *>(fakeDtor);
        vt[4] = reinterpret_cast<void *>(machineNewBlockEntity);
        fakeEntityBlock[i].vptr = vt + 2;
        field<uint8_t>(block, BLOCK_IS_ENTITY) = 1;
    }
}
// flag and hook go together (a failed cast in LevelChunk would crash): off before ZeroM releases the hooks
static void entityUninstall(void *)
{
    if (machineBlock)
        field<uint8_t>(machineBlock, BLOCK_IS_ENTITY) = 0;
    if (gasBlock)
        field<uint8_t>(gasBlock, BLOCK_IS_ENTITY) = 0;
    if (workshop) field<uint8_t>(workshop,BLOCK_IS_ENTITY) = 0;
    if (beVtable)   // our machines pause until the mod is back
        beVtable[BE_SLOT_TICK] = gameText(FN_GAME_NOOP + 1);
    restoreSceneCopies();
    if (extraVt)   // containers and slots that stay (open menus, kept records) use the game's functions again
        extraVt[C_SET_CHANGED] = origExtraSetChanged;
    for (auto &table : slotTables)
        if (ExtraSlotMethods *methods = __atomic_load_n(&table, __ATOMIC_ACQUIRE))
            for (int k = SLOT_MAY_PLACE; k <= SLOT_MAX_STACK_ITEM; ++k)
                methods->methods()[k] = methods->original[k];
}

static SharedPtr blockEntityAt(void *level, const BlockPos *pos)
{
    SharedPtr be = {nullptr, nullptr, {0, 0}};
    vslot<void (*)(SharedPtr *, void *, const BlockPos *)>(level, LEVEL_GET_BLOCK_ENTITY)(&be, level, pos);
    return be;
}
// a machine from before the block entities (or whose block entity got lost): place it again
static bool ensureBlockEntity(void *level, const BlockPos *pos, void *state)
{
    SharedPtr be = blockEntityAt(level, pos);
    bool ok = be.ptr != nullptr;
    release(be);
    if (ok || !field<uint8_t>(machineBlock, BLOCK_IS_ENTITY))
        return ok;
    auto set = gameFn<void (*)(void *, const BlockPos *, void *)>(FN_SET_BLOCK_AND_UPDATE);
    set(level, pos, stateById(0, 0));
    set(level, pos, state);
    be = blockEntityAt(level, pos);
    ok = be.ptr != nullptr;
    release(be);
    LOG("machine at %d %d %d: block entity %s", pos->x, pos->y, pos->z, ok ? "added" : "MISSING");
    return ok;
}

namespace grave {
static void use(void *level, const BlockPos *pos, void *player);
static void blast(void *level, const BlockPos *pos);
static bool survives(void *level, const BlockPos *pos, Upgrades *u);
}

// ---- block behaviour (shared vtable for 281 and 282) ----
typedef bool (*UseFn)(void *, void *, const BlockPos *, void *, void **, int, void *, float, float, float, bool);
// Using a machine opens its screen via FurnaceBlock::use.
// using an upgrade on a machine installs it (one per use)
static const int PLAYER_GET_ITEM_IN_HAND = 0x524 / 4;   // LivingEntity::getItemInHand(out, player, hand)
static void checkWorkshop(void *level, int machine);
static const char *workshopTip(int type)
{
    if (isFactory(type))
        return "Connect RF or Universal Pipes to a powered controller. Load the top row. Use a filter for automatic input.";
    if (type == M_ULT_CUBE) return "Use a flight unit on top to toggle wireless suit charging in every dimension. Use a side to charge once.";
    if (isCube(type)) return "Use a flight unit on a charged cube to fill it. Ultimate Cubes also support wireless charging.";
    switch (baseOf(type)) {
    case M_OVEN: return "Heat coal, then put coke left and iron in centre. Make 3 steel for power and infusion.";
    case M_FARM: return "Put a Mob Card in the centre and fuel on the left. A drop in the Aim slot picks what you get.";
    case M_CLOCHE: return "Plant a seed or crop once. Supply water and RF. Send the harvest to a filtered Crusher for Bio Fuel.";
    case M_GENERATOR: return "Connect a Storage Controller and Infuser. Heat with lava or fuel.";
    case M_INFUSE: return "Infuse iron twice with carbon, then smelt. Left slot selects the material. Spare infusions stay stored.";
    case M_ENRICH: return "Double ore into dust. Enrich coal to stretch your carbon supply.";
    case M_CRUSH: return "Crush crops into Bio Fuel for power, or clumps into dirty dust for enrichment.";
    case M_SMELT: return "Smelt enriched dust. Upgrade to a factory when ore backs up.";
    case M_BIO: return "Save some Bio Fuel for a Reaction Chamber. It turns crops into gas and Substrate.";
    case M_SEPARATOR: return "Run RF and gas to one controller or use Universal Pipe. Add water. A connected burner makes it wait for a gas job.";
    case M_GAS: return "Feed ethylene from a Reaction Chamber for more power than hydrogen.";
    case M_PRC: return "Put two Bio Fuel in the centre. Supply water and hydrogen. Use Substrate for a Builder or 4x processing.";
    case M_FLUID_TANK: return "Place beside water or fill with buckets. Connect a fluid pipe to share water.";
    case M_CHEM_TANK: return "Connect a gas pipe to buffer excess hydrogen, oxygen and ethylene.";
    case M_PURIFY: return "3x ore with oxygen. Save two osmium clumps for Chemical Injection.";
    case M_INJECT: return "4x ore. Save two osmium shards for Dissolution.";
    case M_DISSOLVE: return "5x ore. Wash the slurry, crystallize it, then inject the crystals.";
    case M_WASH: return "Wash slurry with water. Feed clean slurry to the Crystallizer.";
    case M_CRYSTAL: return "Save two osmium crystals each for fission, the MekaSuit Helmet and a Space Drill. Inject the rest.";
    case M_BUILDER: return "Check below before fitting the Quarry Card. Leave storage space for drops.";
    case M_BARREL: return "Each waste makes a Decay Core in 60s. Save six cores for Meka gear and two more for flight.";
    case M_REACTOR: return "Check cooling and waste storage before adding Fissile Fuel.";
    default: return "Connect machines to a Storage Controller. Use a Configurator to set faces.";
    }
}

// The top of an Ultimate Cube is the wireless switch. Its sides retain
// normal instant charging, including when wireless mode is enabled.
static void toggleWireless(void *level, void *be, Upgrades &cube, void *player)
{
    auto *w = persistence::active;
    if (!w) {
        tell(player,"Wireless charging unavailable until the world loads.");
        return;
    }
    auto &link = w->wireless;
    int dim = dimOf(level);
    BlockPos pos = field<BlockPos>(be,BE_POS);
    if (link.unpair(dim,pos,cube.work)) {
        tell(player,"Wireless charging off. Remaining power returned to this cube.");
    } else if (link.paired) {
        char line[132];
        const char *name = link.dim == -1 ? "Nether" : link.dim == 1 ? "End" : "Overworld";
        sceClibSnprintf(line,sizeof line,"Unlink your %s cube at %d, %d, %d first. Use the flight unit on top.",
                        name,link.pos.x,link.pos.y,link.pos.z);
        tell(player,line);
        return;
    } else if (link.pair(dim,pos,cube.work)) {
        tell(player,"Wireless charging on in all dimensions. Wear the full suit and carry the unit.");
    } else {
        tell(player,"Cannot link this cube. Check the stored power.");
        return;
    }
    void *container = containerOf(be);
    vslot<void (*)(void *)>(container,C_SET_CHANGED)(container);
}

static bool installUpgrade(Upgrades *u, int type, void *pl, int hand, void *dir, void *be)
{
    SharedPtr held = {nullptr, nullptr, {0, 0}};
    vslot<void (*)(SharedPtr *, void *, int)>(pl, PLAYER_GET_ITEM_IN_HAND)(&held, pl, hand);
    int which = -1;
    if (!isEmptyStack(held)) {
        int id = itemIdOf(field<void *>(held.ptr, II_ITEM));
        if (id == GRAVITY_UNIT) {
            char line[124];
            int &charge = field<int>(held.ptr,II_AUX);
            if (field<int>(held.ptr,II_COUNT) != 1 || !flight::valid(charge)) {
                tell(pl,"Use a single flight unit with a valid charge.");
            } else if (!isCube(type)) {
                tell(pl,"Charge the flight unit on an Energy Cube.");
            } else if (type == M_ULT_CUBE && dir && dir == static_cast<void **>(gameData(0x81DBDDC8))[1]) {
                toggleWireless(field<void *>(be,BE_LEVEL),be,*u,pl);
            } else {
                int *linked = type == M_ULT_CUBE ? wirelessBalance(field<void *>(be,BE_LEVEL),be) : nullptr;
                int moved = flight::transfer(linked ? *linked : u->work,cubeCapacity(type),charge,field<int>(held.ptr,II_COUNT));
                if (moved) {
                    void *c = containerOf(be);
                    vslot<void (*)(void *)>(c,C_SET_CHANGED)(c);
                    if (void *inv = field<void *>(pl,0x60C))
                        vslot<void (*)(void *)>(inv,C_SET_CHANGED)(inv);
                }
                sceClibSnprintf(line,sizeof line,"Flight unit %d / %d kFE. %s",charge,flight::CAPACITY,
                    charge == flight::CAPACITY ? "Full charge. Double-tap Jump in a full MekaSuit." :
                    moved ? "Use again when the cube recharges." : "Supply the cube with RF first.");
                tell(pl,line);
                LOG("flight unit +%d kFE, now %d, cube %d",moved,charge,linked ? *linked : u->work);
            }
            release(held);
            return true;
        }
        if (id == 340) { // A vanilla book doubles as the field guide.
            release(held);
            tell(pl,workshopTip(type));
            return true;
        }
        if (id == CONFIGURATOR) {
            release(held);
            const PipezStorageApi *api = storage();
            if (!api || api->version < 4) {
                tell(pl,"Face settings require Pipez v4.");
                return true;
            }
            static const char *const faces[] = {"Bottom","Top","North","South","West","East"};
            static const char *const modes[] = {"Auto","Item input","Item output","RF only","Fluid only","Gas only","Disabled"};
            void **directions = static_cast<void **>(gameData(0x81DBDDC8));
            for (int k = 0; k < SIDES; ++k) {
                if (directions[k] != dir) continue;
                int old = u->sides[k];
                int next = old >= 0 && old < FACE_COUNT-1 ? old+1 : FACE_AUTO;
                u->sides[k] = (int8_t)next;
                void *c = containerOf(be);
                vslot<void (*)(void *)>(c,C_SET_CHANGED)(c);
                char msg[96];
                sceClibSnprintf(msg,sizeof msg,"%s face - %s",faces[k],modes[next]);
                tell(pl,msg);
                LOG("config %s",msg);
                return true;
            }
            tell(pl,"Select a machine face.");
            return true;
        }
        for (int k = 0; k < NUM_UP; k++)
            if (id == UP_ITEM[k])
                which = k;
    }
    if (which < 0) {
        release(held);
        return false;
    }
    char line[160];
    if (which >= upgradeSlotsOf(type)) {
        tell(pl, type == M_FARM ? "The Mob Farm takes Speed and Energy Upgrades." : "This machine takes no upgrades.");
    } else if (u) {
        void *c = extrasOf(u);
        syncUpgrades(u);
        if (!c) {
            sceClibSnprintf(line, sizeof line, "%s: no room for upgrades.", MACHINE_NAMES[type]);
        } else if (field<void *>(held.ptr, II_TAG) || readSlot(c, which).tagged) {
            sceClibSnprintf(line, sizeof line, "Use a plain upgrade. Remove any named upgrade from its slot first.");
        } else if (u->n[which] >= UP_MAX[which]) {
            sceClibSnprintf(line, sizeof line, "%s: already %d %s upgrades (the most).", MACHINE_NAMES[type],
                            u->n[which], UP_NAMES[which]);
        } else {
            addToSlot(c, which, ourItem(UP_ITEM[which]), 0, 1);   // the upgrade slot (shown on the screen)
            syncUpgrades(u);
            field<int>(held.ptr, II_COUNT) -= 1;
            sceClibSnprintf(line, sizeof line, "%s: %s upgrade installed (speed %d, energy %d, muffling %d).",
                            MACHINE_NAMES[type], UP_NAMES[which], u->n[UP_SPEED], u->n[UP_ENERGY], u->n[UP_MUFFLING]);
        }
        tell(pl, line);
    } else {
        tell(pl, "Could not allocate machine storage.");
    }
    release(held);
    return true;
}
static bool machineUse(void *self, void *level, const BlockPos *pos, void *state, void **player, int hand, void *dir,
                       float hx, float hy, float hz, bool soundOnly)
{
    int type = typeOfState(state);
    if (soundOnly || type == M_SOLAR || type == M_STAR)      // a panel has no screen: the hand may build against it
        return false;
    if (isClient(level))
        return true;
    void *pl = player ? *player : nullptr;
    if (type == M_GRAVE) {
        if (pl && persistence::ready) grave::use(level,pos,pl);
        return true;
    }
    if (type == M_DRILL) {
        if (pl && persistence::ready) drill::use(level,pos,pl);
        return true;
    }
    if (type == M_FOUNDRY) {
        if (pl && persistence::ready && !hand) foundryBlock::use(level,pos,state,pl);
        return true;
    }
    if (!pl || !persistence::ready || type < 0 || type >= NUM_MACHINES)
        return true;
    if (!ensureBlockEntity(level, pos, state)) {
        tell(pl, "This machine has no block entity (MekanismMod needs ZeroM v30).");
        return true;
    }
    useWorld(level);
    checkWorkshop(level,type);
    SharedPtr be = blockEntityAt(level, pos);
    Upgrades *u = be.ptr ? bindMachine(be.ptr, level, type) : nullptr;
    if (!u || (extraSlotsOf(type) && !extrasOf(u))) {
        release(be);
        tell(pl, "Machine storage unavailable.");
        return true;
    }
    if (u->extra)
        field<void *>(u->extra, SIMPLECONTAINER_SIZE) = be.ptr;
    if (beVtable)
        field<void **>(be.ptr, 0) = beVtable;
    bool installed = installUpgrade(u, type, pl, hand, dir, be.ptr);
    release(be);
    if (installed)
        return true;
    // The live screen reports power, materials and routing. Keep chat clear
    // when checking several machines. A book still requests an explicit tip.
    return gameFn<UseFn>(FN_FURNACE_USE)(self, level, pos, state, player, hand, dir, hx, hy, hz, soundOnly);
}
static const uint32_t FN_DROP_CONTENTS = 0x8112AAB4;   // Containers::dropContents(level, shared_ptr<Container>*, x, y, z)
static void machineOnRemove(void *self, void *level, const BlockPos *pos, void *state)
{
    SharedPtr be = {};
    if (!isClient(level) && field<uint8_t>(self, BLOCK_IS_ENTITY))
        be = blockEntityAt(level, pos);
    int removedType = typeOfState(state);
    if (removedType == M_ULT_CUBE && !isClient(level) && persistence::ready) {
        useWorld(level);
        auto *world = persistence::active;
        if (world && world->wireless.at(dimOf(level), *pos)) world->wireless = {};
    }
    Upgrades *up = be.ptr ? bindMachine(be.ptr, level, removedType) : nullptr;
    if (up && removedType == M_GRAVE) grave::survives(level,pos,up);
    if (up && removedType == M_FOUNDRY) foundryBlock::pourOut(*up);
    if (field<uint8_t>(self, BLOCK_IS_ENTITY))   // drops the slots' items, removes the block entity
        gameFn<void (*)(void *, void *, const BlockPos *, void *)>(FN_FURNACE_ON_REMOVE)(self, level, pos, state);
    else
        reinterpret_cast<void (*)(void *, void *, const BlockPos *, void *)>(origSlots[1])(self, level, pos, state);
    if (up) {   // Drop once. The native removal may have detached this BE from its level.
        if (up->extra) {
            field<void *>(up->extra, SIMPLECONTAINER_SIZE) = nullptr;
            SharedPtr cp = {up->extra, up->extraCtrl, {0, 0}};
            gameFn<void (*)(void *, SharedPtr *, double, double, double)>(FN_DROP_CONTENTS)(level, &cp, pos->x, pos->y,
                                                                                          pos->z);
            for (int i = 0; i < EXTRA_ROOM; i++)
                if (readSlot(up->extra, i).item)
                    takeFromSlot(up->extra, i, 64);
        }
        persistence::forget(be.ptr);
    }
    release(be);
    if (state && !isClient(level)) cokeOven::removed(level,pos,wsids::localState(field<int>(state,8)));
    if (state && !isClient(level) && wsids::localState(field<int>(state,8)) == fission::CORE && blockCode(level,pos->x,pos->y,pos->z) != fission::CORE && reactorShell::loaded(level,pos->x,pos->z))
        reactorShell::loosen(level,pos->x,pos->y,pos->z);
    if (removedType == M_FOUNDRY && !isClient(level) && blockCode(level,pos->x,pos->y,pos->z) != foundry::HEART && reactorShell::loaded(level,pos->x,pos->z))
        foundryBlock::loosen(level,pos->x,pos->y,pos->z);
}
// random ticks (Block +0x49): give machines from before the block entities one
static void machineRandomTick(void *self, void *level, const BlockPos *pos, void *state, void *random)
{
    if (!isClient(level))
        ensureBlockEntity(level, pos, state);
}

// EU 1.84. A colored block consumes all four metadata bits for its type.
// Store orientation on its block entity. World meshes receive the block
// position in slot 133, while inventory and hand previews use slot 134.
static const int SLOT_PLACED_BY = 106, SLOT_WORLD_TEXTURE = 133, SLOT_FACE_TEXTURE = 134;
static void *originalPlacedBy, *originalWorldTexture, *originalTexture;
static const int SLOT_SPAWN_RESOURCES = 72, SLOT_PLAYER_DESTROY = 101;
static void *originalSpawn, *originalDestroy;
// A gravestone gives back what is in it (machineOnRemove), never itself.
static void machineSpawn(void *self, void *level, const BlockPos *pos, void *state, float chance, int bonus)
{
    if (state && coke::facing(wsids::localState(field<int>(state,8)))) self = oreBlock, state = cokeOven::asBrick(state);
    if (typeOfState(state) != M_GRAVE)
        reinterpret_cast<void (*)(void *, void *, const BlockPos *, void *, float, int)>(originalSpawn)(self,level,pos,state,chance,bonus);
    else if (chance < 1.0f && !isClient(level))
        grave::blast(level,pos);      // an explosion asks for drops right before it removes the block
}
static void machineDestroyed(void *self, void *level, void *player, const BlockPos *pos, void *state, void *be, void *tool)
{
    if (state && coke::facing(wsids::localState(field<int>(state,8)))) self = oreBlock, state = cokeOven::asBrick(state);
    if (typeOfState(state) != M_GRAVE)
        reinterpret_cast<void (*)(void *, void *, void *, const BlockPos *, void *, void *, void *)>(originalDestroy)(self,level,player,pos,state,be,tool);
}

static void machinePlacedBy(void *self, void *level, const BlockPos *pos, void *state,
                            void *const *placer, void *item)
{
    using Placed = void (*)(void *, void *, const BlockPos *, void *, void *const *, void *);
    reinterpret_cast<Placed>(originalPlacedBy)(self, level, pos, state, placer, item);
    if (!level || !pos || !placer || !*placer || !persistence::ready) return;
    int type = typeOfState(state);
    if (type < 0 || type >= NUM_MACHINES || coke::facing(wsids::localState(field<int>(state,8)))) return;

    // Use exactly the horizontal direction the furnace uses, including at
    // diagonal boundaries. Direction+8 is the index of the opposite side.
    void *actor = *placer;
    void *direction = vslot<void *(*)(void *)>(actor, 196)(actor);
    int face = direction ? field<int>(direction, 8) : 2;
    int dim = field<int>(actor, 0x248);
    if (face < 2 || face > 5 || dim < -1 || dim > 1) return;

    SharedPtr be = blockEntityAt(level, pos);
    bool client = isClient(level);
    if (be.ptr) {
        // Predicted client placement and the server both precede remeshing.
        // Only the authoritative object ever writes the saved orientation.
        Upgrades *u = client ? persistence::records->machines.get(be.ptr, true)
                             : bindMachine(be.ptr, level, type);
        if (u) {
            if (client) u->legacy = true;
            int code = ((dim + 1) << 3) | face;
            persistence::records->fronts.publish(u->front, code, pos->x, pos->y, pos->z);
        }
    }
    if (!be.ptr && !client) LOG("Missing machine at placement %d %d %d", pos->x, pos->y, pos->z);
    release(be);
}

static int renderDimension(void *source)
{
    // Chunk::rebuild constructs a Region. Other callers can supply a
    // different LevelSource, so never assume it has a Level at +0x10.
    if (!source || field<void *>(source, 0) != gameText(0x81D4A538)) return 0;
    void *level = field<void *>(source, 0x10);
    void *dim = level ? field<void *>(level, 0x130) : nullptr;
    if (!dim) return 0;
    void *vt = field<void *>(dim, 0);
    if (vt == gameText(0x81D37A08)) return -1;
    if (vt == gameText(0x81D60824)) return 1;
    return 0;
}

static void *faceTexture(void *self, void *face, void *state, int front)
{
    void **directions = static_cast<void **>(gameData(0x81DBDDC8));
    if (self == workshop && state && face && solar::shaped(wsids::localState(field<int>(state,8)))) {   // cells on top, steel all around. The drill the other way round
        void *steel = (face == directions[1]) != (wsids::localState(field<int>(state,8)) == drill::CODE) ? nullptr : field<void *>(workshop,0x90);
        if (steel) return steel;
    } else if (self == workshop && state && face && (field<int>(state,8) & 15) == V_GRAVE &&
        (face == directions[0] || face == directions[1])) {     // the engraving is on the four sides
        void *stone = stateById(1,0), *block = blockOfState(stone);
        if (block) return vslot<void *(*)(void *,void *,void *)>(block,SLOT_FACE_TEXTURE)(block,face,stone);
    } else if (workshop && face && face != directions[front] && (self != workshop || !state || (field<int>(state,8) & 15) != V_GRAVE)) {
        // Resolve the sprite again after texture pack changes.
        int shell = self == workshop && state && (field<int>(state,8) & 15) == V_OVEN ? 2 : 1;
        if (self == gasBlock && state) {
            int type = M_GAS + (field<int>(state,8) & 15);
            if (type == M_REACTOR) shell = 3;
            if (type == M_BUILDER) shell = 4;
        }
        if (void *icon = field<void *>(workshop,0x8C+4*shell)) return icon;
    }
    // The original world method delegates to slot 134. Go straight to the
    // original ColoredBlock method so a south front stays a front.
    return reinterpret_cast<void *(*)(void *,void *,void *)>(originalTexture)(self,face,state);
}

static void *machineTexture(void *self, void *face, void *state)
{
    if (void *own = self == workshop && state ? cokeOven::picture(nullptr,nullptr,face,wsids::localState(field<int>(state,8))) : nullptr) return own;
    if (void *own = self == workshop && state ? foundryBlock::picture(nullptr,nullptr,cokeOven::faceIndex(face),wsids::localState(field<int>(state,8))) : nullptr) return own;
    return faceTexture(self, face, state, 2);
}
static void *worldMachineTexture(void *self, void *source, const BlockPos *pos, void *face, void *state)
{
    int front = 2;
    if (void *own = self == workshop && state ? cokeOven::picture(source,pos,face,wsids::localState(field<int>(state,8))) : nullptr) return own;
    if (void *own = self == workshop && state ? foundryBlock::picture(source,pos,cokeOven::faceIndex(face),wsids::localState(field<int>(state,8))) : nullptr) return own;
    if (void *own = self == gasBlock && state ? reactorShell::picture(source,pos,cokeOven::faceIndex(face),wsids::localState(field<int>(state,8))) : nullptr) return own;
    void **directions = static_cast<void **>(gameData(0x81DBDDC8));
    if (pos && face && face != directions[0] && face != directions[1] && persistence::ready)
        front = persistence::records->fronts.face(renderDimension(source), pos->x, pos->y, pos->z);
    return faceTexture(self, face, state, front);
}

#include "coke_oven.inc"

static void installSlots()
{
    if (!machineVtable)
        return;
    machineVtable[SLOT_PLACED_BY] = reinterpret_cast<void *>(machinePlacedBy);
    machineVtable[SLOT_SPAWN_RESOURCES] = reinterpret_cast<void *>(machineSpawn);
    machineVtable[SLOT_PLAYER_DESTROY] = reinterpret_cast<void *>(machineDestroyed);
    machineVtable[SLOT_WORLD_TEXTURE] = reinterpret_cast<void *>(worldMachineTexture);
    machineVtable[SLOT_FACE_TEXTURE] = reinterpret_cast<void *>(machineTexture);
    machineVtable[SLOT_USE] = reinterpret_cast<void *>(machineUse);
    machineVtable[SLOT_ON_REMOVE] = reinterpret_cast<void *>(machineOnRemove);
    machineVtable[SLOT_RANDOM_TICK] = reinterpret_cast<void *>(machineRandomTick);
}
static void restoreSlots()
{
    if (!machineVtable)
        return;
    machineVtable[SLOT_PLACED_BY] = originalPlacedBy;
    machineVtable[SLOT_SPAWN_RESOURCES] = originalSpawn;
    machineVtable[SLOT_PLAYER_DESTROY] = originalDestroy;
    machineVtable[SLOT_WORLD_TEXTURE] = originalWorldTexture;
    machineVtable[SLOT_FACE_TEXTURE] = originalTexture;
    machineVtable[SLOT_USE] = origSlots[0];
    machineVtable[SLOT_ON_REMOVE] = origSlots[1];
    machineVtable[SLOT_RANDOM_TICK] = origSlots[2];
    cokeOven::restore();
    solar::restore();
}

// item names per aux value (MultiBlockItem calls these with a not_null_ptr<ItemInstance>*)
static int auxOf(void **sp) { return (sp && *sp) ? field<int>(*sp, II_AUX) : 0; }
static uint32_t oreName(void **sp)
{
    static const uint32_t names[] = {STR_ORE, STR_OSMIUM_BLOCK, STR_CASING, STR_URANIUM, STR_STEEL_BLOCK, STR_TITANIUM_BLOCK, STR_OVEN_BRICK, STR_OVEN_BRICK, STR_OVEN_BRICK, STR_CASING, STR_CASING, STR_MELT_BRICK, STR_MELT_BRICK, STR_MELT_BRICK, STR_MELT_BRICK};
    unsigned i = auxOf(sp);
    return i < sizeof names / sizeof *names ? names[i] : names[0];
}
static uint32_t oreDesc(void **sp) { return oreName(sp) + 1; }
static uint32_t workshopName(void **sp) { int a = auxOf(sp); return a == V_CLOCHE ? STR_CLOCHE : a == V_FARM ? STR_FARM : a == V_GRAVE ? STR_GRAVE : a == V_SOLAR ? STR_SOLAR : a == V_STAR ? STR_STAR : a == V_DRILL ? STR_DRILL : a == V_FOUNDRY ? STR_FOUNDRY : a >= V_SOLAR2 && a <= V_SOLAR4 ? STR_SOLAR2 + 2 * (a - V_SOLAR2) : STR_OVEN; }
static uint32_t workshopDesc(void **sp) { return workshopName(sp) + 1; }
static uint32_t gasName(void **sp)
{
    static const uint32_t names[] = {STR_GAS, STR_REACTOR, STR_BUILDER, STR_BARREL,
        STR_CUBE, STR_ADV_CUBE, STR_ELITE_CUBE, STR_ULT_CUBE, STR_PURIFY, STR_INJECT, STR_DISSOLVE, STR_WASH, STR_CRYSTAL,
        STR_PRC, STR_FLUID_TANK, STR_CHEM_TANK};
    unsigned i = auxOf(sp);
    return i < sizeof names / sizeof *names ? names[i] : names[0];
}
static uint32_t gasDesc(void **sp) { return gasName(sp) + 1; }
static uint32_t machineName(void **sp)
{
    static const uint32_t names[5] = {STR_ENRICH, STR_CRUSH, STR_SMELT, STR_GENERATOR, STR_INFUSE};
    int a = auxOf(sp);
    if (isFactory(a))
        return STR_FACTORY + 2 * (a - M_FACTORY);
    if (a == M_SEPARATOR)
        return STR_SEPARATOR;
    if (a == M_BIO)
        return STR_BIO;
    return a >= 0 && a < 5 ? names[a] : STR_MACHINE;
}
static uint32_t machineDesc(void **sp)
{
    static const uint32_t descs[5] = {STR_ENRICH_DESC, STR_CRUSH_DESC, STR_SMELT_DESC, STR_GENERATOR_DESC, STR_INFUSE_DESC};
    if (isFactory(auxOf(sp)))
        return STR_FACTORY + 2 * (auxOf(sp) - M_FACTORY) + 1;
    if (auxOf(sp) == M_SEPARATOR)
        return STR_SEPARATOR_DESC;
    if (auxOf(sp) == M_BIO)
        return STR_BIO_DESC;
    int a = auxOf(sp);
    return a >= 0 && a < 5 ? descs[a] : STR_MACHINE_DESC;
}

// ---- creation ----
static void registerStates(void *block)
{
    void *registry = *static_cast<void **>(gameData(BLOCK_REGISTRY));
    void **table = *static_cast<void ***>(gameData(STATE_TABLE));
    int id = vslot<int (*)(void *, void *)>(registry, 0x1C / 4)(registry, block);
    void *def = vslot<void *(*)(void *)>(block, SLOT_GET_STATE_DEFINITION)(block);
    void **states = field<void **>(def, 0x14);
    int count = field<int>(def, 0x18);
    for (int i = 0; i < count; i++) {
        if (!states[i])
            continue;
        int key = dataOfState(block, states[i]) | id << 4;
        field<int>(states[i], 8) = key;
        table[key + 1] = states[i];
    }
    LOG("block id %d, %d states", id, count);
}

// a 16-variant terracotta block (icons <iconName>_<colour> per data value) + its MultiBlockItem
static void *makeBlock(int id, const char16_t *name, const char16_t *iconName, float hardness, uint32_t nameId,
                       uint32_t descId, void **vtable, void *nameFn, void *descFn, void **itemOut, uint32_t extra = 0)
{
    void *b = gameNew(CLAY_SIZE + extra);
    if (!b)
        return nullptr;
    sceClibMemset(b, 0, CLAY_SIZE + extra);
    gameFn<void *(*)(void *)>(FN_CLAY_CTOR)(b);
    if (vtable)
        field<void **>(b, 0) = vtable;
    {
        GameString icon(iconName);
        gameFn<void *(*)(void *, GameWString *)>(FN_BLOCK_SET_ICON_NAME)(b, &icon.s);
    }
    gameFn<void *(*)(void *, float)>(FN_BLOCK_SET_DESTROY_TIME)(b, hardness);
    gameFn<void *(*)(void *, float)>(FN_BLOCK_SET_EXPLODEABLE)(b, 6.0f);
    vslot<void *(*)(void *, uint32_t, uint32_t)>(b, SLOT_SET_DESCRIPTION_ID)(b, nameId, descId);
    {
        GameString n(name);
        gameFn<void (*)(int, GameWString *, void *)>(FN_REGISTER_BLOCK)(wsids::gameBlock(id), &n.s, b);
    }
    registerStates(b);
    void *item = gameNew(MULTIBLOCKITEM_SIZE);
    if (!item)
        return b;
    gameFn<void *(*)(void *, void *, void *, void *, void *)>(FN_MULTIBLOCKITEM_CTOR)(
        item, b, b, gameText(FN_VANILLA_NAME_MAPPER + 1), gameText(FN_VANILLA_DESC_MAPPER + 1));
    field<void *>(item, MBI_NAME_FN) = nameFn;
    field<void *>(item, MBI_DESC_FN) = descFn;
    gameFn<void (*)(void *, void *)>(FN_REGISTER_BLOCK_ITEM)(b, item);
    *itemOut = itemById(id >= 256 ? id + 0x300 : id);
    LOG("block %d -> item %d (%s)", id, id >= 256 ? id + 0x300 : id, *itemOut == item ? "ok" : "MISMATCH");
    return b;
}

static void *blockOf(int id) { return blockOfState(stateById(id, 0)); }

// Native equipment classes handle armour slots, damage, enchantments and mining.
// The material, tier and protection array must outlive plugin reloads.
static void *makeEquipment(int id)
{
    static void *material, *tier;
    static const uint32_t slots[] = {0x81DA58A4,0x81DA58A0,0x81DA589C,0x81DA5898};
    if (id <= MEKA_BOOTS) {
        if (!material) {
            material = gameNew(0x30);
            if (!material) return nullptr;
            GameString name(u"zerom_suit");
            void *sound = *static_cast<void **>(gameData(0x81DA6628));
            gameFn<void *(*)(void *,GameWString *,int,const int *,int,void *,float)>(0x810108F0)(
                material,&name.s,80,static_cast<const int *>(gameText(0x81C8BF30)),20,sound,4.0f);
        }
        void *item = gameNew(0x8C);
        if (!item) return nullptr;
        void *slot = *static_cast<void **>(gameData(slots[id-MEKA_HELM]));
        gameFn<void *(*)(void *,void *,int,void *)>(0x81010826)(item,material,3,slot);
        return item;
    }
    if (!tier) tier = newTier(4,6144,14.0f,7.0f,20,3);
    if (!tier) return nullptr;
    bool pick = id == MEKA_PICK;
    void *item = gameNew(pick ? 0x88 : 0x78);
    if (item) gameFn<void *(*)(void *,void *)>(pick ? 0x81360096 : 0x8144BD08)(item,tier);
    return item;
}

static void *makeItem(int index)
{
    const ItemDef &d = ITEMS[index];
    if (void *existing = itemById(d.id))   // still there from before a PluginReload
        return existing;
    const bool gear = d.id >= MEKA_HELM && d.id <= MEKA_BLADE;
    void *iron = itemById(IRON_INGOT), *item = gear ? makeEquipment(d.id) : newItem();
    if (!item || !iron)
        return nullptr;
    setIconName(item, d.reg);
    if (d.id == GRAVITY_UNIT || d.id == MOB_CARD) {
        field<int>(item, ITEM_MAX_STACK) = 1;
    } else if (gear) {
        int base = d.id <= MEKA_BOOTS ? 310+d.id-MEKA_HELM : d.id == MEKA_PICK ? 278 : 276;
        void *model = itemById(base);
        if (!model) return nullptr;
        field<int>(item,ITEM_BASE_TYPE) = field<int>(model,ITEM_BASE_TYPE);
        field<int>(item,ITEM_MATERIAL) = field<int>(model,ITEM_MATERIAL);
    } else if (d.ingot) {   // base type "ingot": joins the ingots' crafting menu slot instead of taking a new one
        field<int>(item, ITEM_BASE_TYPE) = field<int>(iron, ITEM_BASE_TYPE);
        field<int>(item, ITEM_MATERIAL) = field<int>(iron, ITEM_MATERIAL);
    }
    field<uint32_t>(item, ITEM_DESC_ID) = STR_ITEMS + 2 * index;
    field<uint32_t>(item, ITEM_USE_DESC_ID) = STR_ITEMS + 2 * index + 1;
    if (!registerItem(d.id, d.reg, item)) {
        LOG("registering item %d failed", d.id);
        return nullptr;
    }
    createdThisLoad = true;
    return item;
}

static void addSmelting(int inId, int inAux, int outId, float xp)
{
    void *furnace = *static_cast<void **>(gameData(FURNACE_RECIPES));
    void *in = anyItem(inId), *out = anyItem(outId);
    if (furnace && in && out)
        gameFn<void (*)(void *, void *, void *, float)>(FN_ADD_SMELTING)(furnace, newStack(in, 1, inAux), newStack(out, 1, 0), xp);
}

#include "crafting.inc"

// The Vita has no spare Structures columns. The crafting table, furnace and
// brewing stand already share a scrollable column with room for our recipes.
static void groupMachineRecipes()
{
    // Furnace states are directional, so metadata zero is absent from the state table.
    void *furnace = blockOfState(stateById(FURNACE, 3));
    if (!furnace) {
        LOG("crafting: missing furnace state");
        return;
    }
    int type = field<int>(furnace, BLOCK_CRAFT_TYPE);
    int material = field<int>(furnace, BLOCK_CRAFT_MATERIAL);
    void *blocks[] = {machineBlock, gasBlock, workshop};
    for (void *block : blocks) {
        if (block) {
            field<int>(block, BLOCK_CRAFT_TYPE) = type;
            field<int>(block, BLOCK_CRAFT_MATERIAL) = material;
        }
    }
    LOG("crafting: furnace group %d, material %d", type, material);
}

static void onItemsReady(void *)
{
    for (int i = 0; i < NUM_ITEMS; i++)
        items[i] = makeItem(i);
    mobCards::onItems();
    for (int id = MEKA_HELM; id <= MEKA_BOOTS; ++id)
        if (ourItem(id)) zm->registerArmorModel(ourItem(id),(const uint16_t *)u"zerom_suit");
    void **claySlots = reinterpret_cast<void **>(gameText(CLAY_VTABLE_START)) + 2;
    originalPlacedBy = claySlots[SLOT_PLACED_BY];
    originalSpawn = claySlots[SLOT_SPAWN_RESOURCES];
    originalDestroy = claySlots[SLOT_PLAYER_DESTROY];
    originalWorldTexture = claySlots[SLOT_WORLD_TEXTURE];
    originalTexture = claySlots[SLOT_FACE_TEXTURE];
    origSlots[0] = claySlots[SLOT_USE];
    origSlots[1] = claySlots[SLOT_ON_REMOVE];
    origSlots[2] = claySlots[SLOT_RANDOM_TICK];
    if ((oreItem = itemById(ORE_ITEM_ID)) != nullptr && (machineItem = itemById(MACHINE_ITEM_ID)) != nullptr) {
        // from before a PluginReload: find our blocks again, put our slots and mappers back
        oreBlock = blockOf(ORE_BLOCK_ID);
        machineBlock = blockOf(MACHINE_BLOCK_ID);
        if (!machineBlock || field<uint32_t>(machineBlock, MACHINE_EXTRA) != VT_MAGIC) {
            LOG("machine layout changed: save and restart the game");
            return;
        }
        if ((gasItem = itemById(GAS_ITEM_ID)) && blockOf(GAS_BLOCK_ID) &&
            *static_cast<void ***>(blockOf(GAS_BLOCK_ID)) == *static_cast<void ***>(machineBlock)) {
            gasBlock = blockOf(GAS_BLOCK_ID);
            field<void *>(gasItem, MBI_NAME_FN) = reinterpret_cast<void *>(gasName);
            field<void *>(gasItem, MBI_DESC_FN) = reinterpret_cast<void *>(gasDesc);
        } else {
            gasItem = nullptr;
        }
        if (blockOf(ZM_BLOCK_WORKSHOP) && itemById(WORKSHOP_ITEM_ID) &&
            *static_cast<void ***>(blockOf(ZM_BLOCK_WORKSHOP)) == *static_cast<void ***>(machineBlock)) {
            workshop = blockOf(ZM_BLOCK_WORKSHOP);
            workshopItem = itemById(WORKSHOP_ITEM_ID);
            field<void *>(workshopItem,MBI_NAME_FN) = reinterpret_cast<void *>(workshopName);
            field<void *>(workshopItem,MBI_DESC_FN) = reinterpret_cast<void *>(workshopDesc);
        }
        machineVtable = machineBlock ? *static_cast<void ***>(machineBlock) : nullptr;
        field<void *>(oreItem, MBI_NAME_FN) = reinterpret_cast<void *>(oreName);
        field<void *>(oreItem, MBI_DESC_FN) = reinterpret_cast<void *>(oreDesc);
        field<void *>(machineItem, MBI_NAME_FN) = reinterpret_cast<void *>(machineName);
        field<void *>(machineItem, MBI_DESC_FN) = reinterpret_cast<void *>(machineDesc);
        LOG("already in the game: ore block %08X, machine block %08X", (unsigned)(uintptr_t)oreBlock,
            (unsigned)(uintptr_t)machineBlock);
    } else if (blockOf(ORE_BLOCK_ID) || blockOf(MACHINE_BLOCK_ID)) {
        LOG("block id %d or %d is taken: not registering", ORE_BLOCK_ID, MACHINE_BLOCK_ID);
        return;
    } else {
        oreBlock = makeBlock(ORE_BLOCK_ID, u"zerom_osmium", u"zerom_mek_ore", 3.0f, STR_ORE_BLOCK, STR_ORE_BLOCK_DESC, cokeOven::table(claySlots),
                             reinterpret_cast<void *>(oreName), reinterpret_cast<void *>(oreDesc), &oreItem);
        // the metal block shares the vanilla metal blocks' crafting menu slot (Block +0x4C/+0x50 like iron's)
        void *ironBlock = blockOf(IRON_BLOCK);
        if (oreBlock && ironBlock) {
            field<int>(oreBlock, BLOCK_CRAFT_MATERIAL) = field<int>(ironBlock, BLOCK_CRAFT_MATERIAL);
            field<int>(oreBlock, BLOCK_CRAFT_TYPE) = field<int>(ironBlock, BLOCK_CRAFT_TYPE);
        }
        machineVtable = copyVtable(claySlots, BLOCK_VTABLE_SLOTS);
        if (machineVtable)
            machineBlock = makeBlock(MACHINE_BLOCK_ID, u"zerom_machine", u"zerom_mek_machine", 3.5f, STR_MACHINE,
                                     STR_MACHINE_DESC, machineVtable, reinterpret_cast<void *>(machineName),
                                     reinterpret_cast<void *>(machineDesc), &machineItem, 12);
        if (machineBlock && !blockOf(GAS_BLOCK_ID) && !itemById(GAS_ITEM_ID))
            gasBlock = makeBlock(GAS_BLOCK_ID, u"zerom_mek_generator", u"zerom_mek_gas", 3.5f, STR_GAS, STR_GAS_DESC,
                                 machineVtable, reinterpret_cast<void *>(gasName), reinterpret_cast<void *>(gasDesc), &gasItem);
        createdThisLoad = true;
        if (machineBlock && !blockOf(ZM_BLOCK_WORKSHOP) && !itemById(WORKSHOP_ITEM_ID))
            workshop = makeBlock(ZM_BLOCK_WORKSHOP,u"zerom_workshop",u"zerom_workshop",3.5f,STR_OVEN,STR_OVEN_DESC,
                                 machineVtable,reinterpret_cast<void *>(workshopName),reinterpret_cast<void *>(workshopDesc),&workshopItem);
        makeBeVtable(true);
        groupMachineRecipes();
    }
    resolveRecipes();
    makeBeVtable(false);   // (made above for a new block; after a reload: found in the block)
    if (machineBlock)
        field<uint8_t>(machineBlock, BLOCK_IS_TICKING) = 1;   // random ticks: see machineRandomTick
    if (gasBlock)
        field<uint8_t>(gasBlock, BLOCK_IS_TICKING) = 1;
    if (workshop) field<uint8_t>(workshop,BLOCK_IS_TICKING) = 1;
    installSlots();
    cokeOven::install(claySlots);
    solar::install(claySlots);
    entityInstall();
}

static void onCreativeReady(void *)
{
    resolveRecipes();       // every mod has made its items by now
    if (!createdThisLoad)
        return;
    // Pipez may load after us. Its items and six storage columns must
    // exist before we add the Waystone, Backpack, wands and solar tiers.
    addRecipes();
    addFlightRecipe();
    addCompactOven();
    addFoundry();
    if (oreItem) {
        creativeAdd(CREATIVE_BUILDING, oreItem, V_ORE);
        creativeAdd(CREATIVE_BUILDING, oreItem, V_OSMIUM_BLOCK);
        creativeAdd(CREATIVE_BUILDING, oreItem, V_CASING);
        creativeAdd(CREATIVE_BUILDING, oreItem, V_URANIUM);
        creativeAdd(CREATIVE_BUILDING, oreItem, V_STEEL_BLOCK);
        creativeAdd(CREATIVE_BUILDING, oreItem, V_TITANIUM_BLOCK);
        creativeAdd(CREATIVE_BUILDING, oreItem, V_OVEN_BRICK);
        creativeAdd(CREATIVE_BUILDING, oreItem, V_MELT_BRICK);
    }
    if (machineItem)
        for (int t = 0; t < M_GAS; t++)
            creativeAdd(CREATIVE_REDSTONE, machineItem, t);
    if (gasItem)
        for (int t = M_GAS; t < M_OVEN; ++t)
            creativeAdd(CREATIVE_REDSTONE, gasItem, t - M_GAS);
    if (workshopItem) {
        creativeAdd(CREATIVE_REDSTONE, workshopItem, V_OVEN);
        creativeAdd(CREATIVE_REDSTONE, workshopItem, V_CLOCHE);
        creativeAdd(CREATIVE_REDSTONE, workshopItem, V_FARM);
        creativeAdd(CREATIVE_REDSTONE, workshopItem, V_SOLAR);
        for (int v = V_SOLAR2; v <= V_SOLAR4; ++v) creativeAdd(CREATIVE_REDSTONE, workshopItem, v);
        creativeAdd(CREATIVE_REDSTONE, workshopItem, V_STAR);
        creativeAdd(CREATIVE_REDSTONE, workshopItem, V_DRILL);
        creativeAdd(CREATIVE_REDSTONE, workshopItem, V_FOUNDRY);
    }
    for (int i = 0; i < NUM_ITEMS; ++i)
        if (items[i]) creativeAdd(ITEMS[i].id >= MEKA_HELM && ITEMS[i].id <= GRAVITY_UNIT ? CREATIVE_TOOLS : CREATIVE_MATERIALS, items[i]);
    LOG("added to the creative inventory (Building Blocks, Redstone, Materials)");
}

// ---- world generation: osmium and uranium ore in new overworld chunks ----
static uint64_t mix64(uint64_t z)
{
    z += 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}
static int nextIn(uint64_t &st, int bound)
{
    st = mix64(st);
    return (int)((st >> 33) % (uint64_t)bound);
}
static int chunksDone = 0, veinsPlaced = 0;
static void overworldPostProcess(void *src, int cx, int cz)
{
    ZEROM_NEXT(overworldPostProcess, postProcessRef, src, cx, cz);
    if (!oreFeature)
        return;
    void *level = field<void *>(src, OVERWORLD_SRC_LEVEL);
    void *random = (char *)src + OVERWORLD_SRC_RANDOM;   // the generator's Random, seeded for this chunk
    if (!level)
        return;
    uint64_t seed = gameFn<uint64_t (*)(void *)>(FN_LEVEL_GET_SEED)(level);
    uint64_t st = mix64(seed ^ mix64((uint64_t)(uint32_t)cx << 32 | (uint32_t)cz) ^ 0x05A1C0FFEEULL);
    for (int v = 0; v < VEINS_PER_CHUNK; v++) {
        BlockPos p = makePos(cx * 16 + 8 + nextIn(st, 16), VEIN_MIN_Y + nextIn(st, VEIN_MAX_Y - VEIN_MIN_Y),
                             cz * 16 + 8 + nextIn(st, 16));
        if (vslot<bool (*)(void *, void *, void *, BlockPos *)>(oreFeature, 2)(oreFeature, level, random, &p))   // Feature::place
            veinsPlaced++;
    }
    if (uraniumFeature) {
        for (int i = 0; i < 2; ++i) {
            BlockPos p = makePos(cx * 16 + 8 + nextIn(st, 16), 6 + nextIn(st, 34), cz * 16 + 8 + nextIn(st, 16));
            vslot<bool (*)(void *, void *, void *, BlockPos *)>(uraniumFeature, 2)(uraniumFeature, level, random, &p);
        }
    }
    if (++chunksDone % 64 == 1)
        LOG("overworld: %d new chunks, %d osmium veins", chunksDone, veinsPlaced);
}

static int ifloor(double v) { int i = (int)v; return (v < 0 && (double)i != v) ? i - 1 : i; }
static void *playerLevel(int &x, int &y, int &z)
{
    void *sp = zm->Server;
    if (!sp)
        return nullptr;
    x = ifloor(field<double>(sp, 0x118));
    y = ifloor(field<double>(sp, 0x120));
    z = ifloor(field<double>(sp, 0x128));
    return field<void *>(sp, 0xFC);   // Entity::level
}

#include "quests.inc"
#include "workshop_recipe_data.h"

// Only immutable plugin art. This callback runs when a card changes, never
// resolves a live stack or a game texture, and allocates no icon buffers.
static const uint8_t *recipeIcon(int id, int aux)
{
    if (const auto *icon = workshopLocalIcon(id,aux)) return icon;
    if (const auto *sign = guideSign(id)) return sign;
    if (aux < 0 || aux >= 16) return nullptr;
    if (id == ZM_BLOCK_PIPEZ || (id >= 1020 && id < 1024) || id == 1030 || id == 1016 || id == 1017 || id == 1018) {
        using Icon = const uint8_t *(*)(int, int);
        auto pipeIcon = reinterpret_cast<Icon>(zm->getService("pipez.recipeIcon.v1"));
        if (pipeIcon) return pipeIcon(wsids::gameItem(id), aux);
    }
    return nullptr;
}
static WorkshopRecipes ownBook;
static const WorkshopRecipes *recipeBookNow = &ownBook;   // later the one with the game's recipes
#define recipeBook (*recipeBookNow)

#include "game_recipes.inc"
#include "quick_craft.inc"
#include "machine_load.inc"
#include "autocraft.inc"
// The crafting table opens our list. Crouching opens the game's own menu, for
// banners, fireworks, dyes and repairs.
static const uint32_t FN_CRAFTING_TABLE_USE = 0x81119174;
static void *tableUseRef = nullptr;
static bool tableUse(void *self, void *level, const BlockPos *pos, void *state, void **player, int hand, void *dir,
                     float hx, float hy, float hz, bool soundOnly)
{
    auto open = reinterpret_cast<void (*)(void)>(zm->getService ? zm->getService("zerom.table.v1") : nullptr);
    if (open && !soundOnly && level && !isClient(level) && player && *player && *player == zm->Server &&
        !static_cast<ServerPlayer *>(*player)->isSneaking()) {
        open();
        return true;
    }
    return ZEROM_NEXT(tableUse,tableUseRef,self,level,pos,state,player,hand,dir,hx,hy,hz,soundOnly);
}
static int orderWorst;     // longest turn of the order in microseconds, for the dev report
static void discoverAndFollow(void *arg)
{
    gameRecipes::load();
    discover(arg);
    const uint64_t planStart = sceKernelGetProcessTimeWide();
    autocraft::think();
    const int planTime = int(sceKernelGetProcessTimeWide() - planStart);
    if (planTime > orderWorst) orderWorst = planTime;
    quickCraft::followJob();
}
#include "grave.h"
#include "flight.inc"
#include "grave.inc"
#include "mob_loot.inc"
#include "mob_cards.inc"
static Tab journalTab;

static GameModInfo gameModInfo = {1, (char *)"Mekanism", (char *)"Bizzy", nullptr};
static GameMod gameMod;

static void hooksTask(void *)   // after the blocks exist: the ore feature + the generation hook
{
    if (!oreBlock || postProcessRef)
        return;
    if ((oreFeature = gameNew(0x18)) != nullptr)
        gameFn<void *(*)(void *, void *, int)>(FN_OREFEATURE_CTOR)(oreFeature, stateById(ORE_BLOCK_ID, V_ORE), VEIN_SIZE);
    if ((uraniumFeature = gameNew(0x18)) != nullptr)
        gameFn<void *(*)(void *, void *, int)>(FN_OREFEATURE_CTOR)(uraniumFeature, stateById(ORE_BLOCK_ID, V_URANIUM), 5);
    postProcessRef = zm->hookGameFunction(FN_OVERWORLD_POSTPROCESS, (const void *)overworldPostProcess);
    if (!tableUseRef) tableUseRef = zm->hookGameFunction(FN_CRAFTING_TABLE_USE, (const void *)tableUse);
    LOG("osmium generation %s, machine block entities %s", postProcessRef ? "on" : "FAILED",
        machineBlock && field<uint8_t>(machineBlock, BLOCK_IS_ENTITY) ? "on" : "OFF");
}

static void startFunction(ZeroMData *z)
{
    if (z->apiVersion < 9) {
        LOG("needs ZeroM v30+ (mod API v9); found v%u", (unsigned)z->apiVersion);
        return;
    }
    init(z);
    if (!wsids::numbers) { LOG("Missing Workshop ID service"); return; }
    sharedCrops = static_cast<const ZeroMCrops *>(z->getService ? z->getService(ZEROM_CROPS_SERVICE) : nullptr);
    if (sharedCrops && (sharedCrops->version != 1 || sharedCrops->bytes < sizeof(*sharedCrops))) sharedCrops = nullptr;
    z->registerService("zerom.pipefaces.v1",reinterpret_cast<void *>(pipeFaces));
    z->registerService("workshop.death.v1",reinterpret_cast<void *>(deathRecord));
    z->registerService(BIG_TORCH_SERVICE,reinterpret_cast<void *>(torchTable));
    z->registerService(WAYSTONE_SERVICE,reinterpret_cast<void *>(waystoneTable));
    z->registerService(WORKSHOP_RESOURCES_SERVICE,reinterpret_cast<void *>(describeResources));
    z->registerService(BLOCK_STATUS_MACHINES,reinterpret_cast<void *>(blockStatus::query));
    z->registerService("workshop.charge.v1",reinterpret_cast<void *>(solar::charge));
    z->registerService("workshop.journal.v1",&journalTab);
    z->registerService(WORKSHOP_BOOK_SERVICE, &workshopBook);
    quickCraft::bench.load = machineLoad::press;
    ownBook = workshop_recipes::catalogue(recipeIcon,&quickCraft::bench);
    if (auto pictures = reinterpret_cast<AddPagePictures>(zm->getService ? zm->getService(PAGE_PICTURES) : nullptr)) pictures(recipeIcon);
    gameRecipes::publish(ownBook,false);
    z->registerService(WORKSHOP_NOTICE_SERVICE, &workshopNotices);
    z->registerService(WORKSHOP_STORAGE_SERVICE, reinterpret_cast<void *>(storageDiscovery));
    z->registerService(COKE_PLACEMENT_SERVICE,reinterpret_cast<void *>(static_cast<coke::FinishBrick>(cokeOven::finishBrick)));
    z->registerService("workshop.flight.v1", &flightMeter);
    flight::install(z);
    grave::install(z);
    mobCards::install(z);
    z->registerService("workshop.discover.v1",reinterpret_cast<void *>(discoverAndFollow));
    auto addStaticIcon = staticIconWriter(z);
    z->registerString(STR_ORE_BLOCK, (const uint16_t *)u"Osmium");
    z->registerString(STR_ORE_BLOCK_DESC, (const uint16_t *)u"Osmium.");
    z->registerString(STR_ORE, (const uint16_t *)u"Osmium Ore");
    z->registerString(STR_ORE_DESC, (const uint16_t *)u"Found deep in the overworld. Smelt it, or double it in an Enrichment Chamber.");
    z->registerString(STR_OSMIUM_BLOCK, (const uint16_t *)u"Block of Osmium");
    z->registerString(STR_OSMIUM_BLOCK_DESC, (const uint16_t *)u"Nine osmium ingots, compacted.");
    z->registerString(STR_MACHINE, (const uint16_t *)u"Machine");
    z->registerString(STR_MACHINE_DESC, (const uint16_t *)u"A machine.");
    z->registerString(STR_ENRICH, (const uint16_t *)u"Enrichment Chamber");
    z->registerString(STR_ENRICH_DESC, (const uint16_t *)u"Ores into two dusts; coal, redstone and diamonds into their enriched form. Energy from a storage network or fuel in its second slot.");
    z->registerString(STR_CRUSH, (const uint16_t *)u"Crusher");
    z->registerString(STR_CRUSH_DESC, (const uint16_t *)u"Crushes ingots into dust, stone into cobblestone, gravel and sand. On a network it refills what you put in.");
    z->registerString(STR_SMELT, (const uint16_t *)u"Energized Smelter");
    z->registerString(STR_SMELT_DESC, (const uint16_t *)u"Smelts dusts into ingots. Energy from a storage network or fuel in its second slot.");
    z->registerString(STR_GENERATOR, (const uint16_t *)u"Heat Generator");
    z->registerString(STR_GENERATOR_DESC, (const uint16_t *)u"Connect to a Storage Controller. Burns fuel or uses nearby lava. Use a book on any machine for tips.");
    z->registerString(STR_INFUSE, (const uint16_t *)u"Metallurgic Infuser");
    z->registerString(STR_INFUSE_DESC, (const uint16_t *)u"Use carbon, redstone or diamond on the left. Each has its own reserve. Point at a gauge to see its capacity.");
    z->registerString(STR_FACTORY + 0, (const uint16_t *)u"Basic Enriching Factory");
    z->registerString(STR_FACTORY + 1, (const uint16_t *)u"Works like an Enrichment Chamber on 3 items at once. Pulls the items in its filter from a storage network.");
    z->registerString(STR_FACTORY + 2, (const uint16_t *)u"Advanced Enriching Factory");
    z->registerString(STR_FACTORY + 3, (const uint16_t *)u"Works like an Enrichment Chamber on 5 items at once. Pulls the items in its filter from a storage network.");
    z->registerString(STR_FACTORY + 4, (const uint16_t *)u"Elite Enriching Factory");
    z->registerString(STR_FACTORY + 5, (const uint16_t *)u"Works like an Enrichment Chamber on 7 items at once. Pulls the items in its filter from a storage network.");
    z->registerString(STR_FACTORY + 6, (const uint16_t *)u"Basic Crushing Factory");
    z->registerString(STR_FACTORY + 7, (const uint16_t *)u"Works like a Crusher on 3 items at once. Pulls the items in its filter from a storage network.");
    z->registerString(STR_FACTORY + 8, (const uint16_t *)u"Advanced Crushing Factory");
    z->registerString(STR_FACTORY + 9, (const uint16_t *)u"Works like a Crusher on 5 items at once. Pulls the items in its filter from a storage network.");
    z->registerString(STR_FACTORY + 10, (const uint16_t *)u"Elite Crushing Factory");
    z->registerString(STR_FACTORY + 11, (const uint16_t *)u"Works like a Crusher on 7 items at once. Pulls the items in its filter from a storage network.");
    z->registerString(STR_FACTORY + 12, (const uint16_t *)u"Basic Smelting Factory");
    z->registerString(STR_FACTORY + 13, (const uint16_t *)u"Works like an Energized Smelter on 3 items at once. Pulls the items in its filter from a storage network.");
    z->registerString(STR_FACTORY + 14, (const uint16_t *)u"Advanced Smelting Factory");
    z->registerString(STR_FACTORY + 15, (const uint16_t *)u"Works like an Energized Smelter on 5 items at once. Pulls the items in its filter from a storage network.");
    z->registerString(STR_FACTORY + 16, (const uint16_t *)u"Elite Smelting Factory");
    z->registerString(STR_FACTORY + 17, (const uint16_t *)u"Works like an Energized Smelter on 7 items at once. Pulls the items in its filter from a storage network.");
    z->registerString(STR_SEPARATOR, (const uint16_t *)u"Electrolytic Separator");
    z->registerString(STR_SEPARATOR_DESC, (const uint16_t *)u"Uses network energy to split adjacent source water or water buckets into hydrogen and oxygen.");
    z->registerString(STR_GAS, (const uint16_t *)u"Gas-Burning Generator");
    z->registerString(STR_REACTOR, (const uint16_t *)u"Fission Reactor");
    z->registerString(STR_REACTOR_DESC, (const uint16_t *)u"Centre on a 3x4x3 casing wall, second row up. Feed water and Fissile Fuel. Outputs up to 3,200 FE/t.");
    z->registerString(STR_BUILDER, (const uint16_t *)u"Builder");
    z->registerString(STR_BUILDER_DESC, (const uint16_t *)u"Insert a Quarry Card to mine a 7x7 area below. Uses 1,200 FE per block. Remove card to pause.");
    z->registerString(STR_CUBE, (const uint16_t *)u"Basic Energy Cube");
    z->registerString(STR_CUBE_DESC, (const uint16_t *)u"Stores 160,000 FE. Connect RF to balance the controller at half charge. Breaking loses charge.");
    z->registerString(STR_ADV_CUBE, (const uint16_t *)u"Advanced Energy Cube");
    z->registerString(STR_ADV_CUBE_DESC, (const uint16_t *)u"Stores 640,000 FE. Connect RF to balance the controller at half charge. Breaking loses charge.");
    z->registerString(STR_ELITE_CUBE, (const uint16_t *)u"Elite Energy Cube");
    z->registerString(STR_ELITE_CUBE_DESC, (const uint16_t *)u"Stores 2,560,000 FE. Connect RF to balance the controller at half charge. Breaking loses charge.");
    z->registerString(STR_ULT_CUBE, (const uint16_t *)u"Ultimate Energy Cube");
    z->registerString(STR_ULT_CUBE_DESC, (const uint16_t *)u"Stores 10,240,000 FE. Connect RF to balance the controller at half charge. Breaking loses charge.");
    z->registerString(STR_PURIFY, (const uint16_t *)u"Purification Chamber");
    z->registerString(STR_PURIFY_DESC, (const uint16_t *)u"Oxygen turns ore into three clumps or a shard into one. Left slot filters network input.");
    z->registerString(STR_INJECT, (const uint16_t *)u"Chemical Injection");
    z->registerString(STR_INJECT_DESC, (const uint16_t *)u"Hydrogen turns ore into four shards or a crystal into one. Left slot filters network input.");
    z->registerString(STR_DISSOLVE, (const uint16_t *)u"Dissolution Chamber");
    z->registerString(STR_DISSOLVE_DESC, (const uint16_t *)u"Hydrogen and oxygen turn one ore into five slurry. Place a pull sample on the left.");
    z->registerString(STR_WASH, (const uint16_t *)u"Chemical Washer");
    z->registerString(STR_WASH_DESC, (const uint16_t *)u"Wash slurry with a water source or connected water pipe. Left slot filters network input.");
    z->registerString(STR_CRYSTAL, (const uint16_t *)u"Crystallizer");
    z->registerString(STR_CRYSTAL_DESC, (const uint16_t *)u"Convert clean slurry into crystals. Place a pull sample on the left.");
    z->registerString(STR_PRC, (const uint16_t *)u"Pressurized Reaction Chamber");
    z->registerString(STR_PRC_DESC, (const uint16_t *)u"Two Bio Fuel, hydrogen and water make Substrate and ethylene. Put a Bio Fuel sample on the left for auto-feed.");
    z->registerString(STR_FLUID_TANK, (const uint16_t *)u"Fluid Tank");
    z->registerString(STR_FLUID_TANK_DESC, (const uint16_t *)u"Stores 16 buckets of water. Use a source or buckets. Connect a fluid pipe. Drain before breaking.");
    z->registerString(STR_OVEN,(const uint16_t *)u"Compact Coke Oven");
    z->registerString(STR_OVEN_DESC,(const uint16_t *)u"Makes coke and steel in 8 seconds each, in one block. The oven of bricks takes over a minute.");
    z->registerString(STR_OVEN_BRICK,(const uint16_t *)u"Coke Oven Bricks");
    z->registerString(STR_OVEN_BRICK_DESC,(const uint16_t *)u"Stack 27 into a solid 3x3x3 cube. The last one turns it into a Coke Oven for coke and steel.");
    z->registerString(STR_CLOCHE,(const uint16_t *)u"Garden Cloche");
    z->registerString(STR_CLOCHE_DESC,(const uint16_t *)u"Plant any seed, carrot, potato, cane, cactus or nether wart once. Harvests every 30 seconds for 8 FE/t and 100 mB of water.");
    z->registerString(STR_GRAVE,(const uint16_t *)u"Gravestone");
    z->registerString(STR_GRAVE_DESC,(const uint16_t *)u"Holds what you carried when you died. Use it to take everything back.");
    z->registerString(STR_FARM,(const uint16_t *)u"Mob Farm");
    z->registerString(STR_SOLAR,(const uint16_t *)u"Solar Panel");
    z->registerString(STR_SOLAR_DESC,(const uint16_t *)u"Makes 8 FE/t by day under open sky. Two and a Steel Casing make a better one.");
    z->registerString(STR_STAR,(const uint16_t *)u"Star Solar Panel");
    z->registerString(STR_STAR_DESC,(const uint16_t *)u"Makes 1,024 FE/t day and night under open sky, 2,048 on the Moon.");
    z->registerString(STR_SOLAR2,(const uint16_t *)u"Advanced Solar Panel");
    z->registerString(STR_SOLAR2_DESC,(const uint16_t *)u"Makes 32 FE/t by day under open sky. Two and an Advanced Circuit make a better one.");
    z->registerString(STR_SOLAR3,(const uint16_t *)u"Elite Solar Panel");
    z->registerString(STR_SOLAR3_DESC,(const uint16_t *)u"Makes 128 FE/t by day under open sky. Two and a Block of Titanium make a better one.");
    z->registerString(STR_SOLAR4,(const uint16_t *)u"Titanium Solar Panel");
    z->registerString(STR_SOLAR4_DESC,(const uint16_t *)u"Makes 512 FE/t by day under open sky. A Star Core makes it work at night too.");
    z->registerString(STR_TITANIUM_BLOCK,(const uint16_t *)u"Block of Titanium");
    z->registerString(STR_TITANIUM_BLOCK_DESC,(const uint16_t *)u"Nine titanium. Turns two Elite Solar Panels into a Titanium one.");
    z->registerString(STR_MELT_BRICK,(const uint16_t *)u"Smeltery Bricks");
    z->registerString(STR_MELT_BRICK_DESC,(const uint16_t *)u"Put 26 around a Big Smeltery to a 3x3x3 cube. They become one machine.");
    z->registerString(STR_FOUNDRY,(const uint16_t *)u"Big Smeltery");
    z->registerString(STR_FOUNDRY_DESC,(const uint16_t *)u"Melts metals into one tank, where they mix. Middle of a side of a brick cube, lava below.");
    z->registerString(STR_DRILL,(const uint16_t *)u"Space Drill");
    z->registerString(STR_DRILL_DESC,(const uint16_t *)u"Digs up ore on the Moon or Mars forever. Needs power, and a chest beside it.");
    z->registerString(STR_FARM_DESC,(const uint16_t *)u"Makes the drops of the mob on a Mob Card. Uses 20 FE/t and one Bio Fuel a kill, or Coal Coke for Nether mobs.");
    addStaticIcon((const uint16_t *)u"zerom_workshop_pink",ZEROM_WORKSHOP_PINK,0);
    addStaticIcon((const uint16_t *)u"zerom_workshop_white",ZEROM_WORKSHOP_WHITE,0);
    addStaticIcon((const uint16_t *)u"zerom_workshop_yellow",ZEROM_WORKSHOP_YELLOW,0);
    addStaticIcon((const uint16_t *)u"zerom_workshop_orange",ZEROM_WORKSHOP_ORANGE,0);
    addStaticIcon((const uint16_t *)u"zerom_workshop_magenta",ZEROM_WORKSHOP_MAGENTA,0);
    addStaticIcon((const uint16_t *)u"zerom_workshop_light_blue",ZEROM_WORKSHOP_LIGHT_BLUE,0);
    addStaticIcon((const uint16_t *)u"zerom_workshop_gray",ZEROM_WORKSHOP_GRAY,0);
    addStaticIcon((const uint16_t *)u"zerom_workshop_lime",ZEROM_WORKSHOP_LIME,0);
    addStaticIcon((const uint16_t *)u"zerom_workshop_silver",ZEROM_WORKSHOP_SILVER,0);
    addStaticIcon((const uint16_t *)u"zerom_workshop_cyan",ZEROM_WORKSHOP_CYAN,0);
    addStaticIcon((const uint16_t *)u"zerom_workshop_purple",ZEROM_WORKSHOP_PURPLE,0);
    addStaticIcon((const uint16_t *)u"zerom_workshop_blue",ZEROM_WORKSHOP_BLUE,0);
    addStaticIcon((const uint16_t *)u"zerom_workshop_brown",ZEROM_WORKSHOP_BROWN,0);
    addStaticIcon((const uint16_t *)u"zerom_workshop_green",ZEROM_WORKSHOP_GREEN,0);
    z->registerImage((const uint16_t *)u"armor/zerom_suit_1",ZEROM_SUIT_1,64,32);
    z->registerImage((const uint16_t *)u"armor/zerom_suit_2",ZEROM_SUIT_2,64,32);
    z->registerString(STR_CHEM_TANK, (const uint16_t *)u"Chemical Tank");
    z->registerString(STR_CHEM_TANK_DESC, (const uint16_t *)u"Stores up to 16,000 mB each of hydrogen, oxygen and ethylene. Connect a gas pipe. Drain before breaking.");
    z->registerString(STR_BARREL, (const uint16_t *)u"Waste Barrel");
    z->registerString(STR_BARREL_DESC, (const uint16_t *)u"Stores up to 64 Nuclear Waste from the item network. One becomes a Decay Core each minute.");
    z->registerString(STR_STEEL_BLOCK, (const uint16_t *)u"Block of Steel");
    z->registerString(STR_STEEL_BLOCK_DESC, (const uint16_t *)u"Nine steel ingots. A Rocket needs two.");
    z->registerString(STR_CASING, (const uint16_t *)u"Reactor Casing");
    z->registerString(STR_CASING_DESC, (const uint16_t *)u"Build a hollow 3x4x3 shell from 33 casings and one Fission Reactor. It becomes one machine.");
    z->registerString(STR_URANIUM, (const uint16_t *)u"Uranium Ore");
    z->registerString(STR_URANIUM_DESC, (const uint16_t *)u"Found in new chunks underground. Enrich to make two Fissile Fuel.");
    z->registerString(STR_GAS_DESC, (const uint16_t *)u"Burns ethylene for 800 FE/t or hydrogen for 80 FE/t. Requires gas and power connections.");
    z->registerString(STR_BIO, (const uint16_t *)u"Bio-Generator");
    z->registerString(STR_BIO_DESC, (const uint16_t *)u"Burns Bio Fuel (crushed plants) into its storage network: 140 FE/t, 5 seconds each.");
    for (int i = 0; i < NUM_ITEMS; i++) {
        z->registerString(STR_ITEMS + 2 * i, (const uint16_t *)ITEMS[i].name);
        z->registerString(STR_ITEMS + 2 * i + 1, (const uint16_t *)ITEMS[i].desc);
    }
    // blocks atlas (type 0): ColoredBlock icons <iconName>_<colour>; items atlas (type 1)
    addStaticIcon((const uint16_t *)u"zerom_mek_ore_white", ZEROM_MEK_ORE_WHITE, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_ore_orange", ZEROM_MEK_ORE_ORANGE, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_white", ZEROM_MEK_MACHINE_WHITE, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_orange", ZEROM_MEK_MACHINE_ORANGE, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_magenta", ZEROM_MEK_MACHINE_MAGENTA, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_light_blue", ZEROM_MEK_MACHINE_LIGHT_BLUE, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_yellow", ZEROM_MEK_MACHINE_YELLOW, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_lime", ZEROM_MEK_MACHINE_LIME, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_pink", ZEROM_MEK_MACHINE_PINK, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_gray", ZEROM_MEK_MACHINE_GRAY, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_silver", ZEROM_MEK_MACHINE_SILVER, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_cyan", ZEROM_MEK_MACHINE_CYAN, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_purple", ZEROM_MEK_MACHINE_PURPLE, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_blue", ZEROM_MEK_MACHINE_BLUE, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_brown", ZEROM_MEK_MACHINE_BROWN, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_green", ZEROM_MEK_MACHINE_GREEN, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_red", ZEROM_MEK_MACHINE_RED, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_machine_black", ZEROM_MEK_MACHINE_BLACK, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_yellow", ZEROM_MEK_GAS_YELLOW, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_lime", ZEROM_MEK_GAS_LIME, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_pink", ZEROM_MEK_GAS_PINK, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_gray", ZEROM_MEK_GAS_GRAY, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_silver", ZEROM_MEK_GAS_SILVER, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_cyan", ZEROM_MEK_GAS_CYAN, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_purple", ZEROM_MEK_GAS_PURPLE, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_blue", ZEROM_MEK_GAS_BLUE, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_green", ZEROM_MEK_GAS_GREEN, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_red", ZEROM_MEK_GAS_RED, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_black", ZEROM_MEK_GAS_BLACK, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_brown", ZEROM_MEK_GAS_BROWN, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_white", ZEROM_MEK_GAS_WHITE, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_orange", ZEROM_MEK_GAS_ORANGE, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_magenta", ZEROM_MEK_GAS_MAGENTA, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_gas_light_blue", ZEROM_MEK_GAS_LIGHT_BLUE, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_ore_magenta", ZEROM_MEK_ORE_MAGENTA, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_ore_light_blue", ZEROM_MEK_ORE_LIGHT_BLUE, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_ore_yellow", ZEROM_MEK_ORE_YELLOW, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_ore_lime", ZEROM_MEK_ORE_LIME, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_ore_pink", ZEROM_MEK_ORE_PINK, 0);
    addStaticIcon((const uint16_t *)u"zerom_mek_ore_blue", ZEROM_MEK_ORE_BLUE, 0);
    addStaticIcon((const uint16_t *)u"zerom_workshop_red", ZEROM_WORKSHOP_RED, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_00", ZEROM_MELT_00, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_01", ZEROM_MELT_01, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_02", ZEROM_MELT_02, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_03", ZEROM_MELT_03, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_04", ZEROM_MELT_04, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_05", ZEROM_MELT_05, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_06", ZEROM_MELT_06, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_07", ZEROM_MELT_07, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_08", ZEROM_MELT_08, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_09", ZEROM_MELT_09, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_10", ZEROM_MELT_10, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_11", ZEROM_MELT_11, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_12", ZEROM_MELT_12, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_13", ZEROM_MELT_13, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_14", ZEROM_MELT_14, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_15", ZEROM_MELT_15, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_16", ZEROM_MELT_16, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_17", ZEROM_MELT_17, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_18", ZEROM_MELT_18, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_19", ZEROM_MELT_19, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_20", ZEROM_MELT_20, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_21", ZEROM_MELT_21, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_22", ZEROM_MELT_22, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_23", ZEROM_MELT_23, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_24", ZEROM_MELT_24, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_25", ZEROM_MELT_25, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_26", ZEROM_MELT_26, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_27", ZEROM_MELT_27, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_28", ZEROM_MELT_28, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_29", ZEROM_MELT_29, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_30", ZEROM_MELT_30, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_31", ZEROM_MELT_31, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_32", ZEROM_MELT_32, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_33", ZEROM_MELT_33, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_34", ZEROM_MELT_34, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_35", ZEROM_MELT_35, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_36", ZEROM_MELT_36, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_37", ZEROM_MELT_37, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_38", ZEROM_MELT_38, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_39", ZEROM_MELT_39, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_40", ZEROM_MELT_40, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_41", ZEROM_MELT_41, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_42", ZEROM_MELT_42, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_43", ZEROM_MELT_43, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_44", ZEROM_MELT_44, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_45", ZEROM_MELT_45, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_46", ZEROM_MELT_46, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_47", ZEROM_MELT_47, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_48", ZEROM_MELT_48, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_49", ZEROM_MELT_49, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_50", ZEROM_MELT_50, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_51", ZEROM_MELT_51, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_52", ZEROM_MELT_52, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_53", ZEROM_MELT_53, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_54", ZEROM_MELT_54, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_55", ZEROM_MELT_55, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_56", ZEROM_MELT_56, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_57", ZEROM_MELT_57, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_58", ZEROM_MELT_58, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_59", ZEROM_MELT_59, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_60", ZEROM_MELT_60, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_61", ZEROM_MELT_61, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_62", ZEROM_MELT_62, 0);
    addStaticIcon((const uint16_t *)u"zerom_melt_63", ZEROM_MELT_63, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_00", ZEROM_CORE_00, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_01", ZEROM_CORE_01, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_02", ZEROM_CORE_02, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_03", ZEROM_CORE_03, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_04", ZEROM_CORE_04, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_05", ZEROM_CORE_05, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_06", ZEROM_CORE_06, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_07", ZEROM_CORE_07, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_08", ZEROM_CORE_08, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_09", ZEROM_CORE_09, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_10", ZEROM_CORE_10, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_11", ZEROM_CORE_11, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_12", ZEROM_CORE_12, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_13", ZEROM_CORE_13, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_14", ZEROM_CORE_14, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_15", ZEROM_CORE_15, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_16", ZEROM_CORE_16, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_17", ZEROM_CORE_17, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_18", ZEROM_CORE_18, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_19", ZEROM_CORE_19, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_20", ZEROM_CORE_20, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_21", ZEROM_CORE_21, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_22", ZEROM_CORE_22, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_23", ZEROM_CORE_23, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_24", ZEROM_CORE_24, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_25", ZEROM_CORE_25, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_26", ZEROM_CORE_26, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_27", ZEROM_CORE_27, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_28", ZEROM_CORE_28, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_29", ZEROM_CORE_29, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_30", ZEROM_CORE_30, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_31", ZEROM_CORE_31, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_32", ZEROM_CORE_32, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_33", ZEROM_CORE_33, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_34", ZEROM_CORE_34, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_35", ZEROM_CORE_35, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_36", ZEROM_CORE_36, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_37", ZEROM_CORE_37, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_38", ZEROM_CORE_38, 0);
    addStaticIcon((const uint16_t *)u"zerom_core_39", ZEROM_CORE_39, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_00", ZEROM_OVEN_00, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_01", ZEROM_OVEN_01, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_02", ZEROM_OVEN_02, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_03", ZEROM_OVEN_03, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_04", ZEROM_OVEN_04, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_05", ZEROM_OVEN_05, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_06", ZEROM_OVEN_06, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_07", ZEROM_OVEN_07, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_08", ZEROM_OVEN_08, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_09", ZEROM_OVEN_09, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_10", ZEROM_OVEN_10, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_11", ZEROM_OVEN_11, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_12", ZEROM_OVEN_12, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_13", ZEROM_OVEN_13, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_14", ZEROM_OVEN_14, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_15", ZEROM_OVEN_15, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_16", ZEROM_OVEN_16, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_17", ZEROM_OVEN_17, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_18", ZEROM_OVEN_18, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_19", ZEROM_OVEN_19, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_20", ZEROM_OVEN_20, 0);
    addStaticIcon((const uint16_t *)u"zerom_oven_21", ZEROM_OVEN_21, 0);
    for (const ItemDef &d : ITEMS)
        addStaticIcon((const uint16_t *)d.reg, d.icon, 1);
    z->onUnload(entityUninstall, nullptr);   // before ZeroM releases the dynamic_cast hook
    z->onItemsReady(onItemsReady, nullptr);
    z->onItemsReady(hooksTask, nullptr);
    z->onCreativeReady(onCreativeReady, nullptr);
    LOG("loaded (ZeroM mod API v%u)", (unsigned)z->apiVersion);
}

extern "C" {

int module_start(SceSize, const void *)
{
    setupQuests(journalTab);
    gameMod.tabs = &journalTab;
    gameMod.tab_count = 1;
    gameMod.current_shown_tab = 0;
    workshop_keys::mekanism(&gameModInfo);
    gameMod.gameModInfo = &gameModInfo;
    gameMod.startFunction = startFunction;
    return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize, const void *)
{
    // A failed registry preflight can unload the descriptor before start().
    if (!zm) return SCE_KERNEL_STOP_SUCCESS;
    sounds::stop();
    // nothing of ours may stay in the game's objects: vtable slots, the items' name mappers, the entity flag
    entityUninstall(nullptr);   // normally already done by the onUnload task
    restoreSlots();
    if (zm) {
        if (oreItem) {
            field<void *>(oreItem, MBI_NAME_FN) = gameText(FN_VANILLA_NAME_MAPPER + 1);
            field<void *>(oreItem, MBI_DESC_FN) = gameText(FN_VANILLA_DESC_MAPPER + 1);
        }
        if (workshopItem) {
            field<void *>(workshopItem,MBI_NAME_FN) = gameText(FN_VANILLA_NAME_MAPPER + 1);
            field<void *>(workshopItem,MBI_DESC_FN) = gameText(FN_VANILLA_DESC_MAPPER + 1);
        }
        if (gasItem) {
            field<void *>(gasItem, MBI_NAME_FN) = gameText(FN_VANILLA_NAME_MAPPER + 1);
            field<void *>(gasItem, MBI_DESC_FN) = gameText(FN_VANILLA_DESC_MAPPER + 1);
        }
        if (machineItem) {
            field<void *>(machineItem, MBI_NAME_FN) = gameText(FN_VANILLA_NAME_MAPPER + 1);
            field<void *>(machineItem, MBI_DESC_FN) = gameText(FN_VANILLA_DESC_MAPPER + 1);
        }
    }
    return SCE_KERNEL_STOP_SUCCESS;
}

int _start(SceSize, const void *) __attribute__((weak, alias("module_start")));

GameMod *getGameMod() { return &gameMod; }

} // extern "C"
