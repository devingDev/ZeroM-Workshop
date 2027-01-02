#define ZEROM_WORKSHOP_RUNTIME 1
// PipezMod: item pipes for Minecraft PS Vita v1.84 (idea from the Pipez mod for Java Edition).
//
//   Item Pipe        (block 254, data 0) carries items; connects to pipes on all six sides.
//   Extracting Pipe  (block 254, data 1) every 8 ticks pulls up to 4 items out of the containers next
//                    to it (chests, barrels, hoppers, dispensers, shulker boxes; furnaces only from the
//                    result slot) and sends them through the connected pipes into the other containers
//                    touching the network, round robin, nearest first.
//   Sink             (data 7) supplies renewable water to adjacent machines, Fluid and Universal Pipes
//                    and empty buckets. It needs no block entity, scheduled tick or saved contents.
//
//   Storage Controller (data 8)  the heart of a storage network (Refined Storage-like): every container
//                    touching the controller or its cables is network storage. Using it: summary in chat.
//   Storage Cable    (data 9) connects storage blocks; does not connect to item pipes.
//   Storage Grid     (data 10) using it opens a 54-slot chest screen showing the network's items (one stack
//                    per kind, most first); taking / putting items there takes them out of / puts them
//                    into the network. More than 54 kinds: right stick scrolls (ZeroM v29+).
//   Storage Importer (data 11) every 8 ticks moves up to 8 items from the containers next to it into the
//                    network. Storage Exporter (data 12) keeps the containers next to it stocked with the
//                    kinds of items they already hold. Their containers are not network storage.
//   Disk Drive       (data 13) a block with a real block entity (9 slots, saved by the game) for Storage Disks;
//                    using it opens a "Disk Drive" screen that takes only disks.
//   Waystone         (data 15, top half 14) two blocks tall. Lists every other Waystone in the world and takes the player there. Joins no pipe
//                    or storage network. See src/waystones.inc. Its recipe is in MekanismMod (it needs steel).
//   Storage Disks    (items 1020-1023: 1k, 4k, 16k, 64k items, 512 kinds each) keep their contents in their own
//                    NBT; disks in a drive on the network are storage (used before chests). Needs ZeroM v29.
//   Backpack         (item 1016) 27 slots kept in the item's own tag (backpack.inc)
//   Builder's Wand   (item 1017) copies blocks across a face, from the bag or a linked network (wand.inc)
//   Wireless Grid    (item 1030) use it on a controller to link it, then use it anywhere (any dimension) to open
//                    that network's grid.
//   Recipes (Transport; the crafting menu shows at most 12 entries per group):
//     8 Item Pipes = iron, glass, iron; Extracting Pipe = Item Pipe + redstone + iron (shapeless);
//     Storage Controller = iron/redstone ring around a gold ingot; 8 Storage Cables = glass, redstone, glass;
//     Storage Grid = glass row, redstone + crafting table + redstone, iron row; Importer = cable + hopper,
//     Exporter = cable + dropper (shapeless; in the inventory's 2x2 menu: the table's Transport is full);
//     Disk Drive = iron/redstone ring around a chest; disks = glass/redstone/glass, redstone + core + redstone,
//     iron row (core: iron, gold, diamond, emerald); both in the Armour group.
//
// Pipes, the Sink and storage blocks share block 254 and its 16 data values.
// Looks: own textures (assets/zerom_pipe_<colour>.png, drawn by assets_src/make_textures.py) in the
// blocks atlas, which ZeroM v26 expands to 68 rows. With an older ZeroM (no free cells) the pipes fall
// back to the stained terracotta textures.
//
// How (v1.84 addresses, see ZeroM/docs/GAME_RE_NOTES.md):
//   - the block is a StainedHardenedClayBlock (ColoredBlock: 16 states, icons <iconName>_<colour>),
//     with a copy of its vtable whose tick / onPlace / neighborChanged slots point here (put back in
//     module_stop, re-done after a PluginReload)
//   - its item is a MultiBlockItem (keeps the aux value as block data) with name/description mappers
//   - scheduled ticks: Level::addToTickNextTick (vtable +0x104; a no-op on the client level)
//   - containers: HopperBlockEntity::getContainerAt(level, x, y, z) and HopperBlockEntity::addItem
//     (src, dst, item, face) do the hopper's own checks (sided containers, stacking, setChanged)
#include <psp2/kernel/clib.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/processmgr.h>
#include <stdint.h>
#include <stdlib.h>   // menuitems.h uses malloc/realloc
#include "gamemod.h"
#include "static_icons.h"
#include "zerom_items.h"
#include "zerom_workshop_keys.h"
#include "container_slots.h"
#include "icon_zerom_pipe_magenta.h"
#include "icon_zerom_pipe_light_blue.h"
#include "icon_zerom_pipe_yellow.h"
#include "icon_zerom_pipe_lime.h"
#include "icon_zerom_pipe_pink.h"
#include "pipez_routes.h"
#include "pipez_crafting.h"
#include "pipez_controls.h"                // the storage network for other mods (ZeroM API v9 service)
#include "workshop_marks.h"
#include "workshop_resources.h"
#include "icon_zerom_pipe_white.h"    // generated from assets/*.png by dev.cmd (tools/png2c.py)
#include "icon_zerom_pipe_orange.h"
#include "icon_zerom_pipe_silver.h"
#include "icon_zerom_pipe_cyan.h"
#include "icon_zerom_pipe_purple.h"
#include "icon_zerom_pipe_blue.h"
#include "icon_zerom_pipe_brown.h"
#include "icon_zerom_pipe_green.h"
#include "icon_zerom_pipe_gray.h"
#include "icon_zerom_pipe_red.h"
#include "icon_zerom_pipe_black.h"
#include "icon_zerom_disk_1k.h"
#include "icon_zerom_disk_4k.h"
#include "icon_zerom_disk_16k.h"
#include "icon_zerom_disk_64k.h"
#include "icon_zerom_wireless_grid.h"
#include "icon_zerom_backpack.h"
#include "icon_zerom_wand.h"
#include "icon_zerom_wand_stone.h"
#include "block_status.h"

#define LOG(fmt, ...) sceClibPrintf("[PipezMod] " fmt "\n", ##__VA_ARGS__)

// the compiler turns array loops into memset/memcpy calls; mods link without libc (-nostdlib)
extern "C" void *memset(void *d, int c, size_t n) { return sceClibMemset(d, c, n); }
extern "C" void *memcpy(void *d, const void *src, size_t n) { return sceClibMemcpy(d, src, n); }

using namespace zitems;

#include "zerom_blocks.h"
static const int PIPE_ID = ZM_BLOCK_PIPEZ;
static const int BUCKET_ID = 325, WATER_BUCKET_ID = 326;
// The item extractor follows item and universal pipes. Other resources use the channel graph.
enum Variant {
    V_PIPE = 0, V_EXTRACT = 1, V_RF = pipez::RF, V_FLUID = pipez::FLUID, V_GAS = pipez::GAS,
    V_UNIVERSAL = pipez::UNIVERSAL, V_FILTER = 6, V_SINK = pipez::SINK, V_CONTROLLER = 8,
    V_CABLE = 9, V_GRID = 10, V_IMPORTER = 11, V_EXPORTER = 12, V_DRIVE = 13, V_WAYTOP = 14, V_WAYSTONE = 15   // the sprite of 14 is the Sink basin
};
static const int VARIANTS[] = {
    V_PIPE, V_EXTRACT, V_RF, V_FLUID, V_GAS, V_UNIVERSAL, V_FILTER, V_SINK,
    V_CONTROLLER, V_CABLE, V_GRID, V_IMPORTER, V_EXPORTER, V_DRIVE, V_WAYSTONE
};
static const int IO_DELAY = 8, IO_ITEMS = 8;   // importer / exporter: ticks between runs, items per run
static const int GRID_REFRESH = 4;             // ticks between two grid view refreshes (it ticks every tick
                                               // while open, to read the right stick)
static const int NUM_VARIANTS = sizeof(VARIANTS) / sizeof(VARIANTS[0]);
static const int EXTRACT_DELAY = 8;      // ticks between two extractions
static const int MAX_PIPES = 256;        // pipes searched per network walk
static const int MAX_DESTS = 32;

// string ids ("ZP" + n)
enum : uint32_t {
    STR_BLOCK = 0x5A500001, STR_BLOCK_DESC, STR_PIPE, STR_PIPE_DESC, STR_EXTRACT, STR_EXTRACT_DESC,
    STR_CONTROLLER, STR_CONTROLLER_DESC, STR_CABLE, STR_CABLE_DESC, STR_GRID, STR_GRID_DESC, STR_IMPORTER,
    STR_IMPORTER_DESC, STR_EXPORTER, STR_EXPORTER_DESC, STR_DRIVE, STR_DRIVE_DESC,
    STR_DISK_1K, STR_DISK_4K, STR_DISK_16K, STR_DISK_64K, STR_DISK_DESC, STR_WIRELESS, STR_WIRELESS_DESC,
    STR_RF, STR_RF_DESC, STR_FLUID, STR_FLUID_DESC, STR_GAS, STR_GAS_DESC, STR_UNIVERSAL, STR_UNIVERSAL_DESC, STR_FILTER, STR_FILTER_DESC,
    STR_SINK, STR_SINK_DESC, STR_WAYSTONE, STR_WAYSTONE_DESC,
    STR_BACKPACK, STR_BACKPACK_DESC, STR_WAND, STR_WAND_DESC, STR_STONE_WAND, STR_STONE_WAND_DESC
};

// ---- v1.84 addresses ----
static const uint32_t FN_CLAY_CTOR = 0x8141E998;           // StainedHardenedClayBlock::StainedHardenedClayBlock(this)
static const uint32_t CLAY_SIZE = 0xCC;
static const uint32_t CLAY_VTABLE_START = 0x81D5AC64;      // 145 slots
static const int BLOCK_VTABLE_SLOTS = 145;
static const int SLOT_TICK = 60;                           // (this, Level*, const BlockPos&, BlockState*, Random*)
static const int SLOT_NEIGHBOR_CHANGED = 63;               // (this, BlockState*, Level*, const BlockPos&, Block*, const BlockPos&)
static const int SLOT_ON_PLACE = 66;                       // (this, Level*, const BlockPos&, BlockState*)
static const int SLOT_ON_REMOVE = 67;                      // (this, Level*, const BlockPos&, BlockState*)
static const int SLOT_USE = 85;                            // (this, Level*, const BlockPos&, BlockState*, shared_ptr<Player>*,
                                                           //  hand, Direction*, float x, y, z, bool soundOnly) -> bool
static const int SLOT_STATE_TO_DATA = 9;                   // convertBlockStateToLegacyData(this, state)
static const int SLOT_SET_DESCRIPTION_ID = 0x1AC / 4;      // (this, nameId, descId)
static const int SLOT_GET_STATE_DEFINITION = 0x228 / 4;    // -> +0x14 BlockState** states, +0x18 count
static const int SLOT_STATE_GET_BLOCK = 0xB8 / 4;          // BlockState -> Block*
static const uint32_t FN_BLOCK_SET_ICON_NAME = 0x810615B6; // (this, const wstring&)
static const uint32_t FN_BLOCK_SET_DESTROY_TIME = 0x8105F9C8;
static const uint32_t FN_BLOCK_SET_EXPLODEABLE = 0x8105F782;
static const uint32_t FN_REGISTER_BLOCK = 0x8106216A;      // (int id, const wstring& name, Block*)
static const uint32_t BLOCK_REGISTRY = 0x81DB83D0;         // registry* (data); vtable +0x1C getId(block)
static const uint32_t STATE_TABLE = 0x81DB83D4;            // BlockState** (data): [key + 1], key = id << 4 | data
static const uint32_t FN_MULTIBLOCKITEM_CTOR = 0x812EED6A; // (this, Block*, Block*, nameFn, descFn), 0x84 bytes
static const uint32_t MULTIBLOCKITEM_SIZE = 0x84;
static const uint32_t MBI_NAME_FN = 0x7C, MBI_DESC_FN = 0x80;
static const uint32_t FN_REGISTER_BLOCK_ITEM = 0x812248AC; // (Block*, Item*)
static const uint32_t FN_VANILLA_NAME_MAPPER = 0x81224B4E, FN_VANILLA_DESC_MAPPER = 0x81224B5E;
static const uint32_t FN_BLOCKPOS_CTOR = 0x8105D7FC;       // (this, x, y, z)
static const uint32_t FN_LEVEL_GET_BLOCK_STATE = 0x8126A50A; // (Level*, const BlockPos&) -> BlockState*
static const int SLOT_LEVEL_ADD_TICK = 0x104 / 4;          // addToTickNextTick(this, const BlockPos&, Block*, int delay)
static const uint32_t LEVEL_IS_CLIENT = 0x170;             // bool
static const uint32_t FN_GET_CONTAINER_AT = 0x812464B8;    // (shared_ptr<Container>* out, Level*, double x, y, z)
static const uint32_t FN_HOPPER_ADD_ITEM = 0x81245290;     // (not_null_ptr<ItemInstance>* out, Container* src,
                                                           //  Container* dst, not_null_ptr<ItemInstance>* item, Direction*)
static const uint32_t FN_FURNACE_CAN_PLACE = 0x811FF178, BE_LEVEL = 0x10, BE_POS = 0x14;   // (FurnaceBlockEntity*, slot, shared_ptr<ItemInstance>*)
static const uint32_t DIRECTIONS = 0x81DBDDC8;             // Direction*[6] (data): down up north south west east
static const uint32_t FN_ITEMINSTANCE_COPY = 0x8120E2F0;   // (not_null_ptr* out, ItemInstance*)
static const uint32_t FN_ITEMINSTANCE_CTOR = 0x8120DB44;  // (this, Item*, count, aux), 0x48 bytes
static const uint32_t II_COUNT = 0x08, II_ITEM = 0x10;
static const int ITEM_GET_MAX_STACK = 10;                  // Item vtable: getMaxStackSize (Item +0x10)

template <class F> static inline F vslot(void *obj, int slot) { return reinterpret_cast<F>((*static_cast<void ***>(obj))[slot]); }

struct BlockPos { int x, y, z; };
struct SharedPtr { void *ptr; void *ctrl; uint32_t pad[2]; };   // boost::shared_ptr / not_null_ptr (+ room)

static void *pipeBlock = nullptr, *pipeItem = nullptr;
static bool ownTextures = false;   // our icons got cells in the blocks atlas
static void **pipeVtable = nullptr;
static void *origSlots[5];   // terracotta's tick / neighborChanged / onPlace / use / onRemove

static const int DX[6] = {0, 0, 0, 0, -1, 1}, DY[6] = {-1, 1, 0, 0, 0, 0}, DZ[6] = {0, 0, -1, 1, 0, 0};
static inline int opposite(int d) { return d ^ 1; }
static inline int iabs(int v) { return v < 0 ? -v : v; }

// ---- shared_ptr plumbing (the game's control block: +4 uses, +8 weak; vtable 0 dispose, 1 destroy) ----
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

// ---- level access ----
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
// data value of our block at x y z, -1 if something else is there
static int ourDataAt(void *level, int x, int y, int z)
{
    void *st = stateAt(level, x, y, z);
    if (!st || vslot<void *(*)(void *)>(st, SLOT_STATE_GET_BLOCK)(st) != pipeBlock)
        return -1;
    return vslot<int (*)(void *, void *)>(pipeBlock, SLOT_STATE_TO_DATA)(pipeBlock, st);
}
static bool isItemPipe(int d)
{
    return d == V_PIPE || d == V_EXTRACT || d == V_FILTER || d == V_UNIVERSAL;
}
static bool isPipeAt(void *level, int x, int y, int z, int *dataOut = nullptr)
{
    int d = ourDataAt(level, x, y, z);
    if (dataOut)
        *dataOut = d;
    return isItemPipe(d);
}
static bool isNetAt(void *level, int x, int y, int z) { return pipez::storageBlock(ourDataAt(level, x, y, z)); }
static int blockIdAt(void *level, int x, int y, int z)
{
    void *st = stateAt(level, x, y, z);
    return st ? wsids::localState(field<int>(st, 8)) >> 4 : -1;   // BlockState +8: id << 4 | data
}
static void scheduleTick(void *level, const BlockPos &pos, int delay)
{
    vslot<void (*)(void *, const BlockPos *, void *, int)>(level, SLOT_LEVEL_ADD_TICK)(level, &pos, pipeBlock, delay);
}
static SharedPtr containerAtAny(void *level, int x, int y, int z)
{
    SharedPtr c = {nullptr, nullptr, {0, 0}};
    auto read = [level](int a, int b, int d) { void *st = stateAt(level, a, b, d); return st ? wsids::localState(field<int>(st, 8)) : 0; };
    bigMachine::heart(read, x, y, z);      // every block of a Coke Oven or reactor is a way in and out
    gameFn<void (*)(SharedPtr *, void *, double, double, double)>(FN_GET_CONTAINER_AT)(&c, level, x + 0.5, y + 0.5, z + 0.5);
    return c;
}
// a container that isn't one of our blocks (pipes, importers etc. never treat a Disk Drive as a chest)
static SharedPtr containerAt(void *level, int x, int y, int z)
{
    if (ourDataAt(level, x, y, z) >= 0)
        return {nullptr, nullptr, {0, 0}};
    return containerAtAny(level, x, y, z);
}
static void *direction(int d) { return static_cast<void **>(gameData(DIRECTIONS))[d]; }

static const char *rttiName(void *obj)
{
    void **vt = *static_cast<void ***>(obj);
    const char *n = reinterpret_cast<const char *const *>(vt[-1])[1];
    while (*n >= '0' && *n <= '9')
        n++;
    return n;
}
static bool nameHas(const char *s, const char *sub)
{
    for (; *s; s++) {
        const char *a = s, *b = sub;
        while (*a && *b && *a == *b)
            a++, b++;
        if (!*b)
            return true;
    }
    return false;
}

static const uint32_t FN_GET_CHUNK_SOURCE = 0x81279536;  // Level::getChunkSource
static const int CS_HAS_CHUNK = 9, CS_CREATE = 16;       // ChunkSource vtable: hasChunk(x, z), create(x, z) (loads)

static bool networkTime(void *level, uint32_t &tick)
{
    // LevelData::getGameTime, shared with Mekanism. Independent of the sun clock.
    void *data = field<void *>(level, 0x158);
    if (!data)
        return false;
    tick = (uint32_t)vslot<int64_t (*)(void *)>(data, 0x34 / 4)(data);
    return true;
}
static void *chunkSource(void *level) { return gameFn<void *(*)(void *)>(FN_GET_CHUNK_SOURCE)(level); }
static bool hasChunk(void *source, int cx, int cz)
{
    return vslot<bool (*)(void *, int, int)>(source, CS_HAS_CHUNK)(source, cx, cz);
}

static const int MAX_NODES = 256, MAX_STORES = 64, MAX_TYPES = 512;
#include "layout_endpoints.inc"

// ---- the network ----
struct Net {
    int nPipes, nDests;
    BlockPos pipes[MAX_PIPES];
    Dest dests[MAX_DESTS];
};
static Net net;   // only used on the server thread, one walk at a time

static bool inList(const BlockPos *list, int n, int x, int y, int z)
{
    for (int i = 0; i < n; i++)
        if (list[i].x == x && list[i].y == y && list[i].z == z)
            return true;
    return false;
}
static bool visited(int n, int x, int y, int z) { return inList(net.pipes, n, x, y, z); }

typedef int (*RuleFn)(void *,int,int,int,int);
// Server interactions only. Keep the optional journal out of transfer ticks.
static void storageLesson(void *level, int event)
{
    if (zm && zm->apiVersion >= 9) {
        auto report = reinterpret_cast<WorkshopStorageEventFn>(zm->getService(WORKSHOP_STORAGE_SERVICE));
        if (report) report(level, event);
    }
}
static RuleFn ruleService()
{
    return zm && zm->apiVersion >= 9 ? reinterpret_cast<RuleFn>(zm->getService("zerom.pipefaces.v1")) : nullptr;
}
static int pullMask(void *level,const BlockPos &p,int variant)
{
    RuleFn rule = ruleService();
    int saved = rule ? rule(level,p.x,p.y,p.z,-1) : -1;
    if (saved >= 0) return saved;
    return variant == V_EXTRACT || variant == V_FILTER ? 63 : 0;
}

#include "network_cache.inc"
#include "pull.inc"

// round-robin position per extracting pipe (small table, forgotten on reload: harmless)
struct RR { int x, y, z, next; };
static RR rr[64];
static int &rrFor(int x, int y, int z)
{
    unsigned h = ((unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^ (unsigned)z * 83492791u) & 63;
    for (int i = 0; i < 64; i++) {
        RR &e = rr[(h + i) & 63];
        if ((e.x == x && e.y == y && e.z == z) || (!e.x && !e.y && !e.z && !e.next)) {
            e.x = x, e.y = y, e.z = z;
            return e.next;
        }
    }
    return rr[h].next;
}

#include "item_transfer.inc"

// Server-only developer fixtures. Multiple tests can run in one world.
// Compare the borrowed level pointer only, never read through a saved one.
struct TestSite {
    void *level;
    uint32_t generation;
    int x, y, z;

    void remember(void *current, int a, int b, int c)
    {
        checkWorld();
        *this = {current,observedWorld,a,b,c};
    }
    bool here(void *current) const
    {
        return current && level == current && generation == observedWorld;
    }
};
static TestSite transferTest, workshopTest;
static int extract(void *level, int x, int y, int z, bool filtered, int sources)
{
    Samples samples = {};
    int upgrades = 0;
    if (filtered) {
        SharedPtr config = containerAtAny(level, x, y, z);
        for (int i = 0; config.ptr && i < 9; ++i) {
            SharedPtr it = {};
            vslot<void (*)(SharedPtr *, void *, unsigned)>(config.ptr, C_GET_ITEM)(&it, config.ptr, i);
            if (!isEmptyStack(it)) {
                void *item = field<void *>(it.ptr, II_ITEM);
                int aux = field<int>(it.ptr, 0x1C);
                if (i == 8 && !aux && item == itemById(pipez::SPEED_UPGRADE_ID))
                    upgrades = field<int>(it.ptr, II_COUNT);
                else {
                    samples.item[samples.count] = item;
                    samples.aux[samples.count++] = aux;
                }
            }
            release(it);
        }
        release(config);
        if (!samples.count)
            return 0;
    }
    walk(level, x, y, z, sources);
    if (!net.nDests)
        return 0;
    const int limit = pipez::batch(upgrades);
    int &next = rrFor(x, y, z);
    int moved = 0;
    for (int d = 0; d < 6 && moved < limit; d++) {
        if (!(sources & (1<<d))) continue;
        int sx = x + DX[d], sy = y + DY[d], sz = z + DZ[d];
        if (isPipeAt(level, sx, sy, sz))
            continue;
        SharedPtr src = containerAt(level, sx, sy, sz);
        if (src.ptr) {
            int size = (int)vslot<unsigned (*)(void *)>(src.ptr, C_GET_SIZE)(src.ptr);
            int first = 0, last = size - 1;
            if (nameHas(rttiName(src.ptr), "Furnace"))
                first = last = 2;   // furnaces: the result only, never the input or the fuel
            while (moved < limit && size > 0 && moveOne(level, src.ptr, first, last, next, filtered ? &samples : nullptr))
                moved++;
        }
        release(src);
    }
    if (moved && workshopTest.here(level) && x == workshopTest.x+6 && y == workshopTest.y && z == workshopTest.z)
        LOG("workshop extraction %d of %d",moved,limit);
    return moved;
}

// ---- storage network: the controller, cables and the containers touching them ----
struct StorageNet {
    int nNodes, nStores, controllers;
    BlockPos ctrl;   // the first controller the walk found (valid when controllers > 0)
    BlockPos nodes[MAX_NODES];
    Store stores[MAX_STORES];
};
static StorageNet snet;   // server thread only
struct Totals { int stores, slots, used, items, types, disks, diskUsed, diskCap; };
struct TypeCount { void *item; int aux, count; };
static TypeCount types[MAX_TYPES];

// ---- storage disks: items whose NBT holds a list of kinds (Refined Storage-like) ----
// The disk's tag (ItemInstance +0x14, CompoundTag*) gets an IntArrayTag "zd" = [kinds, (itemId, aux, count) *
// kinds]. The game saves and copies the tag with the item, so a disk keeps its contents in a drive, a chest,
// the inventory or on the ground. Disks in Disk Drives on the network are storage: read on every network
// operation (server thread), written back after a change; the drive's setChanged makes the chunk save it.
static const uint32_t FN_TAG_GET = 0x81102C98;        // Tag* CompoundTag::get(this, const wstring&), null if absent
static const uint32_t FN_TAG_PUT = 0x81102E58;        // CompoundTag::__put(this, const wstring&, Tag*): owns it, replaces
static const uint32_t FN_COMPOUND_CTOR = 0x81102BE0;  // CompoundTag, 0x30 bytes
static const uint32_t FN_INTARRAY_CTOR = 0x81251830;  // IntArrayTag(), 0xC bytes {vtable, int *data, unsigned length}
static const uint32_t INTARRAY_VT = 0x81D26D24;       // IntArrayTag vtable address point
static const uint32_t FN_NEW_ARRAY = 0x81B06B94;      // operator new[] (ARM import stub): the tag frees data with delete[]
static const uint32_t FN_II_SET_TAG = 0x81212F32;     // ItemInstance::setTag(this, CompoundTag*): deletes the old, owns the new
static const uint32_t II_TAG = 0x14;
static const int DISK_ID = 1020;                      // 1020..1023: 1k, 4k, 16k, 64k (1000-1011: other mods)
// A disk fills up by item count. 512 kinds is what the Grid can list, and
// 6 KB of NBT, well below the 32 KB an item may send (DataOutputStream::writeNbt).
static const int DISK_TIERS = 4, DISK_MAX_KINDS = MAX_TYPES, MAX_DISKS = 64;
static const int DISK_CAPACITY[DISK_TIERS] = {1000, 4000, 16000, 64000};
static void *diskItems[DISK_TIERS];

struct DiskData { int n, total; int id[DISK_MAX_KINDS], aux[DISK_MAX_KINDS], count[DISK_MAX_KINDS]; };
struct DiskRef { int x, y, z, slot, tier; };
static DiskRef disks[MAX_DISKS];
static int nDisks;   // disks found by the last storageWalk

static SharedPtr containerAtAny(void *level, int x, int y, int z);
static int appendAscii(char16_t *buf, int len, int cap, const char *text);

static int diskTier(void *item)
{
    for (int t = 0; item && t < DISK_TIERS; t++)
        if (item == diskItems[t])
            return t;
    return -1;
}

#include "disk.inc"

// the disk ItemInstance of a DiskRef (the real one in the drive, not a copy)
struct DiskAccess { SharedPtr c, it; };
static bool diskOpen(void *level, const DiskRef &r, DiskAccess &a)
{
    a.c = containerAtAny(level, r.x, r.y, r.z);
    a.it = {nullptr, nullptr, {0, 0}};
    if (!a.c.ptr)
        return false;
    vslot<void (*)(SharedPtr *, void *, unsigned)>(a.c.ptr, C_GET_ITEM)(&a.it, a.c.ptr, (unsigned)r.slot);
    return !isEmptyStack(a.it) && diskTier(field<void *>(a.it.ptr, II_ITEM)) == r.tier;
}
static void diskClose(DiskAccess &a, bool changed)
{
    if (changed && a.c.ptr)
        vslot<void (*)(void *)>(a.c.ptr, C_SET_CHANGED)(a.c.ptr);
    release(a.it);
    release(a.c);
}

// tooltip: "345 / 1,000 items, 12 kinds" (Item vtable slot 31 appendHoverText on a copy of the vtable)
static const int ITEM_APPEND_HOVER = 31;   // (this, not_null_ptr<ItemInstance>*, shared_ptr<Player>*, vector<HtmlString>*, bool)
static const uint32_t FN_HTMLSTRING_CTOR = 0x8120C024;   // (out, const wstring&, eMinecraftColour, bool italics, bool, bool)
static const uint32_t FN_HTML_PUSH_BACK = 0x819B7024;    // vector<HtmlString>::push_back(vector*, const HtmlString&)
static const int HTMLSTRING_SIZE = 0x28;                 // wstring text at +0
static void **diskVtable = nullptr;
static void *origAppendHover = nullptr;

static void fmtThousands(char (&out)[16], int v)   // 64000 -> "64,000"
{
    char tmp[12]; // signed 32-bit decimal including sign and terminator
    int n = sceClibSnprintf(tmp, sizeof tmp, "%d", v);
    if (n <= 0 || n >= (int)sizeof tmp) {
        out[0] = 0;
        return;
    }
    unsigned o = 0;
    for (int i = 0; i < n && o + 1 < sizeof out; i++) {
        out[o++] = tmp[i];
        if (tmp[i] != '-' && i < n - 1 && (n - 1 - i) % 3 == 0 && o + 1 < sizeof out)
            out[o++] = ',';
    }
    out[o] = 0;
}

static void addTooltipLine(void *lines, const char *line)
{
    char16_t w[100];
    appendAscii(w, 0, 100, line);
    GameString text(w);
    alignas(8) unsigned char html[HTMLSTRING_SIZE];
    sceClibMemset(html, 0, sizeof html);
    gameFn<void (*)(void *, GameWString *, int, bool, int, int)>(FN_HTMLSTRING_CTOR)(html, &text.s, 0, false, 0, 0);
    gameFn<void (*)(void *, void *)>(FN_HTML_PUSH_BACK)(lines, html);
    gameFn<void (*)(void *)>(FN_WSTRING_DTOR)(html);   // the HtmlString's own text
}

static void diskAppendHover(void *self, void **iiRef, void *player, void *lines, bool advanced)
{
    reinterpret_cast<void (*)(void *, void **, void *, void *, bool)>(origAppendHover)(self, iiRef, player, lines, advanced);
    void *ii = iiRef ? iiRef[0] : nullptr;
    int tier = ii ? diskTier(field<void *>(ii, II_ITEM)) : -1;
    if (tier < 0 || !lines)
        return;
    int kinds, total;
    char line[80], used[16], cap[16];
    if (!diskSummary(ii, kinds, total)) {
        sceClibSnprintf(line, sizeof line, "Unreadable contents");
    } else {
        fmtThousands(used, total);
        fmtThousands(cap, DISK_CAPACITY[tier]);
        sceClibSnprintf(line, sizeof line, "%s / %s items, %d kinds", used, cap, kinds);
    }
    addTooltipLine(lines, line);
}

// one vtable copy for the four disk items, slot 31 ours (after a PluginReload the items already use it)
static void diskInstallHover()
{
    if (!diskItems[0])
        return;
    origAppendHover = itemVtable()[ITEM_APPEND_HOVER];
    void **vt = *static_cast<void ***>(diskItems[0]);
    if (vt == itemVtable()) {
        vt = copyVtable(itemVtable(), ITEM_VTABLE_SLOTS);
        if (!vt)
            return;
    }
    diskVtable = vt;
    diskVtable[ITEM_APPEND_HOVER] = reinterpret_cast<void *>(diskAppendHover);
    for (int t = 0; t < DISK_TIERS; t++)
        if (diskItems[t])
            *static_cast<void ***>(diskItems[t]) = diskVtable;
}

// the disks in the drive at x y z (called by storageWalk)
struct DriveViewPos { bool open; int x, y, z; };
static DriveViewPos openDrive;   // set by the drive screen (declared before it)
static void collectDisks(void *level, int x, int y, int z)
{
    if (openDrive.open && openDrive.x == x && openDrive.y == y && openDrive.z == z)
        return;   // its screen is open: the player is moving disks around

    SharedPtr c = containerAtAny(level, x, y, z);
    if (c.ptr) {
        int size = (int)vslot<unsigned (*)(void *)>(c.ptr, C_GET_SIZE)(c.ptr);
        for (int i = 0; i < size && nDisks < MAX_DISKS; i++) {
            SharedPtr it = {nullptr, nullptr, {0, 0}};
            vslot<void (*)(SharedPtr *, void *, unsigned)>(c.ptr, C_GET_ITEM)(&it, c.ptr, (unsigned)i);
            int tier = isEmptyStack(it) ? -1 : diskTier(field<void *>(it.ptr, II_ITEM));
            if (tier >= 0)
                disks[nDisks++] = {x, y, z, i, tier};
            release(it);
        }
    }
    release(c);
}

#include "storage.inc"

// chat line to a player (ClientboundChatPacket type 0 = plain text)
static void tellW(void *player, const char16_t *text)
{
    GameString str(text);
    vslot<void (*)(void *, int, int *, unsigned, GameWString *, unsigned)>(player, 2)(player, 0, nullptr, 0, &str.s, 1);
}
static int appendAscii(char16_t *buf, int len, int cap, const char *text)
{
    while (*text && len < cap - 1)
        buf[len++] = (char16_t)(unsigned char)*text++;
    buf[len] = 0;
    return len;
}
static void tell(void *player, const char *text)
{
    char16_t buf[160];
    appendAscii(buf, 0, 160, text);
    tellW(player, buf);
}

// the item's display name (ItemInstance::getHoverName), appended to buf
static const uint32_t FN_GET_HOVER_NAME = 0x812137D8;   // (wstring* out, ItemInstance*)
static int stackName(char16_t *buf, int len, int cap, void *stack)
{
    GameWString name;
    gameFn<void (*)(GameWString *, void *)>(FN_GET_HOVER_NAME)(&name, stack);
    unsigned size = name.raw[5], capacity = name.raw[6];   // +0x14 size, +0x18 capacity; text inline at +4 if capacity < 8
    const char16_t *text = capacity < 8 ? reinterpret_cast<const char16_t *>(&name.raw[1])
                                        : reinterpret_cast<const char16_t *>(name.raw[1]);
    for (unsigned i = 0; i < size && len < cap - 1; i++)
        buf[len++] = text[i];
    buf[len] = 0;
    gameFn<void (*)(GameWString *)>(FN_WSTRING_DTOR)(&name);
    return len;
}
static int appendItemName(char16_t *buf, int len, int cap, void *item, int aux)
{
    // a real shared ItemInstance (the copy function allocates one from item/count/aux; the stack object
    // is only read: getHoverName may need shared_from_this)
    alignas(8) unsigned char ii[0x48];
    sceClibMemset(ii, 0, sizeof ii);
    gameFn<void *(*)(void *, void *, int, int)>(FN_ITEMINSTANCE_CTOR)(ii, item, 1, aux);
    SharedPtr st = {nullptr, nullptr, {0, 0}};
    gameFn<void (*)(SharedPtr *, void *)>(FN_ITEMINSTANCE_COPY)(&st, ii);
    if (!st.ptr) {
        release(st);
        return appendAscii(buf, len, cap, "?");
    }
    int end = stackName(buf,len,cap,st.ptr);
    release(st);
    return end;
}

static void describeResources(void *level, void *player)
{
    if (!zm || zm->apiVersion < 9 || !zm->getService || snet.controllers != 1) return;
    auto query = reinterpret_cast<WorkshopResourceFn>(zm->getService(WORKSHOP_RESOURCES_SERVICE));
    WorkshopResources r = {};
    if (!query || !query(level,snet.ctrl.x,snet.ctrl.y,snet.ctrl.z,&r)) return;
    char msg[100];
    sceClibSnprintf(msg,sizeof msg,"Power %d FE   Water %d/%d mB",r.energyFE,r.water,r.waterCapacity);
    LOG("%s (%d fluid tanks)",msg,r.fluidTanks);
    if (player) tell(player,msg);
    sceClibSnprintf(msg,sizeof msg,"Gas  %d mB each   H2 %d   O2 %d   Ethylene %d",
                    r.gasCapacity,r.hydrogen,r.oxygen,r.ethylene);
    LOG("%s (%d chemical tanks)",msg,r.gasTanks);
    if (player) tell(player,msg);
}
static void describeNetwork(void *level, void *player)
{
    char line[160];
    Totals t;
    int nTypes;
    storageTotals(level, t, nTypes);
    sceClibSnprintf(line, sizeof line, "Storage: %d container%s, %d/%d slots used, %d items, %d kinds", t.stores,
                    t.stores == 1 ? "" : "s", t.used, t.slots, t.items, t.types);
    LOG("%s (%d network blocks, %d controllers)", line, snet.nNodes, snet.controllers);
    if (player)
        tell(player, line);
    if (t.disks) {
        sceClibSnprintf(line, sizeof line, "%d Storage Disk%s: %d / %d items used", t.disks, t.disks == 1 ? "" : "s",
                        t.diskUsed, t.diskCap);
        LOG("%s", line);
        if (player)
            tell(player, line);
    }
    if (snet.controllers > 1 && player)
        tell(player, "More than one Storage Controller on this network: remove the extra ones.");
    // the biggest kinds, by id (names need the client's strings)
    for (int shown = 0; shown < 3 && nTypes > 0; shown++) {
        int best = 0;
        for (int k = 1; k < nTypes; k++)
            if (types[k].count > types[best].count)
                best = k;
        if (types[best].count <= 0)
            break;
        sceClibSnprintf(line, sizeof line, "  %d x ", types[best].count);
        char16_t w[96];
        int n = appendItemName(w, appendAscii(w, 0, 96, line), 96, types[best].item, types[best].aux);
        char ascii[96];
        for (int i = 0; i <= n; i++)
            ascii[i] = w[i] < 128 ? (char)w[i] : '?';
        LOG("%s (id %d:%d)", ascii, itemIdOf(types[best].item), types[best].aux);
        if (player)
            tellW(player, w);
        types[best].count = -types[best].count;   // shown
    }
    describeResources(level,player);
}

#include "returns.inc"
#include "grid.inc"

static void *makeViewContainer(const char16_t *title, int size, void **ctrlOut);
static void *openMenuOf(void *player);
static const int P_CLOSE_CONTAINER = 385;    // ServerPlayer::closeContainer(this)
#include "backpack.inc"

// a SimpleContainer with our vtable copy and a shared_ptr control block
// like the game's own {vtable, uses, weak, pointer}; we hold one use (release it when done)
static void *origSetChanged = nullptr, *origStopOpen = nullptr;
static void gridSetChanged(void *self);
static void gridStopOpen(void *self, void *player);
static bool viewStillValid(void *self, void *player)
{
    if (!bag.container || self != bag.container)
        return gridStillValid(self, player);
    return reinterpret_cast<bool (*)(void *, void *)>(origStillValid)(self, player) && bagStillValid();
}
static void *makeViewContainer(const char16_t *title, int size, void **ctrlOut)
{
    void *c = gameNew(SIMPLECONTAINER_SIZE);
    if (!c)
        return nullptr;
    sceClibMemset(c, 0, SIMPLECONTAINER_SIZE);
    {
        GameString t(title);
        gameFn<void *(*)(void *, uint32_t, GameWString *, bool, int)>(FN_SIMPLECONTAINER_CTOR)(c, 0, &t.s, true, size);
    }
    // our copy of its vtable (with the area before the address point: virtual base offsets, RTTI)
    void **vt = *static_cast<void ***>(c);
    if (vt != gridVtableFrom) {
        void **copy = static_cast<void **>(gameNew((32 + SC_SLOTS) * sizeof(void *)));
        if (!copy)
            return nullptr;
        sceClibMemcpy(copy, vt - 32, (32 + SC_SLOTS) * sizeof(void *));
        gridVtable = copy + 32;
        gridVtableFrom = vt;
        origSetChanged = vt[C_SET_CHANGED];
        origStillValid = vt[C_STILL_VALID];
        origStopOpen = vt[C_STOP_OPEN];
        gridVtable[C_SET_CHANGED] = reinterpret_cast<void *>(gridSetChanged);
        gridVtable[C_STILL_VALID] = reinterpret_cast<void *>(viewStillValid);
        gridVtable[C_STOP_OPEN] = reinterpret_cast<void *>(gridStopOpen);
    }
    *static_cast<void ***>(c) = gridVtable;
    void **ctrl = static_cast<void **>(gameNew(0x10));
    if (!ctrl)
        return nullptr;
    ctrl[0] = gameText(REFCOUNT_SIMPLECONTAINER_VT);
    reinterpret_cast<int *>(ctrl)[1] = 1;
    reinterpret_cast<int *>(ctrl)[2] = 1;
    ctrl[3] = c;
    *ctrlOut = ctrl;
    return c;
}

// ---- Disk Drive screen: a 9-slot view of the drive's block entity, titled "Disk Drive" ----
// Every change is mirrored into the block entity (copies, with the disks' NBT); anything that isn't a
// Storage Disk goes back into the player's inventory. While the screen is open the network leaves that
// drive's disks alone (collectDisks skips it), so the view and the block entity can't get out of step.
struct DriveView { void *container, *ctrl; bool open, busy, filter, seenDisk; void *player; int x, y, z; };
static DriveView dview;

// The server changes slots inside the player's click, while ServerPlayer +0x988 ("changing quantity only") is
// set, so the client isn't told and still shows its own guess. On the next tick we send every slot of the
// menu again with ServerPlayer::slotChanged(player, menu, slot, shared_ptr<ItemInstance>*).
static const uint32_t FN_SLOT_CHANGED = 0x81852A84;
static const uint32_t CHEST_MENU_VT = 0x81CFF4A4;   // ChestMenu vtable (address point): the menu of a SimpleContainer

static void *openMenuOf(void *player)
{
    // Server container click handler, EU 1.84 at 0x8185F806.
    void *m = player ? field<void *>(player, 0x628) : nullptr;
    return m && *static_cast<void **>(m) == gameText(CHEST_MENU_VT) ? m : nullptr;
}

static void resyncView(void *player)
{
    void *view = grid.open && grid.player == player ? grid.container :
                 dview.open && dview.player == player ? dview.container :
                 bag.open && bag.player == player ? bag.container : nullptr;
    void *menu = view ? openMenuOf(player) : nullptr;
    if (!menu || field<void *>(menu, 0xD4) != view)   // ChestMenu's container
        return;
    void *inv = field<void *>(player, 0x60C);
    int own = view == grid.container ? GRID_SLOTS : view == bag.container ? BAG_SLOTS : DRIVE_SLOTS;
    for (int i = 0; i < own + 36; i++) {   // the view, inventory 9-35, then the hotbar (inventory 0-8)
        void *c = i < own ? view : inv;
        int k = i < own ? i : i < own + 27 ? i - own + 9 : i - own - 27;
        SharedPtr it = {nullptr, nullptr, {0, 0}};
        vslot<void (*)(SharedPtr *, void *, unsigned)>(c, C_GET_ITEM)(&it, c, (unsigned)k);
        gameFn<void (*)(void *, void *, int, SharedPtr *)>(FN_SLOT_CHANGED)(player, menu, i, &it);
        release(it);
    }
}

static void driveViewDrop()
{
    if (!dview.container)
        return;
    SharedPtr sp = {dview.container, dview.ctrl, {0, 0}};
    dview.container = dview.ctrl = nullptr;
    dview.open = false;
    openDrive.open = false;
    release(sp);
}

// copy of a whole ItemInstance (keeps its tag) into slot i of container c
static void putCopy(void *c, int i, void *ii)
{
    SharedPtr cp = {nullptr, nullptr, {0, 0}};
    gameFn<void (*)(SharedPtr *, void *)>(FN_ITEMINSTANCE_COPY)(&cp, ii);
    if (cp.ptr)
        vslot<void (*)(void *, unsigned, SharedPtr *)>(c, C_SET_ITEM)(c, (unsigned)i, &cp);
    release(cp);
}
static void clearSlot(void *c, int i)
{
    SharedPtr old = {nullptr, nullptr, {0, 0}};
    vslot<void (*)(SharedPtr *, void *, unsigned)>(c, C_REMOVE_NO_UPDATE)(&old, c, (unsigned)i);
    release(old);
}

static void driveApply()
{
    void *level = levelOfPlayer(dview.player);
    int data = level ? ourDataAt(level, dview.x, dview.y, dview.z) : -2;
    SharedPtr be = data == (dview.filter ? V_FILTER : V_DRIVE) ? containerAtAny(level, dview.x, dview.y, dview.z) : SharedPtr{nullptr, nullptr, {0, 0}};
    if (!be.ptr) {
        release(be);
        return;
    }
    bool hadDisk = dview.seenDisk;
    dview.busy = true;
    for (int i = 0; i < DRIVE_SLOTS; i++) {
        SharedPtr it = {nullptr, nullptr, {0, 0}};
        vslot<void (*)(SharedPtr *, void *, unsigned)>(dview.container, C_GET_ITEM)(&it, dview.container, (unsigned)i);
        bool empty = isEmptyStack(it);
        if (!dview.filter && !empty && diskTier(field<void *>(it.ptr, II_ITEM)) < 0) {   // not a disk: back to the player
            SharedPtr back = {nullptr, nullptr, {0, 0}};
            vslot<void (*)(SharedPtr *, void *, unsigned)>(dview.container, C_REMOVE_NO_UPDATE)(&back, dview.container, (unsigned)i);
            returnLater(dview.player, back);
            empty = true;
            tell(dview.player, "Only Storage Disks fit in a Disk Drive.");
        } else if (!dview.filter && !empty) dview.seenDisk = true;
        if (empty)
            clearSlot(be.ptr, i);
        else
            putCopy(be.ptr, i, it.ptr);
        release(it);
    }
    dview.busy = false;
    vslot<void (*)(void *)>(be.ptr, C_SET_CHANGED)(be.ptr);
    release(be);
    // A quick transfer can go straight into the drive between journal scans.
    if (!hadDisk && dview.seenDisk) storageLesson(level, WORKSHOP_LOADED_DRIVE);
}

static void driveOpen(void *level, void *player, int x, int y, int z)
{
    SharedPtr be = containerAtAny(level, x, y, z);
    if (!be.ptr) {
        release(be);
        LOG("disk drive at %d %d %d has no block entity", x, y, z);
        tell(player, "This Disk Drive has no storage: break and place it again.");
        return;
    }
    driveViewDrop();
    void *ctrl = nullptr;
    dview.filter = ourDataAt(level, x, y, z) == V_FILTER;
    void *c = makeViewContainer(dview.filter ? u"Samples | 9: Speed" : u"Disk Drive", DRIVE_SLOTS, &ctrl);
    if (!c) {
        release(be);
        return;
    }
    dview.container = c, dview.ctrl = ctrl, dview.player = player;
    dview.x = x, dview.y = y, dview.z = z;
    dview.busy = true;
    dview.seenDisk = false;
    for (int i = 0; i < DRIVE_SLOTS; i++) {
        SharedPtr it = {nullptr, nullptr, {0, 0}};
        vslot<void (*)(SharedPtr *, void *, unsigned)>(be.ptr, C_GET_ITEM)(&it, be.ptr, (unsigned)i);
        if (!isEmptyStack(it)) {
            putCopy(c, i, it.ptr);
            if (!dview.filter && diskTier(field<void *>(it.ptr, II_ITEM)) >= 0) dview.seenDisk = true;
        }
        release(it);
    }
    dview.busy = false;
    release(be);
    dview.open = true;
    openDrive = {true, x, y, z};
    SharedPtr sp = {c, ctrl, {0, 0}};
    bool ok = vslot<bool (*)(void *, SharedPtr *)>(player, P_OPEN_CONTAINER)(player, &sp);
    LOG("disk drive screen at %d %d %d (%s)", x, y, z, ok ? "ok" : "refused");
    if (!ok)
        driveViewDrop();
    else
        storageLesson(level, dview.filter ? int(V_FILTER) : dview.seenDisk ? int(WORKSHOP_LOADED_DRIVE) : int(V_DRIVE));
}

static void gridSetChanged(void *self)
{
    reinterpret_cast<void (*)(void *)>(origSetChanged)(self);
    if (self == grid.container && grid.open && !grid.busy)
        gridApplyChange();
    else if (self == dview.container && dview.open && !dview.busy)
        driveApply();
    else if (self == bag.container && bag.open && !bag.busy)
        bagChanged();
}

static void gridStopOpen(void *self, void *player)
{
    reinterpret_cast<void (*)(void *, void *)>(origStopOpen)(self, player);
    if (self == bag.container && bag.open)
        bagClosed();
    if (self == grid.container) {
        grid.open = false;   // our reference is dropped at the next open or grid tick
        flushReturns(grid.player);   // the last click is over
    }
    if (self == dview.container && dview.open) {
        driveApply();
        driveViewDrop();     // the menu still holds its own reference
        flushReturns(dview.player);
    }
}

static void gridDrop()
{
    if (!grid.container)
        return;
    SharedPtr sp = {grid.container, grid.ctrl, {0, 0}};
    grid.container = nullptr;
    grid.ctrl = nullptr;
    grid.open = false;
    release(sp);   // the menu may still hold it; the last reference deletes it
}

static void gridOpen(void *level, void *player, int x, int y, int z, int hand = -1, bool findHeld = false)
{
    storageWalk(level, x, y, z);
    if (!snet.controllers) {
        tell(player, "This Storage Grid is not connected to a Storage Controller.");
        return;
    }
    gridDrop();
    void *ctrl = nullptr;
    grid.query[0] = 0;
    grid.horizontal = false;
    grid.sort = 0;
    if (hand >= 0) {
        SharedPtr held = {};
        vslot<void (*)(SharedPtr *, void *, int)>(player,P_GET_ITEM_IN_HAND)(&held,player,hand);
        if (!isEmptyStack(held) && (findHeld ||
            (field<void *>(held.ptr,II_ITEM) == itemById(339) && field<void *>(held.ptr,II_TAG))))
            stackName(grid.query,0,40,held.ptr);
        release(held);
    }
    if (findHeld && !grid.query[0]) {
        tell(player,"Hold an item to search for it.");
        return;
    }
    void *c = makeViewContainer(grid.query[0] ? grid.query : u"Storage Grid", GRID_SLOTS, &ctrl);
    if (!c)
        return;
    grid.container = c;
    grid.ctrl = ctrl;
    grid.player = player;
    grid.level = level;
    grid.x = x, grid.y = y, grid.z = z;
    for (int i = 0; i < GRID_SLOTS; i++)
        grid.viewItem[i] = nullptr, grid.viewAux[i] = 0, grid.viewCount[i] = 0;
    grid.row = 0, grid.ticks = 0, grid.held = 0;
    grid.lastDir = 0;
    grid.warned = false;
    grid.wireless = false;
    gridRefresh();
    if (grid.rows > 6)
        tell(player, zm->apiVersion >= 8 ? "Storage Grid: more than 53 kinds, scroll with the right stick"
                                         : "Storage Grid: more than 53 kinds (scrolling needs ZeroM v29)");
    grid.open = true;
    SharedPtr sp = {c, ctrl, {0, 0}};
    bool ok = vslot<bool (*)(void *, SharedPtr *)>(player, P_OPEN_CONTAINER)(player, &sp);
    LOG("grid opened at %d %d %d (%s)", x, y, z, ok ? "ok" : "refused");
    if (!ok)
        gridDrop();
    else {
        if (hand >= 0) storageLesson(level, WORKSHOP_GRID_OPENED);
        if (!guardGridSlots(openMenuOf(player)))
            LOG("grid: native slot guard unavailable, returning tagged deposits");
        scheduleTick(level, makePos(x, y, z), 1);
    }
}

// ---- Wireless Grid (item 1030) ----
// Use it on a Storage Controller to link it (controller position + dimension in its NBT, IntArrayTag "zw").
// Used anywhere, in any dimension, it opens the network's grid screen: the controller's level comes from
// MinecraftServer::getLevel(dim), the chunks around the controller are loaded if they aren't, and the
// item's own inventoryTick runs the screen (the controller's chunk may not tick with nobody near it).
static const int WIRELESS_ID = 1030;   // (1024 holds a stale pointer in the game's item table: avoid)
static const int ENDER_PEARL_ID = 368;
static const int ENTITY_X = 0x118, ENTITY_YAW = 0x148, ENTITY_DIM = 0x248;   // doubles x y z; int dimension (-1 nether, 0, 1 end)
static const int ITEM_TEST_USE = 7, ITEM_USE = 8, ITEM_INVENTORY_TICK = 25;
static const uint32_t SERVER_INSTANCE = 0x81DABBB0;      // MinecraftServer* (data)
static const uint32_t FN_SERVER_GET_LEVEL = 0x81807E84;  // (server, dim) -> ServerLevel*: 0, -1 nether, 1 end
static const int WIRELESS_CHUNKS = 3;                    // chunks around the controller kept loaded (7 x 7)
static void *wirelessItem = nullptr;
static void **wirelessVtable = nullptr;

static bool wirelessRead(void *ii, int &x, int &y, int &z, int &dim)
{
    void *tag = ii ? field<void *>(ii, II_TAG) : nullptr;
    if (!tag)
        return false;
    GameString key(u"zw");
    void *t = gameFn<void *(*)(void *, GameWString *)>(FN_TAG_GET)(tag, &key.s);
    if (!t || *static_cast<void **>(t) != gameText(INTARRAY_VT) || field<unsigned>(t, 8) < 4)
        return false;
    const int *a = field<int *>(t, 4);
    x = a[0], y = a[1], z = a[2], dim = a[3];
    return true;
}

static void wirelessWrite(void *ii, int x, int y, int z, int dim)
{
    int *a = static_cast<int *>(gameFn<void *(*)(size_t)>(FN_NEW_ARRAY, false)(4 * sizeof(int)));
    void *t = gameNew(0xC);
    if (!a || !t)
        return;
    gameFn<void *(*)(void *)>(FN_INTARRAY_CTOR)(t);
    a[0] = x, a[1] = y, a[2] = z, a[3] = dim;
    field<int *>(t, 4) = a;
    field<unsigned>(t, 8) = 4;
    if (!field<void *>(ii, II_TAG)) {
        void *tag = gameNew(0x30);
        if (!tag)
            return;
        gameFn<void *(*)(void *)>(FN_COMPOUND_CTOR)(tag);
        gameFn<void (*)(void *, void *)>(FN_II_SET_TAG)(ii, tag);
    }
    GameString key(u"zw");
    gameFn<void (*)(void *, GameWString *, void *)>(FN_TAG_PUT)(field<void *>(ii, II_TAG), &key.s, t);
}

static void *levelOfDim(int dim)
{
    void *server = *static_cast<void **>(gameData(SERVER_INSTANCE));
    if (!server || dim < -1 || dim > 1)
        return nullptr;
    return gameFn<void *(*)(void *, int)>(FN_SERVER_GET_LEVEL)(server, dim);
}

// load the chunks around x z that aren't loaded (the network has to be there to be read)
static int loadAround(void *level, int x, int z, int radius = WIRELESS_CHUNKS)
{
    void *cs = gameFn<void *(*)(void *)>(FN_GET_CHUNK_SOURCE)(level);
    if (!cs)
        return 0;
    int loaded = 0;
    for (int cz = (z >> 4) - radius; cz <= (z >> 4) + radius; cz++)
        for (int cx = (x >> 4) - radius; cx <= (x >> 4) + radius; cx++)
            if (!vslot<bool (*)(void *, int, int)>(cs, CS_HAS_CHUNK)(cs, cx, cz)) {
                vslot<void *(*)(void *, int, int)>(cs, CS_CREATE)(cs, cx, cz);
                loaded++;
            }
    return loaded;
}

// holding a Wireless Grid while using a controller: link it (called from pipeUse on the server)
static void *wandItem, *stoneWandItem;
static bool wirelessLink(void *level, void *player, int hand, int x, int y, int z)
{
    if (!player)
        return false;
    SharedPtr held = {nullptr, nullptr, {0, 0}};
    vslot<void (*)(SharedPtr *, void *, int)>(player, P_GET_ITEM_IN_HAND)(&held, player, hand);
    void *item = isEmptyStack(held) ? nullptr : field<void *>(held.ptr, II_ITEM);
    bool ours = item && (item == wirelessItem || item == wandItem);
    if (ours) {
        wirelessWrite(held.ptr, x, y, z, field<int>(player, ENTITY_DIM));
        char msg[96];
        sceClibSnprintf(msg, sizeof msg, "%s linked to the Storage Controller at %d %d %d.",
                        item == wandItem ? "Builder's Wand" : "Wireless Grid", x, y, z);
        tell(player, msg);
        LOG("wireless grid linked to %d %d %d", x, y, z);
    }
    release(held);
    return ours;
}

static bool wirelessTestUse() { return true; }   // (lets the game offer "Use" for it)

// Item::use(InteractionResultHolder* out {int result; shared_ptr<ItemInstance>}, this, Level*, shared_ptr<Player>*, hand)
static void *origItemUse = nullptr;
static void wirelessUse(int *out, void *self, void *level, void **player, int hand)
{
    reinterpret_cast<void (*)(int *, void *, void *, void **, int)>(origItemUse)(out, self, level, player, hand);
    out[0] = 0;   // SUCCESS (the arm swings)
    if (!level || field<bool>(level, LEVEL_IS_CLIENT) || !player || !*player)
        return;
    void *p = *player, *ii = reinterpret_cast<void *>(out[1]);
    int x, y, z, dim;
    if (!wirelessRead(ii, x, y, z, dim)) {
        tell(p, "This Wireless Grid isn't linked: use it on a Storage Controller.");
        return;
    }
    void *net = levelOfDim(dim);
    if (!net) {
        tell(p, "Wireless Grid: its Storage Controller's dimension isn't loaded.");
        return;
    }
    int n = loadAround(net, x, z);
    if (ourDataAt(net, x, y, z) != V_CONTROLLER) {
        char msg[112];
        sceClibSnprintf(msg, sizeof msg, "Wireless Grid: there is no Storage Controller at %d %d %d any more.", x, y, z);
        tell(p, msg);
        return;
    }
    LOG("wireless grid: network at %d %d %d dim %d (%d chunks loaded)", x, y, z, dim, n);
    gridOpen(net, p, x, y, z);
    if (grid.open && grid.container && grid.player == p && grid.level == net &&
        grid.x == x && grid.y == y && grid.z == z) {
        grid.wireless = true;
        grid.wirelessIi = ii;
        storageLesson(level, WORKSHOP_REMOTE_OPENED);
    }
}

// Item::inventoryTick(this, shared_ptr<ItemInstance>*, Level*, shared_ptr<Entity>*, int slot, bool selected):
// runs the open wireless screen every tick (only for the Wireless Grid that opened it)
static void wirelessInventoryTick(void *self, void **iiRef, void *level, void **entity, int slot, bool selected)
{
    if (!level || field<bool>(level, LEVEL_IS_CLIENT) || !grid.container || !grid.wireless || !iiRef ||
        iiRef[0] != grid.wirelessIi || !entity || *entity != grid.player)
        return;
    if (!grid.open) {
        gridDrop();
        return;
    }
    if (++grid.ticks % GRID_REFRESH == 0) {
        loadAround(grid.level, grid.x, grid.z);
        if (ourDataAt(grid.level, grid.x, grid.y, grid.z) != V_CONTROLLER) {
            tell(grid.player, "Wireless Grid: its Storage Controller is gone.");
            vslot<void (*)(void *)>(grid.player, P_CLOSE_CONTAINER)(grid.player);
            gridDrop();
            return;
        }
        gridRefresh();
    }
    flushReturns(grid.player);
    gridPollStick();
}

static void wirelessHover(void *self, void **iiRef, void *player, void *lines, bool advanced)
{
    reinterpret_cast<void (*)(void *, void **, void *, void *, bool)>(origAppendHover)(self, iiRef, player, lines, advanced);
    int x, y, z, dim;
    char line[96];
    if (iiRef && iiRef[0] && wirelessRead(iiRef[0], x, y, z, dim))
        sceClibSnprintf(line, sizeof line, "Linked: Storage Controller at %d %d %d (%s)", x, y, z,
                        dim == -1 ? "Nether" : dim == 1 ? "End" : "Overworld");
    else
        sceClibSnprintf(line, sizeof line, "Not linked: use it on a Storage Controller");
    addTooltipLine(lines, line);
}

static void createWireless()
{
    void *it = itemById(WIRELESS_ID);
    if (it && field<uint32_t>(it, ITEM_DESC_ID) != STR_WIRELESS) {
        LOG("item id %d is taken by another mod: no Wireless Grid", WIRELESS_ID);
        return;
    }
    if (!it) {
        it = newItem();
        if (!it)
            return;
        field<int>(it, ITEM_MAX_STACK) = 1;
        setIconName(it, u"zerom_wireless_grid");
        field<uint32_t>(it, ITEM_DESC_ID) = STR_WIRELESS;
        field<uint32_t>(it, ITEM_USE_DESC_ID) = STR_WIRELESS_DESC;
        if (!registerItem(WIRELESS_ID, u"zerom_wireless_grid", it))
            LOG("wireless grid: registerItem didn't take");
        it = itemById(WIRELESS_ID);
        if (!it)
            return;
    }
    wirelessItem = it;
    void **base = itemVtable();
    origItemUse = base[ITEM_USE];
    origAppendHover = base[ITEM_APPEND_HOVER];
    void **vt = *static_cast<void ***>(it);
    if (vt == base) {   // first load: our own copy (after a PluginReload the item still has it)
        vt = copyVtable(base, ITEM_VTABLE_SLOTS);
        if (!vt)
            return;
        *static_cast<void ***>(it) = vt;
    }
    wirelessVtable = vt;
    vt[ITEM_TEST_USE] = reinterpret_cast<void *>(wirelessTestUse);
    vt[ITEM_USE] = reinterpret_cast<void *>(wirelessUse);
    vt[ITEM_APPEND_HOVER] = reinterpret_cast<void *>(wirelessHover);
    vt[ITEM_INVENTORY_TICK] = reinterpret_cast<void *>(wirelessInventoryTick);
    LOG("wireless grid: %08X", (unsigned)(uintptr_t)it);
}

static void **backpackVtable;
static void backpackUse(int *out, void *self, void *level, void **player, int hand)
{
    reinterpret_cast<void (*)(int *, void *, void *, void **, int)>(itemVtable()[ITEM_USE])(out, self, level, player, hand);
    out[0] = 0;   // SUCCESS (the arm swings)
    if (level && !field<bool>(level, LEVEL_IS_CLIENT) && player && *player)
        bagOpen(*player, reinterpret_cast<void *>(out[1]));
}
static void backpackHover(void *self, void **iiRef, void *player, void *lines, bool advanced)
{
    reinterpret_cast<void (*)(void *, void **, void *, void *, bool)>(itemVtable()[ITEM_APPEND_HOVER])(self, iiRef, player, lines, advanced);
    char line[48];
    sceClibSnprintf(line, sizeof line, "%d of %d slots used", bagUsed(iiRef ? iiRef[0] : nullptr), BAG_SLOTS);
    if (lines)
        addTooltipLine(lines, line);
}
static void createBackpack()
{
    void *it = itemById(BACKPACK_ID);
    if (it && field<uint32_t>(it, ITEM_DESC_ID) != STR_BACKPACK) {
        LOG("item id %d is taken by another mod: no Backpack", BACKPACK_ID);
        return;
    }
    if (!it) {
        it = newItem();
        if (!it)
            return;
        field<int>(it, ITEM_MAX_STACK) = 1;
        setIconName(it, u"zerom_backpack");
        field<uint32_t>(it, ITEM_DESC_ID) = STR_BACKPACK;
        field<uint32_t>(it, ITEM_USE_DESC_ID) = STR_BACKPACK_DESC;
        if (!registerItem(BACKPACK_ID, u"zerom_backpack", it))
            LOG("backpack: registerItem didn't take");
        it = itemById(BACKPACK_ID);
        if (!it)
            return;
    }
    void **vt = *static_cast<void ***>(it);
    if (vt == itemVtable()) {
        vt = copyVtable(itemVtable(), ITEM_VTABLE_SLOTS);
        if (!vt)
            return;
        *static_cast<void ***>(it) = vt;
    }
    backpackItem = it;
    backpackVtable = vt;
    vt[ITEM_TEST_USE] = reinterpret_cast<void *>(wirelessTestUse);
    vt[ITEM_USE] = reinterpret_cast<void *>(backpackUse);
    vt[ITEM_APPEND_HOVER] = reinterpret_cast<void *>(backpackHover);
}
static void backpackUninstall()
{
    if (backpackVtable)
        backpackVtable[ITEM_TEST_USE] = itemVtable()[ITEM_TEST_USE],
        backpackVtable[ITEM_USE] = itemVtable()[ITEM_USE],
        backpackVtable[ITEM_APPEND_HOVER] = itemVtable()[ITEM_APPEND_HOVER];
    void **slots = static_cast<void **>(gameText(GRID_SLOT_VT));
    void **copies[] = {bagSlotMethods, bagLockMethods};
    for (void **copy : copies)
        if (copy)
            copy[SLOT_MAY_PLACE] = slots[SLOT_MAY_PLACE], copy[SLOT_MAY_PICKUP] = slots[SLOT_MAY_PICKUP];
    if (bag.container && gridVtableFrom)
        *static_cast<void ***>(bag.container) = gridVtableFrom;
    bag.open = false;
}

static void wirelessUninstall()
{
    if (!wirelessVtable)
        return;
    void **base = itemVtable();
    wirelessVtable[ITEM_TEST_USE] = base[ITEM_TEST_USE];
    wirelessVtable[ITEM_USE] = base[ITEM_USE];
    wirelessVtable[ITEM_APPEND_HOVER] = base[ITEM_APPEND_HOVER];
    wirelessVtable[ITEM_INVENTORY_TICK] = base[ITEM_INVENTORY_TICK];
}

// ---- block behaviour (vtable slots) ----
static int dataOfState(void *state) { return vslot<int (*)(void *, void *)>(pipeBlock, SLOT_STATE_TO_DATA)(pipeBlock, state); }

static bool ticks(int data) { return data == V_EXTRACT || data == V_FILTER || isIo(data); }

static void waySettle(void *level, const BlockPos &p, int data);
#include "worktime.inc"
static void pipeTick(void *self, void *level, const BlockPos *pos, void *state, void *random)
{
    if (!level || field<bool>(level, LEVEL_IS_CLIENT))
        return;
    int data = dataOfState(state);
    if (data == V_WAYSTONE || data == V_WAYTOP) {
        waySettle(level,*pos,data);
        return;
    }
    int mask = data <= V_FILTER && isPipeAt(level,pos->x,pos->y,pos->z) ? pullMask(level,*pos,data) : 0;
    if (ticks(data) || mask) {
        for (int d = 0; d < 6; ++d) {
            void *adjacent = stateAt(level,pos->x+DX[d],pos->y+DY[d],pos->z+DZ[d]);
            if (adjacent && pipez::stopSignal(wsids::localState(field<int>(adjacent,8)))) {
                scheduleTick(level,*pos,isIo(data) ? IO_DELAY : EXTRACT_DELAY);
                return;
            }
        }
    }
    switch (data) {
    case V_PIPE:
    case V_UNIVERSAL:
    case V_EXTRACT:
    case V_FILTER:
        if (!mask) break;
        {
            WorkTimer timer(WORK_PULL);
            extract(level, pos->x, pos->y, pos->z, data == V_FILTER,mask);
        }
        scheduleTick(level, *pos, EXTRACT_DELAY);
        break;
    case V_IMPORTER:
        {
            WorkTimer timer(WORK_IMPORT);
            importRun(level, pos->x, pos->y, pos->z);
        }
        scheduleTick(level, *pos, IO_DELAY);
        break;
    case V_EXPORTER:
        {
            WorkTimer timer(WORK_EXPORT);
            exportRun(level, pos->x, pos->y, pos->z);
        }
        scheduleTick(level, *pos, IO_DELAY);
        break;
    case V_GRID:
    case V_CONTROLLER:
        if (grid.container && !grid.wireless && pos->x == grid.x && pos->y == grid.y && pos->z == grid.z) {
            if (grid.open) {
                flushReturns(grid.player);
                gridPollStick();
                if (++grid.ticks % GRID_REFRESH == 0)
                    gridRefresh();
                scheduleTick(level, *pos, 1);
            } else {
                gridDrop();
            }
        }
        break;
    }
}

typedef bool (*UseFn)(void *, void *, const BlockPos *, void *, void **, int, void *, float, float, float, bool);

// ---- Disk Drive (data 13): a block with a real block entity ----
// The game gives a block a block entity when Block +0x4A (is-entity flag) is set: LevelChunk::internalSetBlock
// then does dynamic_cast<EntityBlock*>(block) and calls its newBlockEntity(level, data) (EntityBlock vtable
// slot 2). Our block is a terracotta block, so: flag on, and a hook on the game's __dynamic_cast answers that
// one cast with a stand-in EntityBlock whose newBlockEntity makes a dispenser block entity (9 slots, saved
// and loaded by the game with the chunk) for data 13 and nothing for every other data value (null is fine:
// Level::setBlockEntity ignores it). use / onRemove call the dispenser's own (they don't use `this`).
// Flag and hook must always go together (a failed cast there would crash): onUnload clears the flag before
// ZeroM releases the hook.
static const uint32_t FN_DYNAMIC_CAST = 0x81969EDE;         // __dynamic_cast(ptr, srcType, dstType, hint)
static const uint32_t TI_ENTITY_BLOCK = 0x81CF3AE0;         // typeinfo for EntityBlock
static const uint32_t FN_DISPENSER_NEW_BE = 0x81144744;     // (shared_ptr<BlockEntity>* out, this, Level*, int data)
static const uint32_t FN_DISPENSER_ON_REMOVE = 0x81144E2C;  // (this, Level*, const BlockPos&, BlockState*)
static const int BLOCK_IS_ENTITY = 0x4A;                    // byte
static const int LEVEL_GET_BLOCK_ENTITY = 2;                // Level vtable: (shared_ptr<BlockEntity>* out, this, const BlockPos&)

static void *dynCastRef = nullptr;
static void *fakeEntityBlockVt[5];                          // offset-to-top, typeinfo, dtor, dtor, newBlockEntity
static struct { void **vptr; } fakeEntityBlock;
static int drivesCreated = 0;

static void fakeDtor(void *) {}
static void driveNewBlockEntity(SharedPtr *out, void *, void *level, int data)
{
    out->ptr = nullptr, out->ctrl = nullptr;
    if (data != V_DRIVE && data != V_FILTER)
        return;
    gameFn<void (*)(SharedPtr *, void *, void *, int)>(FN_DISPENSER_NEW_BE)(out, nullptr, level, data);
    if (drivesCreated++ < 3)
        LOG("disk drive block entity %08X", (unsigned)(uintptr_t)out->ptr);
}

static void *dynCastHook(const void *ptr, const void *src, const void *dst, int hint)
{
    if (ptr && ptr == pipeBlock && dst == gameText(TI_ENTITY_BLOCK))
        return &fakeEntityBlock;
    return ZEROM_NEXT(dynCastHook, dynCastRef, ptr, src, dst, hint);
}

static void driveInstall()
{
    if (!pipeBlock || !pipeVtable || zm->apiVersion < 8 || !zm->onUnload) {
        LOG("Disk Drive needs ZeroM v29 (mod API v8)");
        return;
    }
    if (!dynCastRef)
        dynCastRef = zm->hookGameFunction(FN_DYNAMIC_CAST, reinterpret_cast<const void *>(dynCastHook));
    if (!dynCastRef)
        return;
    fakeEntityBlockVt[0] = reinterpret_cast<void *>(static_cast<char *>(pipeBlock) - reinterpret_cast<char *>(&fakeEntityBlock));
    fakeEntityBlockVt[1] = pipeVtable[-1];   // the block's typeinfo (a cast back to Block* lands on the block)
    fakeEntityBlockVt[2] = reinterpret_cast<void *>(fakeDtor);
    fakeEntityBlockVt[3] = reinterpret_cast<void *>(fakeDtor);
    fakeEntityBlockVt[4] = reinterpret_cast<void *>(driveNewBlockEntity);
    fakeEntityBlock.vptr = &fakeEntityBlockVt[2];
    field<uint8_t>(pipeBlock, BLOCK_IS_ENTITY) = 1;
    LOG("Disk Drive ready (block entity flag on)");
}

static void driveUninstall(void *)
{
    if (pipeBlock)
        field<uint8_t>(pipeBlock, BLOCK_IS_ENTITY) = 0;
}

static void driveOpen(void *level, void *player, int x, int y, int z);
static bool driveUse(void *self, void *level, const BlockPos *pos, void *state, void **player, int hand, void *dir,
                     float hx, float hy, float hz, bool soundOnly)
{
    if (soundOnly)
        return false;
    if (!level || field<bool>(level, LEVEL_IS_CLIENT))
        return true;
    if (player && *player)
        driveOpen(level, *player, pos->x, pos->y, pos->z);
    return true;
}

static void wayRemoved(void *level, const BlockPos &p, int data);
// every data value: the dispenser's onRemove drops the contents of a dispenser block entity (only drives
// have one) and removes it; for pipes it just does Block::onRemove
static void pipeOnRemove(void *self, void *level, const BlockPos *pos, void *state)
{
    if (level && !field<bool>(level,LEVEL_IS_CLIENT)) {
        layoutChanged(level,pos);
        if (RuleFn rule = ruleService())
            rule(level,pos->x,pos->y,pos->z,dataOfState(state) == V_CONTROLLER ? -3 : -2);
        wayRemoved(level,*pos,dataOfState(state));
    }
    if (field<uint8_t>(self, BLOCK_IS_ENTITY))
        gameFn<void (*)(void *, void *, const BlockPos *, void *)>(FN_DISPENSER_ON_REMOVE)(self, level, pos, state);
    else
        reinterpret_cast<void (*)(void *, void *, const BlockPos *, void *)>(origSlots[4])(self, level, pos, state);
}

static void pipeOnPlace(void *self, void *level, const BlockPos *pos, void *state)
{
    bool server = level && !field<bool>(level, LEVEL_IS_CLIENT);
    if (server)
        layoutChanged(level,pos);
    reinterpret_cast<void (*)(void *, void *, const BlockPos *, void *)>(origSlots[2])(self, level, pos, state);
    if (server) {
        int data = dataOfState(state);
        if (data == V_WAYSTONE || data == V_WAYTOP) {
            scheduleTick(level,*pos,1);   // not inside the item's own placement
            return;
        }
        storageLesson(level, data);
        if (ticks(data) || (isPipeAt(level,pos->x,pos->y,pos->z) && pullMask(level,*pos,data)))
            scheduleTick(level, *pos, EXTRACT_DELAY);
    }
}

// also (re)starts an extracting pipe whose scheduled tick got lost (e.g. the mod was reloaded)
static void pipeNeighborChanged(void *self, void *state, void *level, const BlockPos *pos, void *other, const BlockPos *from)
{
    if (level && !field<bool>(level, LEVEL_IS_CLIENT))
        layoutChanged(level,pos,from);
    reinterpret_cast<void (*)(void *, void *, void *, const BlockPos *, void *, const BlockPos *)>(origSlots[1])(
        self, state, level, pos, other, from);
    if (level && !field<bool>(level, LEVEL_IS_CLIENT) && (ticks(dataOfState(state)) ||
        (isPipeAt(level,pos->x,pos->y,pos->z) && pullMask(level,*pos,dataOfState(state)))))
        scheduleTick(level, *pos, EXTRACT_DELAY);
}

static int apiInsert(void *, int, int, int);

// A crafting table under a wired Grid enables repeat crafting. Leave the sample
// in the player's hand and reserve a separate empty slot before taking inputs.
static bool gridCraft(void *level, void *player, const BlockPos &pos, int hand)
{
    if (blockIdAt(level,pos.x,pos.y-1,pos.z) != 58)
        return false;
    SharedPtr held = {};
    vslot<void (*)(SharedPtr *, void *, int)>(player, P_GET_ITEM_IN_HAND)(&held,player,hand);
    int sample = isEmptyStack(held) ? 0 : itemIdOf(field<void *>(held.ptr, II_ITEM));
    const auto *pattern = sample ? pipez::pattern(sample,auxOfStack(held.ptr)) : nullptr;
    release(held);
    if (sample == 280 && templateAt(level,pos.x,pos.y-2,pos.z)) {
        SharedPtr tray = containerAt(level,pos.x,pos.y-2,pos.z);
        pipez::Ingredient cells[9] = {};
        if (tray.ptr && containerSize(tray.ptr) == 9)
            for (int i = 0; i < 9; ++i) {
                void *item;
                int aux, n;
                readSlot(tray.ptr,i,item,aux,n);
                if (item) cells[i] = {itemIdOf(item),1,aux};
            }
        release(tray);
        pattern = pipez::matchGrid(cells);
        if (!pattern) {
            tell(player,"Unknown 3x3 pattern in the dropper.");
            return true;
        }
    }
    if (!pattern)
        return false;
    storageWalk(level,pos.x,pos.y,pos.z);
    if (snet.controllers != 1) {
        tell(player, "Crafting requires one connected Storage Controller.");
        return true;
    }
    void *inv = field<void *>(player,0x60C);
    if (!inv)
        return true;
    int slot = 0;
    for (; slot < 36; ++slot) {
        void *it;
        int aux, n;
        readSlot(inv,slot,it,aux,n);
        if (!it) break;
    }
    if (slot == 36) {
        tell(player, "Free one inventory slot to craft.");
        return true;
    }
    Totals totals;
    int kinds;
    storageTotals(level,totals,kinds);
    using pipez::Ingredient;
    auto result = pipez::craft(*pattern, [&](Ingredient in) {
        void *item = itemById(in.id);
        for (int i = 0; item && i < kinds; ++i)
            if (types[i].item == item && types[i].aux == in.aux)
                return types[i].count;
        return 0;
    }, [&](Ingredient in) {
        return storageExtract(level,itemById(in.id),in.aux,in.count);
    }, [&](Ingredient in, int n) {
        int rest = n - apiInsert(level,in.id,in.aux,n);
        return !rest || !giveBack(player,itemById(in.id),in.aux,rest);
    }, [&](Ingredient out) {
        void *it;
        int aux, n;
        setSlot(inv,slot,itemById(out.id),out.aux,out.count);
        readSlot(inv,slot,it,aux,n);
        return it == itemById(out.id) && aux == out.aux && n == out.count;
    });
    if (result == pipez::CRAFTED) {
        storageLesson(level, WORKSHOP_GRID_CRAFTED);
        char message[80];
        sceClibSnprintf(message,sizeof message,"Crafted %d from storage.",pattern->result.count);
        tell(player,message);
    } else if (result == pipez::REFUND_FAILED) {
        tell(player,"Craft failed. Some ingredients could not be returned.");
    } else {
        tell(player,"Craft requires matching plain ingredients in storage.");
    }
    LOG("grid craft %d:%d x%d status %d",pattern->result.id,pattern->result.aux,pattern->result.count,result);
    return true;
}

// using the Storage Controller: network summary in chat (server side; the client just says "handled")
#include "pipe_menu.inc"
#include "sink.inc"
#include "waystones.inc"
static bool pipeUse(void *self, void *level, const BlockPos *pos, void *state, void **player, int hand, void *dir,
                    float hx, float hy, float hz, bool soundOnly)
{
    int data = dataOfState(state);
    if (player && *player && (data==V_PIPE || data==V_EXTRACT || data==V_UNIVERSAL || data==V_FILTER) &&
        configurePipe(level,*pos,data,*player,hand)) return true;
    if (data == V_WAYSTONE || data == V_WAYTOP) {
        if (soundOnly) return false;
        if (level && !field<bool>(level, LEVEL_IS_CLIENT) && player && *player)
            wayOpen(level,makePos(pos->x,data == V_WAYTOP ? pos->y-1 : pos->y,pos->z),*player);
        return true;
    }
    if (data == V_DRIVE || data == V_FILTER)
        return driveUse(self, level, pos, state, player, hand, dir, hx, hy, hz, soundOnly);
    if (data == V_SINK && !soundOnly && level && player && *player && useSink(level, *player, hand))
        return true;
    if (data != V_CONTROLLER && data != V_GRID) {
        // Existing worlds can rediscover a placed cable or I/O block by
        // using it. Preserve the block's normal use result and placement.
        if (!soundOnly && level && player && *player && !field<bool>(level, LEVEL_IS_CLIENT))
            storageLesson(level, data);
        return reinterpret_cast<UseFn>(origSlots[3])(self, level, pos, state, player, hand, dir, hx, hy, hz, soundOnly);
    }
    if (soundOnly)
        return false;
    if (!level || field<bool>(level, LEVEL_IS_CLIENT))
        return true;
    if (data == V_GRID) {
        if (player && *player && !gridCraft(level,*player,*pos,hand))
            gridOpen(level, *player, pos->x, pos->y, pos->z, hand);
        return true;
    }
    if (player && wirelessLink(level, *player, hand, pos->x, pos->y, pos->z))
        return true;
    storageWalk(level, pos->x, pos->y, pos->z);
    describeNetwork(level, player ? *player : nullptr);
    storageLesson(level, V_CONTROLLER);
    return true;
}

#include "pipe_render.inc"
// Block +0x3C, set by the game for stairs, slabs and farmland: light a cell from
// its neighbours. This id blocks light, so a pipe or Waystone that stands between
// two machines would otherwise be drawn almost black.
static const unsigned BLOCK_NEIGHBOR_LIGHT = 0x3C;
static bool ownLight;
static void installSlots()
{
    if (!pipeVtable)
        return;
    if (worldRenderRef) {
        ownLight = field<bool>(pipeBlock,BLOCK_NEIGHBOR_LIGHT);
        field<bool>(pipeBlock,BLOCK_NEIGHBOR_LIGHT) = true;
        pipeVtable[46]=reinterpret_cast<void *>(pipeShape);
        pipeVtable[56]=reinterpret_cast<void *>(pipeSolid);
    }
    pipeVtable[SLOT_DROP_AUX] = reinterpret_cast<void *>(wayDropAux);
    pipeVtable[SLOT_SILK_ITEM] = reinterpret_cast<void *>(waySilkItem);
    if (ownTextures) {
        void **base = reinterpret_cast<void **>(gameText(CLAY_VTABLE_START)) + 2;
        originalTexture = reinterpret_cast<TextureFn>(base[SLOT_FACE_TEXTURE]);
        pipeVtable[SLOT_FACE_TEXTURE] = reinterpret_cast<void *>(pipeTexture);
    }
    pipeVtable[SLOT_TICK] = reinterpret_cast<void *>(pipeTick);
    pipeVtable[SLOT_NEIGHBOR_CHANGED] = reinterpret_cast<void *>(pipeNeighborChanged);
    pipeVtable[SLOT_ON_PLACE] = reinterpret_cast<void *>(pipeOnPlace);
    pipeVtable[SLOT_USE] = reinterpret_cast<void *>(pipeUse);
    pipeVtable[SLOT_ON_REMOVE] = reinterpret_cast<void *>(pipeOnRemove);
}
static void restoreSlots()
{
    if (!pipeVtable)
        return;
    void **base=reinterpret_cast<void **>(gameText(CLAY_VTABLE_START))+2;
    if (worldRenderRef) field<bool>(pipeBlock,BLOCK_NEIGHBOR_LIGHT) = ownLight;
    pipeVtable[46]=base[46];
    pipeVtable[56]=base[56];
    pipeVtable[SLOT_FACE_TEXTURE] = base[SLOT_FACE_TEXTURE];
    pipeVtable[SLOT_DROP_AUX] = base[SLOT_DROP_AUX];
    pipeVtable[SLOT_SILK_ITEM] = base[SLOT_SILK_ITEM];
    pipeVtable[SLOT_TICK] = origSlots[0];
    pipeVtable[SLOT_NEIGHBOR_CHANGED] = origSlots[1];
    pipeVtable[SLOT_ON_PLACE] = origSlots[2];
    pipeVtable[SLOT_USE] = origSlots[3];
    pipeVtable[SLOT_ON_REMOVE] = origSlots[4];
}

// item names per aux value (MultiBlockItem calls these with a not_null_ptr<ItemInstance>*)
static int auxOf(void **sp) { return (sp && *sp) ? field<int>(*sp, 0x1C) : 0; }
static uint32_t nameMapper(void **sp)
{
    switch (auxOf(sp)) {
    case V_FILTER: return STR_FILTER;
    case V_SINK: return STR_SINK;
    case V_EXTRACT: return STR_EXTRACT;
    case V_RF: return STR_RF;
    case V_FLUID: return STR_FLUID;
    case V_GAS: return STR_GAS;
    case V_UNIVERSAL: return STR_UNIVERSAL;
    case V_CONTROLLER: return STR_CONTROLLER;
    case V_CABLE: return STR_CABLE;
    case V_GRID: return STR_GRID;
    case V_IMPORTER: return STR_IMPORTER;
    case V_EXPORTER: return STR_EXPORTER;
    case V_DRIVE: return STR_DRIVE;
    case V_WAYSTONE: return STR_WAYSTONE;
    default: return STR_PIPE;
    }
}
static uint32_t descMapper(void **sp)
{
    switch (auxOf(sp)) {
    case V_FILTER: return STR_FILTER_DESC;
    case V_SINK: return STR_SINK_DESC;
    case V_EXTRACT: return STR_EXTRACT_DESC;
    case V_RF: return STR_RF_DESC;
    case V_FLUID: return STR_FLUID_DESC;
    case V_GAS: return STR_GAS_DESC;
    case V_UNIVERSAL: return STR_UNIVERSAL_DESC;
    case V_CONTROLLER: return STR_CONTROLLER_DESC;
    case V_CABLE: return STR_CABLE_DESC;
    case V_GRID: return STR_GRID_DESC;
    case V_IMPORTER: return STR_IMPORTER_DESC;
    case V_EXPORTER: return STR_EXPORTER_DESC;
    case V_DRIVE: return STR_DRIVE_DESC;
    case V_WAYSTONE: return STR_WAYSTONE_DESC;
    default: return STR_PIPE_DESC;
    }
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
        int data = vslot<int (*)(void *, void *)>(block, SLOT_STATE_TO_DATA)(block, states[i]);
        int key = data | id << 4;
        field<int>(states[i], 8) = key;
        table[key + 1] = states[i];
    }
    LOG("block id %d, %d states", id, count);
}

#include "crafting.inc"

// Crafting menu: at most 12 entries per group (3x3) / 10 (2x2), filled in the order recipes were added.
// Transport (3x3) has 7 vanilla entries: Item Pipe, Extracting Pipe, Controller, Cable and Grid fill it;
// Importer and Exporter are 2-ingredient shapeless recipes and show in the inventory's 2x2 Transport list.
// The filter, four resource pipes and Sink share the Item Pipe column via the 'b' argument (52).
static bool createdThisLoad = false;

// the four disk items (ids 1020..1023); after a PluginReload they already exist (ours: our name string id)
static void createDisks()
{
    static const char16_t *const names[DISK_TIERS] = {u"zerom_disk_1k", u"zerom_disk_4k", u"zerom_disk_16k", u"zerom_disk_64k"};
    static const uint32_t strs[DISK_TIERS] = {STR_DISK_1K, STR_DISK_4K, STR_DISK_16K, STR_DISK_64K};
    for (int t = 0; t < DISK_TIERS; t++) {
        void *it = itemById(DISK_ID + t);
        if (it && field<uint32_t>(it, ITEM_DESC_ID) != strs[t]) {
            LOG("item id %d is taken by another mod: no %s", DISK_ID + t, t == 0 ? "1k disk" : "disk tier");
            diskItems[t] = nullptr;
            continue;
        }
        if (!it) {
            it = newItem();
            if (!it)
                continue;
            field<int>(it, ITEM_MAX_STACK) = 1;
            setIconName(it, names[t]);
            field<uint32_t>(it, ITEM_DESC_ID) = strs[t];
            field<uint32_t>(it, ITEM_USE_DESC_ID) = STR_DISK_DESC;
            if (!registerItem(DISK_ID + t, names[t], it))
                LOG("disk %d: registerItem didn't take", DISK_ID + t);
            it = itemById(DISK_ID + t);
        }
        diskItems[t] = it;
    }
    diskInstallHover();
    LOG("storage disks: %08X %08X %08X %08X", (unsigned)(uintptr_t)diskItems[0], (unsigned)(uintptr_t)diskItems[1],
        (unsigned)(uintptr_t)diskItems[2], (unsigned)(uintptr_t)diskItems[3]);
}

static void createWand();
static void onItemsReady(void *)
{
    createDisks();
    createWireless();
    createBackpack();
    createWand();
    void **table = *static_cast<void ***>(gameData(STATE_TABLE));
    if ((pipeItem = itemById(PIPE_ID)) != nullptr) {   // from before a PluginReload: find our block again
        void *st = table[(wsids::gameBlock(PIPE_ID) << 4) + 1];
        pipeBlock = st ? vslot<void *(*)(void *)>(st, SLOT_STATE_GET_BLOCK)(st) : nullptr;
        pipeVtable = pipeBlock ? *static_cast<void ***>(pipeBlock) : nullptr;
        if (pipeVtable) {
            void **orig = reinterpret_cast<void **>(gameText(CLAY_VTABLE_START)) + 2;
            origSlots[0] = orig[SLOT_TICK];
            origSlots[1] = orig[SLOT_NEIGHBOR_CHANGED];
            origSlots[2] = orig[SLOT_ON_PLACE];
            origSlots[3] = orig[SLOT_USE];
            origSlots[4] = orig[SLOT_ON_REMOVE];
            installSlots();
            driveInstall();
            field<void *>(pipeItem, MBI_NAME_FN) = reinterpret_cast<void *>(nameMapper);
            field<void *>(pipeItem, MBI_DESC_FN) = reinterpret_cast<void *>(descMapper);
        }
        LOG("already in the game: block %08X item %08X", (unsigned)(uintptr_t)pipeBlock, (unsigned)(uintptr_t)pipeItem);
        return;
    }
    void *b = gameNew(CLAY_SIZE);
    if (!b)
        return;
    sceClibMemset(b, 0, CLAY_SIZE);
    gameFn<void *(*)(void *)>(FN_CLAY_CTOR)(b);
    pipeVtable = copyVtable(reinterpret_cast<void **>(gameText(CLAY_VTABLE_START)) + 2, BLOCK_VTABLE_SLOTS);
    if (!pipeVtable)
        return;
    origSlots[0] = pipeVtable[SLOT_TICK];
    origSlots[1] = pipeVtable[SLOT_NEIGHBOR_CHANGED];
    origSlots[2] = pipeVtable[SLOT_ON_PLACE];
    origSlots[3] = pipeVtable[SLOT_USE];
    origSlots[4] = pipeVtable[SLOT_ON_REMOVE];
    field<void **>(b, 0) = pipeVtable;
    {
        // ColoredBlock registers <iconName>_<colour> for the 16 data values: zerom_pipe_white, _orange, ...
        GameString icon(ownTextures ? u"zerom_pipe" : u"hardened_clay_stained");
        gameFn<void *(*)(void *, GameWString *)>(FN_BLOCK_SET_ICON_NAME)(b, &icon.s);
    }
    gameFn<void *(*)(void *, float)>(FN_BLOCK_SET_DESTROY_TIME)(b, 1.0f);
    gameFn<void *(*)(void *, float)>(FN_BLOCK_SET_EXPLODEABLE)(b, 6.0f);
    vslot<void *(*)(void *, uint32_t, uint32_t)>(b, SLOT_SET_DESCRIPTION_ID)(b, STR_BLOCK, STR_BLOCK_DESC);
    {
        GameString name(u"zerom_pipe");
        gameFn<void (*)(int, GameWString *, void *)>(FN_REGISTER_BLOCK)(wsids::gameBlock(PIPE_ID), &name.s, b);
    }
    pipeBlock = b;
    registerStates(b);
    installSlots();
    driveInstall();
    void *item = gameNew(MULTIBLOCKITEM_SIZE);
    if (!item)
        return;
    gameFn<void *(*)(void *, void *, void *, void *, void *)>(FN_MULTIBLOCKITEM_CTOR)(
        item, b, b, gameText(FN_VANILLA_NAME_MAPPER + 1), gameText(FN_VANILLA_DESC_MAPPER + 1));
    field<void *>(item, MBI_NAME_FN) = reinterpret_cast<void *>(nameMapper);
    field<void *>(item, MBI_DESC_FN) = reinterpret_cast<void *>(descMapper);
    gameFn<void (*)(void *, void *)>(FN_REGISTER_BLOCK_ITEM)(b, item);
    pipeItem = itemById(PIPE_ID);
    createdThisLoad = true;
    LOG("registered: block %08X item %08X (byId %08X)", (unsigned)(uintptr_t)b, (unsigned)(uintptr_t)item,
        (unsigned)(uintptr_t)pipeItem);
    addRecipes();
}

static void onCreativeReady(void *)
{
    if (!createdThisLoad || !pipeItem)
        return;
    for (int v = 0; v < NUM_VARIANTS; v++)
        creativeAdd(CREATIVE_REDSTONE, pipeItem, VARIANTS[v]);
    for (int t = 0; t < DISK_TIERS; t++)
        if (diskItems[t])
            creativeAdd(CREATIVE_REDSTONE, diskItems[t]);
    if (wirelessItem)
        creativeAdd(CREATIVE_REDSTONE, wirelessItem);
    if (backpackItem)
        creativeAdd(CREATIVE_TOOLS, backpackItem);
    if (stoneWandItem)
        creativeAdd(CREATIVE_TOOLS, stoneWandItem);
    if (wandItem)
        creativeAdd(CREATIVE_TOOLS, wandItem);
    LOG("added to the creative inventory (Redstone & Transport, at the end)");
}

#include "wand.inc"

// ---- dev test: build a setup next to the player and report the chests (no camera work needed) ----
//   along +X from the player's feet: x+2 chest A (filled: 3 x 64 cobblestone), x+3 extracting pipe,
//   x+4..x+6 pipes, x+7 chest B. "Report" logs the item totals of both chests.
static const uint32_t FN_SET_BLOCK_AND_UPDATE = 0x812697AE;   // (Level*, const BlockPos&, BlockState*)
static const int COBBLESTONE_ID = 4;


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
static void *stateById(int id, int data) { return (*static_cast<void ***>(gameData(STATE_TABLE)))[(wsids::gameBlock(id) << 4 | data) + 1]; }
static void place(void *level, int x, int y, int z, void *state)
{
    BlockPos p = makePos(x, y, z);
    gameFn<void (*)(void *, const BlockPos *, void *)>(FN_SET_BLOCK_AND_UPDATE)(level, &p, state);
}
static bool clearSite(void *level, int x, int y, int z, int width, int height, int depth)
{
    if (y < 0 || y + height > 256) {
        LOG("test cancelled: height outside world");
        return false;
    }
    for (int a = x; a < x + width; ++a)
        for (int b = y; b < y + height; ++b)
            for (int c = z; c < z + depth; ++c)
                if (blockIdAt(level,a,b,c) != 0) {
                    LOG("test cancelled: need clear air at %d %d %d",a,b,c);
                    return false;
                }
    return true;
}
static int totalItems(void *level, int x, int y, int z, int *slotsUsed)
{
    SharedPtr c = containerAt(level, x, y, z);
    int total = 0, used = 0;
    if (c.ptr) {
        int size = (int)vslot<unsigned (*)(void *)>(c.ptr, C_GET_SIZE)(c.ptr);
        for (int i = 0; i < size; i++) {
            SharedPtr it = {nullptr, nullptr, {0, 0}};
            vslot<void (*)(SharedPtr *, void *, unsigned)>(c.ptr, C_GET_ITEM)(&it, c.ptr, (unsigned)i);
            if (!isEmptyStack(it)) {
                total += field<int>(it.ptr, II_COUNT);
                used++;
            }
            release(it);
        }
    } else {
        total = -1;   // no container there
    }
    release(c);
    if (slotsUsed)
        *slotsUsed = used;
    return total;
}
static void buildTestTask(void *)
{
    int x, y, z;
    void *level = playerLevel(x, y, z);
    if (!level || !pipeBlock) {
        LOG("test: no world / no pipe block");
        return;
    }
    if (!clearSite(level,x+1,y,z-1,8,1,3)) return;
    transferTest.remember(level,x,y,z);
    void *chest = stateById(CHEST_ID, 2);
    place(level, x + 2, y, z, chest);
    place(level, x + 3, y, z, stateById(PIPE_ID, V_EXTRACT));
    for (int i = 4; i <= 6; i++)
        place(level, x + i, y, z, stateById(PIPE_ID, V_PIPE));
    place(level, x + 7, y, z, chest);
    SharedPtr a = containerAt(level, x + 2, y, z);
    void *cobble = itemById(COBBLESTONE_ID);
    if (a.ptr && cobble) {
        for (int slot = 0; slot < 3; slot++)
            setSlot(a.ptr, slot, cobble, 0, 64);
        vslot<void (*)(void *)>(a.ptr, C_SET_CHANGED)(a.ptr);
    }
    release(a);
    int ua, ub;
    int ta = totalItems(level, x + 2, y, z, &ua), tb = totalItems(level, x + 7, y, z, &ub);
    LOG("test built at %d %d %d: chest A %d items (%d slots), chest B %d items", x + 2, y, z, ta, ua, tb);
}
static void reportTask(void *)
{
    int x, y, z;
    void *level = playerLevel(x, y, z);
    checkWorld();
    if (!transferTest.here(level)) {
        LOG("report: build the test first");
        return;
    }
    x = transferTest.x;
    y = transferTest.y;
    z = transferTest.z;
    int ua, ub;
    int ta = totalItems(level, x + 2, y, z, &ua), tb = totalItems(level, x + 7, y, z, &ub);
    int d = -1;
    bool ex = isPipeAt(level, x + 3, y, z, &d);
    LOG("report: chest A %d items (%d slots), chest B %d items (%d slots); extractor %s data %d", ta, ua, tb, ub,
        ex ? "present" : "MISSING", d);
}
static void buildTest(void *) { zm->runOnServerTick(buildTestTask, nullptr); }
static void report(void *) { zm->runOnServerTick(reportTask, nullptr); }

// storage test, row z+2 from the player: x+2 controller, x+3..x+6 cables; chest A (x+3, z+3: 2 x 64
// cobblestone + 32 dirt), chest B (x+5, z+3), a double chest (x+4/x+5, z+1), chest C on top of x+6.
// Expected: 4 containers, 135 slots.
static const int DIRT_ID = 3, SAND_ID = 12;
static int stX, stY, stZ;   // the controller used by the storage test entries
static void fillSlot(void *container, int slot, int id, int count)
{
    void *item = itemById(id);
    if (!container || !item)
        return;
    setSlot(container, slot, item, 0, count);
}
static void storageBuildTask(void *)
{
    int x, y, z;
    void *level = playerLevel(x, y, z);
    if (!level || !pipeBlock) {
        LOG("storage test: no world / no pipe block");
        return;
    }
    if (!clearSite(level,x+1,y,z,9,3,5)) return;
    stX = x + 2, stY = y, stZ = z + 2;
    void *chest = stateById(CHEST_ID, 2);
    place(level, stX, stY, stZ, stateById(PIPE_ID, V_CONTROLLER));
    for (int i = 1; i <= 4; i++)
        place(level, stX + i, stY, stZ, stateById(PIPE_ID, V_CABLE));
    place(level, stX + 1, stY, stZ + 1, chest);       // A
    place(level, stX + 3, stY, stZ + 1, chest);       // B
    place(level, stX + 2, stY, stZ - 1, chest);       // double chest
    place(level, stX + 3, stY, stZ - 1, chest);
    place(level, stX + 4, stY + 1, stZ, chest);       // C
    place(level, stX + 2, stY + 1, stZ, stateById(PIPE_ID, V_GRID));
    place(level, stX + 5, stY, stZ, stateById(PIPE_ID, V_IMPORTER));
    place(level, stX + 6, stY, stZ, chest);           // I: emptied by the importer
    place(level, stX, stY + 1, stZ, stateById(PIPE_ID, V_EXPORTER));
    place(level, stX, stY + 2, stZ, chest);           // E: one dirt, kept stocked by the exporter
    // Disk Drive: touches the last cable and chest B, not the importer / exporter (they would move its items)
    place(level, stX + 4, stY, stZ + 1, stateById(PIPE_ID, V_DRIVE));
    SharedPtr ci = containerAt(level, stX + 6, stY, stZ), ce = containerAt(level, stX, stY + 2, stZ);
    fillSlot(ci.ptr, 0, SAND_ID, 20);
    fillSlot(ce.ptr, 0, DIRT_ID, 1);
    release(ci);
    release(ce);
    SharedPtr a = containerAt(level, stX + 1, stY, stZ + 1);
    fillSlot(a.ptr, 0, COBBLESTONE_ID, 64);
    fillSlot(a.ptr, 1, COBBLESTONE_ID, 64);
    fillSlot(a.ptr, 2, DIRT_ID, 32);
    if (a.ptr)
        vslot<void (*)(void *)>(a.ptr, C_SET_CHANGED)(a.ptr);
    release(a);
    {
        SharedPtr dc = containerAtAny(level, stX + 4, stY, stZ + 1);
        fillSlot(dc.ptr, 0, DISK_ID, 1);       // 1k
        fillSlot(dc.ptr, 1, DISK_ID + 1, 1);   // 4k
        release(dc);
    }
    storageWalk(level, stX, stY, stZ);
    SharedPtr drive = {nullptr, nullptr, {0, 0}};
    BlockPos dp = makePos(stX + 4, stY, stZ + 1);
    vslot<void (*)(SharedPtr *, void *, const BlockPos *)>(level, LEVEL_GET_BLOCK_ENTITY)(&drive, level, &dp);
    LOG("storage test built at %d %d %d (disk drive at %d %d %d: %s)", stX, stY, stZ, dp.x, dp.y, dp.z,
        drive.ptr ? "has its block entity" : "NO block entity");
    release(drive);
    describeNetwork(level, zm->Server);
}
// nearest Storage Controller within 8 blocks of the player (sets stX/stY/stZ)
static bool findController(void *level, int px, int py, int pz)
{
    int best = 1 << 30;
    for (int dy = -4; dy <= 4; dy++)
        for (int dz = -8; dz <= 8; dz++)
            for (int dx = -8; dx <= 8; dx++) {
                int d = dx * dx + dy * dy + dz * dz;
                if (d < best && ourDataAt(level, px + dx, py + dy, pz + dz) == V_CONTROLLER) {
                    best = d;
                    stX = px + dx, stY = py + dy, stZ = pz + dz;
                }
            }
    return best != 1 << 30;
}
static void storageReportTask(void *)
{
    int x, y, z;
    void *level = playerLevel(x, y, z);
    if (!level || !findController(level, x, y, z)) {
        LOG("storage report: no Storage Controller within 8 blocks");
        return;
    }
    storageWalk(level, stX, stY, stZ);
    describeNetwork(level, zm->Server);
    int ui, ue;
    int ti = totalItems(level, stX + 6, stY, stZ, &ui), te = totalItems(level, stX, stY + 2, stZ, &ue);
    LOG("importer chest %d items, exporter chest %d items", ti, te);
}
static void openNearbyGrid(bool findHeld)
{
    int x, y, z;
    void *level = playerLevel(x, y, z);
    int best = 1 << 30, gx = 0, gy = 0, gz = 0;
    for (int dy = -4; level && dy <= 4; dy++)
        for (int dz = -8; dz <= 8; dz++)
            for (int dx = -8; dx <= 8; dx++) {
                int d = dx * dx + dy * dy + dz * dz;
                if (d < best && ourDataAt(level, x + dx, y + dy, z + dz) == V_GRID)
                    best = d, gx = x + dx, gy = y + dy, gz = z + dz;
            }
    if (best == 1 << 30) {
        LOG("grid: no Storage Grid within 8 blocks");
        return;
    }
    gridOpen(level, zm->Server, gx, gy, gz, findHeld ? 0 : -1, findHeld);
}
static void gridOpenTask(void *) { openNearbyGrid(false); }
static void gridFindTask(void *) { openNearbyGrid(true); }
static void gridFindEntry(void *) { zm->runOnServerTick(gridFindTask, nullptr); }
static void gridOpenEntry(void *) { zm->runOnServerTick(gridOpenTask, nullptr); }

static void giveWirelessTask(void *)
{
    int x, y, z;
    void *level = playerLevel(x, y, z);
    void *p = zm->Server;
    if (!level || !p || !wirelessItem)
        return;
    int best = 1 << 30, cx = 0, cy = 0, cz = 0;
    for (int dy = -8; dy <= 8; dy++)
        for (int dz = -16; dz <= 16; dz++)
            for (int dx = -16; dx <= 16; dx++) {
                int d = dx * dx + dy * dy + dz * dz;
                if (d < best && ourDataAt(level, x + dx, y + dy, z + dz) == V_CONTROLLER)
                    best = d, cx = x + dx, cy = y + dy, cz = z + dz;
            }
    void *inv = field<void *>(p, 0x60C);
    for (int k = 0; k < 36; k++) {
        void *pi;
        int pa, pc;
        readSlot(inv, k, pi, pa, pc);
        if (pi)
            continue;
        fillSlot(inv, k, WIRELESS_ID, 1);
        if (best != 1 << 30) {
            SharedPtr it = {nullptr, nullptr, {0, 0}};
            vslot<void (*)(SharedPtr *, void *, unsigned)>(inv, C_GET_ITEM)(&it, inv, (unsigned)k);
            if (!isEmptyStack(it))
                wirelessWrite(it.ptr, cx, cy, cz, field<int>(p, ENTITY_DIM));
            release(it);
            LOG("wireless grid in inventory slot %d, linked to %d %d %d", k, cx, cy, cz);
        } else {
            LOG("wireless grid in inventory slot %d (no controller within 16 blocks: not linked)", k);
        }
        return;
    }
    LOG("wireless grid: inventory full");
}
static void giveWirelessEntry(void *) { zm->runOnServerTick(giveWirelessTask, nullptr); }

// dev: controller + cable + Disk Drive + grid, no chests; a 64k disk with 63 kinds and a 16k disk with 40 more
// (103 kinds: the grid has to scroll)
static void fillDisk(void *level, int x, int y, int z, int slot, int tier, int &nextId, int kinds)
{
    SharedPtr dc = containerAtAny(level, x, y, z);
    if (!dc.ptr) {
        release(dc);
        return;
    }
    fillSlot(dc.ptr, slot, DISK_ID + tier, 1);
    SharedPtr it = {nullptr, nullptr, {0, 0}};
    vslot<void (*)(SharedPtr *, void *, unsigned)>(dc.ptr, C_GET_ITEM)(&it, dc.ptr, (unsigned)slot);
    if (!isEmptyStack(it)) {
        static DiskData d;
        d.n = d.total = 0;
        for (; nextId < 1024 && d.n < kinds && d.n < DISK_MAX_KINDS; nextId++) {
            if (!itemById(nextId) || diskTier(itemById(nextId)) >= 0)
                continue;
            int c = 1 + (d.n * 37) % 300;
            if (d.total + c > DISK_CAPACITY[tier])
                break;
            d.id[d.n] = nextId, d.aux[d.n] = 0, d.count[d.n] = c;
            d.total += c;
            d.n++;
        }
        diskWrite(it.ptr, d);
        LOG("disk test: %dk disk with %d kinds, %d items", tier == 3 ? 64 : 16, d.n, d.total);
    }
    release(it);
    vslot<void (*)(void *)>(dc.ptr, C_SET_CHANGED)(dc.ptr);
    release(dc);
}

static void diskTestTask(void *)
{
    int x, y, z;
    void *level = playerLevel(x, y, z);
    if (!level || !pipeBlock || !diskItems[3]) {
        LOG("disk test: no world / no disks");
        return;
    }
    if (!clearSite(level,x+2,y,z+2,3,2,1)) return;
    stX = x + 2, stY = y, stZ = z + 2;
    place(level, stX, stY, stZ, stateById(PIPE_ID, V_CONTROLLER));
    place(level, stX + 1, stY, stZ, stateById(PIPE_ID, V_CABLE));
    place(level, stX + 2, stY, stZ, stateById(PIPE_ID, V_DRIVE));
    place(level, stX + 1, stY + 1, stZ, stateById(PIPE_ID, V_GRID));
    int nextId = 256;
    fillDisk(level, stX + 2, stY, stZ, 0, 3, nextId, 63);
    fillDisk(level, stX + 2, stY, stZ, 1, 2, nextId, 40);
    storageWalk(level, stX, stY, stZ);
    LOG("disk test built at %d %d %d (grid %d %d %d, drive %d %d %d)", stX, stY, stZ, stX + 1, stY + 1, stZ, stX + 2,
        stY, stZ);
    describeNetwork(level, zm->Server);
}
static void diskTestEntry(void *) { zm->runOnServerTick(diskTestTask, nullptr); }
// dev: one item each of the first 100 items (ids 256..) into the nearest network (grid scrolling test)
static void manyKindsTask(void *)
{
    int x, y, z;
    void *level = playerLevel(x, y, z);
    if (!level || !findController(level, x, y, z)) {
        LOG("many kinds: no Storage Controller within 8 blocks");
        return;
    }
    storageWalk(level, stX, stY, stZ);
    int kinds = 0, put = 0;
    for (int id = 256; id < 1024 && kinds < 100; id++) {
        void *item = itemById(id);
        if (!item)
            continue;
        alignas(8) unsigned char raw[0x48];
        sceClibMemset(raw, 0, sizeof raw);
        gameFn<void *(*)(void *, void *, int, int)>(FN_ITEMINSTANCE_CTOR)(raw, item, 1, 0);
        put += storageInsert(level, raw, 1);
        kinds++;
    }
    LOG("many kinds: %d of %d items inserted", put, kinds);
}
static void manyKindsEntry(void *) { zm->runOnServerTick(manyKindsTask, nullptr); }
static void storageIoTask(void *)
{
    int x, y, z;
    void *level = playerLevel(x, y, z);
    void *cobble = itemById(COBBLESTONE_ID), *dirt = itemById(DIRT_ID);
    if (!level || !cobble || !dirt || !findController(level, x, y, z)) {
        LOG("storage io: no Storage Controller within 8 blocks");
        return;
    }
    storageWalk(level, stX, stY, stZ);
    alignas(8) unsigned char stack[0x48] = {};
    gameFn<void *(*)(void *, void *, int, int)>(FN_ITEMINSTANCE_CTOR)(stack, cobble, 1, 0);
    int in = storageInsert(level, stack, 100);
    int out = storageExtract(level, dirt, 0, 40);
    LOG("storage io: inserted %d/100 cobblestone, extracted %d/40 dirt", in, out);
    describeNetwork(level, zm->Server);
}
static void storageBuild(void *) { zm->runOnServerTick(storageBuildTask, nullptr); }
static void storageReport(void *) { zm->runOnServerTick(storageReportTask, nullptr); }
static void storageIo(void *) { zm->runOnServerTick(storageIoTask, nullptr); }

// Fixture in clear air. Filter should deliver only two iron ingots.
static void workshopTask(void *)
{
    int x = 0, y = 0, z = 0;
    void *level = playerLevel(x,y,z);
    if (!level || !pipeBlock || y < 2 || y > 253) return;
    if (!clearSite(level,x+1,y-1,z-1,9,3,3)) return;
    auto put = [&](int dx, int id, int data) {
        place(level,x+dx,y,z,stateById(id,data));
    };
    place(level,x+2,y-1,z,stateById(CRAFTING_TABLE_ID,0));
    put(2,PIPE_ID,V_GRID);
    put(3,PIPE_ID,V_CONTROLLER);
    put(4,CHEST_ID,2);
    put(5,PIPE_ID,V_PIPE);
    put(6,PIPE_ID,V_FILTER);
    put(7,CHEST_ID,2);
    auto fill = [&](int dx, int slot, int id, int count) {
        SharedPtr c = containerAtAny(level,x+dx,y,z);
        if (c.ptr) {
            setSlot(c.ptr,slot,itemById(id),0,count);
            vslot<void (*)(void *)>(c.ptr,C_SET_CHANGED)(c.ptr);
        }
        release(c);
    };
    fill(4,0,GLASS_ID,1);
    fill(7,0,DIAMOND_ID,3);
    fill(7,1,IRON_INGOT_ID,2);
    fill(6,0,IRON_INGOT_ID,1);
    workshopTest.remember(level,x,y,z);
    LOG("workshop grid at %d %d %d", x+2,y,z);
}
static void workshop(void *) { zm->runOnServerTick(workshopTask,nullptr); }
static void workshopCheckTask(void *)
{
    int x = 0, y = 0, z = 0;
    void *level = playerLevel(x,y,z);
    checkWorld();
    if (!workshopTest.here(level)) {
        LOG("workshop: build the filter test first");
        return;
    }
    const TestSite &s = workshopTest;
    LOG("workshop source %d stored %d",totalItems(level,s.x+7,s.y,s.z,nullptr),
        totalItems(level,s.x+4,s.y,s.z,nullptr));
}
static void workshopCheck(void *) { zm->runOnServerTick(workshopCheckTask,nullptr); }

// ---- menu ----
static void controlsTask(void *)
{
    int x = 0, y = 0, z = 0;
    void *level = playerLevel(x,y,z);
    if (!level || y < 3 || !itemById(pipez::SPEED_UPGRADE_ID) ||
        blockIdAt(level,x+2,y-2,z) != 0)
        return;
    workshopTest = {};
    workshopTask(nullptr);
    if (!workshopTest.here(level)) return;
    place(level,x+2,y-2,z,stateById(DROPPER_ID,2));
    place(level,x+6,y+1,z,stateById(152,0));
    auto fill = [&](int dx,int dy,int slot,int id,int n) {
        SharedPtr c = containerAtAny(level,x+dx,y+dy,z);
        if (c.ptr) {
            setSlot(c.ptr,slot,itemById(id),0,n);
            vslot<void (*)(void *)>(c.ptr,C_SET_CHANGED)(c.ptr);
        }
        release(c);
    };
    fill(2,-2,3,IRON_INGOT_ID,1);
    fill(2,-2,4,GLASS_ID,1);
    fill(2,-2,5,IRON_INGOT_ID,1);
    fill(6,0,8,pipez::SPEED_UPGRADE_ID,3);
    fill(7,0,1,IRON_INGOT_ID,32);
    fill(4,0,1,REDSTONE_ID,5);
    fill(4,0,2,DIAMOND_ID,3);
}
static void controlsEntry(void *) { zm->runOnServerTick(controlsTask,nullptr); }
#include "full_test.inc"
#include "storage_api.inc"

static int timedExtract(void *level, int id, int aux, int n) { WorkTimer timer(WORK_TAKE); return machineExtract(level,id,aux,n); }
static int timedInsert(void *level, int id, int aux, int n) { WorkTimer timer(WORK_INSERT); return machineInsert(level,id,aux,n); }
static PipezStorageApi storageApi = {7, apiIsNetworkBlock, apiOpen, apiCount, timedExtract, timedInsert, apiExcludeBlock,
                                    apiRoute, apiRouteSides, apiRouteResources, apiCraftStock, apiCraftSpend};

static GameModInfo gameModInfo = {1, (char *)"Pipez", (char *)"Bizzy", nullptr};
static GameMod gameMod;

#include "workshop_art.inc"
#include "public_storage.inc"

static void startFunction(ZeroMData *z)
{
    if (z->apiVersion < 6) {
        LOG("needs ZeroM v24+ (mod API v6); found v%u", (unsigned)z->apiVersion);
        return;
    }
    init(z);
    if (!wsids::numbers) { LOG("Missing Workshop ID service"); return; }
    setupMesh();
    auto addStaticIcon = staticIconWriter(z);
    z->registerString(STR_BLOCK, (const uint16_t *)u"Pipe");
    z->registerString(STR_BLOCK_DESC, (const uint16_t *)u"Moves items between containers.");
    z->registerString(STR_PIPE, (const uint16_t *)u"Item Pipe");
    z->registerString(STR_RF, (const uint16_t *)u"RF Energy Pipe");
    z->registerString(STR_RF_DESC, (const uint16_t *)u"Transfers power between machines and a Storage Controller.");
    z->registerString(STR_FLUID, (const uint16_t *)u"Fluid Pipe");
    z->registerString(STR_FLUID_DESC, (const uint16_t *)u"Connect a Sink or water source to supply machines with water.");
    z->registerString(STR_GAS, (const uint16_t *)u"Gas Pipe");
    z->registerString(STR_GAS_DESC, (const uint16_t *)u"Carries hydrogen and oxygen. Use a separate RF line for power.");
    z->registerString(STR_UNIVERSAL, (const uint16_t *)u"Universal Pipe");
    z->registerString(STR_UNIVERSAL_DESC, (const uint16_t *)u"Transfers items, power, water and gases.");
    z->registerString(STR_PIPE_DESC, (const uint16_t *)u"Carries items between an Extracting Pipe and the containers next to the pipes.");
    z->registerString(STR_FILTER, (const uint16_t *)u"Filtered Extracting Pipe");
    z->registerString(STR_FILTER_DESC, (const uint16_t *)u"Allow matching samples only. Last slot accepts 1-3 Speed Upgrades. Adjacent redstone pauses.");
    z->registerString(STR_SINK, (const uint16_t *)u"Sink");
    z->registerString(STR_SINK_DESC, (const uint16_t *)u"Unlimited water. Fill empty buckets or supply machines directly or via Fluid or Universal Pipes.");
    z->registerString(STR_EXTRACT, (const uint16_t *)u"Extracting Pipe");
    z->registerString(STR_EXTRACT_DESC, (const uint16_t *)u"Pulls items out of the containers next to it and sends them through the connected pipes.");
    z->registerString(STR_CONTROLLER, (const uint16_t *)u"Storage Controller");
    z->registerString(STR_CONTROLLER_DESC, (const uint16_t *)u"Every container touching it or its Storage Cables becomes network storage. Use it to see the contents.");
    z->registerString(STR_CABLE, (const uint16_t *)u"Storage Cable");
    z->registerString(STR_CABLE_DESC, (const uint16_t *)u"Connects containers to a Storage Controller.");
    z->registerString(STR_GRID, (const uint16_t *)u"Storage Grid");
    z->registerString(STR_GRID_DESC, (const uint16_t *)u"Above a crafting table: sample repeats, stick uses dropper pattern below table. Named paper searches. Right stick sorts.");
    z->registerString(STR_IMPORTER, (const uint16_t *)u"Storage Importer");
    z->registerString(STR_IMPORTER_DESC, (const uint16_t *)u"Moves the items of the containers next to it into the storage network.");
    z->registerString(STR_EXPORTER, (const uint16_t *)u"Storage Exporter");
    z->registerString(STR_DRIVE, (const uint16_t *)u"Disk Drive");
    z->registerString(STR_DRIVE_DESC, (const uint16_t *)u"Holds up to 9 Storage Disks for the storage network.");
    z->registerString(STR_WAYSTONE, (const uint16_t *)u"Waystone");
    z->registerString(STR_WAYSTONE_DESC, (const uint16_t *)u"Place two or more, then use one to travel to another. Free, any distance, same dimension.");
    z->registerString(STR_BACKPACK, (const uint16_t *)u"Backpack");
    z->registerString(STR_BACKPACK_DESC, (const uint16_t *)u"Hold it and use it to open 27 slots. The contents stay in the item. R sorts them.");
    z->registerString(STR_STONE_WAND, (const uint16_t *)u"Stone Wand");
    z->registerString(STR_STONE_WAND_DESC, (const uint16_t *)u"Copies a patch up to 3x3 from your bag. Aim at the middle. Sneak and use it in the air to undo.");
    z->registerString(STR_WAND, (const uint16_t *)u"Builder's Wand");
    z->registerString(STR_WAND_DESC, (const uint16_t *)u"Use it on a block to copy it across that side, up to 64 at once. Sneak and use it with no block in reach to undo.");
    z->registerString(STR_DISK_1K, (const uint16_t *)u"1k Storage Disk");
    z->registerString(STR_DISK_4K, (const uint16_t *)u"4k Storage Disk");
    z->registerString(STR_DISK_16K, (const uint16_t *)u"16k Storage Disk");
    z->registerString(STR_DISK_64K, (const uint16_t *)u"64k Storage Disk");
    z->registerString(STR_DISK_DESC, (const uint16_t *)u"Stores items for the storage network while it sits in a Disk Drive.");
    z->registerString(STR_WIRELESS, (const uint16_t *)u"Wireless Grid");
    z->registerString(STR_WIRELESS_DESC, (const uint16_t *)u"Use it on a Storage Controller to link it, then use it anywhere (any dimension) to open the network's grid.");
    z->registerString(STR_EXPORTER_DESC, (const uint16_t *)u"Keeps the containers next to it stocked from the storage network with the kinds of items they already hold.");
    // blocks atlas cells (atlas type 0); needs ZeroM v26's expanded blocks atlas
    ownTextures = addStaticIcon((const uint16_t *)u"zerom_pipe_white", ZEROM_PIPE_WHITE, 0) >= 0 &&
                  addStaticIcon((const uint16_t *)u"zerom_pipe_orange", ZEROM_PIPE_ORANGE, 0) >= 0 &&
                  addStaticIcon((const uint16_t *)u"zerom_pipe_magenta", ZEROM_PIPE_MAGENTA, 0) >= 0 &&
                  addStaticIcon((const uint16_t *)u"zerom_pipe_light_blue", ZEROM_PIPE_LIGHT_BLUE, 0) >= 0 &&
                  addStaticIcon((const uint16_t *)u"zerom_pipe_yellow", ZEROM_PIPE_YELLOW, 0) >= 0 &&
                  addStaticIcon((const uint16_t *)u"zerom_pipe_lime", ZEROM_PIPE_LIME, 0) >= 0 &&
                  addStaticIcon((const uint16_t *)u"zerom_pipe_pink", ZEROM_PIPE_PINK, 0) >= 0 &&
                  addStaticIcon((const uint16_t *)u"zerom_pipe_silver", ZEROM_PIPE_SILVER, 0) >= 0 &&
                  addStaticIcon((const uint16_t *)u"zerom_pipe_cyan", ZEROM_PIPE_CYAN, 0) >= 0 &&
                  addStaticIcon((const uint16_t *)u"zerom_pipe_purple", ZEROM_PIPE_PURPLE, 0) >= 0 &&
                  addStaticIcon((const uint16_t *)u"zerom_pipe_blue", ZEROM_PIPE_BLUE, 0) >= 0 &&
                  addStaticIcon((const uint16_t *)u"zerom_pipe_brown", ZEROM_PIPE_BROWN, 0) >= 0 &&
                  addStaticIcon((const uint16_t *)u"zerom_pipe_green", ZEROM_PIPE_GREEN, 0) >= 0;
    // Keep the existing pipes if only the extra basin sprite cannot fit.
    sinkTopReady = ownTextures &&
                   addStaticIcon((const uint16_t *)u"zerom_pipe_gray", ZEROM_PIPE_GRAY, 0) >= 0 &&
                   addStaticIcon((const uint16_t *)u"zerom_pipe_red", ZEROM_PIPE_RED, 0) >= 0;
    addStaticIcon((const uint16_t *)u"zerom_pipe_black", ZEROM_PIPE_BLACK, 0);   // the Waystone
    // disk icons: items atlas (atlas type 1)
    addStaticIcon((const uint16_t *)u"zerom_disk_1k", ZEROM_DISK_1K, 1);
    addStaticIcon((const uint16_t *)u"zerom_disk_4k", ZEROM_DISK_4K, 1);
    addStaticIcon((const uint16_t *)u"zerom_disk_16k", ZEROM_DISK_16K, 1);
    addStaticIcon((const uint16_t *)u"zerom_disk_64k", ZEROM_DISK_64K, 1);
    addStaticIcon((const uint16_t *)u"zerom_wireless_grid", ZEROM_WIRELESS_GRID, 1);
    addStaticIcon((const uint16_t *)u"zerom_backpack", ZEROM_BACKPACK, 1);
    addStaticIcon((const uint16_t *)u"zerom_wand", ZEROM_WAND, 1);
    addStaticIcon((const uint16_t *)u"zerom_wand_stone", ZEROM_WAND_STONE, 1);
    if (!ownTextures)
        LOG("no free blocks-atlas cells (ZeroM < v26?): using the terracotta textures");
    if (z->apiVersion >= 8 && z->onUnload)
        z->onUnload(driveUninstall, nullptr);   // before ZeroM releases the dynamic_cast hook
    z->onItemsReady(onItemsReady, nullptr);
    z->onCreativeReady(onCreativeReady, nullptr);
    if (z->apiVersion >= 9 && z->registerService) {
        z->registerService(PIPEZ_LOCAL_STORAGE, &storageApi);
        z->registerService(PIPEZ_STORAGE_SERVICE, &publicStorage);
        z->registerService(BLOCK_STATUS_WAND, reinterpret_cast<void *>(wandStatus));
        z->registerService("pipez.bag.v1", reinterpret_cast<void *>(bagSortable));
        z->registerService("pipez.leave.v1", reinterpret_cast<void *>(networkLeave));
        z->registerService("pipez.recipeIcon.v1", reinterpret_cast<void *>(publicIcon));
    }
    LOG("loaded (ZeroM mod API v%u)", (unsigned)z->apiVersion);
}

extern "C" {

int module_start(SceSize, const void *)
{
    gameMod.tabs = nullptr;
    gameMod.tab_count = 0;
    gameMod.current_shown_tab = 0;
    workshop_keys::pipez(&gameModInfo);
    gameMod.gameModInfo = &gameModInfo;
    gameMod.startFunction = startFunction;
    return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize, const void *)
{
    // A failed registry preflight can unload the descriptor before start().
    if (!zm) return SCE_KERNEL_STOP_SUCCESS;
    // nothing of ours may stay in the game's objects: vtable slots and the item's name mappers
    driveUninstall(nullptr);   // normally already done by the onUnload task
    restoreSlots();
    if (diskVtable && origAppendHover)
        diskVtable[ITEM_APPEND_HOVER] = origAppendHover;
    wirelessUninstall();
    backpackUninstall();
    wandUninstall();
    restoreGridMethods();
    if (grid.container && gridVtableFrom)
        *static_cast<void ***>(grid.container) = gridVtableFrom;   // back to the game's own vtable
    if (dview.container && gridVtableFrom)
        *static_cast<void ***>(dview.container) = gridVtableFrom;
    dview.open = false;
    openDrive.open = false;
    grid.open = false;
    if (pipeItem && zm) {
        field<void *>(pipeItem, MBI_NAME_FN) = gameText(FN_VANILLA_NAME_MAPPER + 1);
        field<void *>(pipeItem, MBI_DESC_FN) = gameText(FN_VANILLA_DESC_MAPPER + 1);
    }
    return SCE_KERNEL_STOP_SUCCESS;
}

int _start(SceSize, const void *) __attribute__((weak, alias("module_start")));

GameMod *getGameMod() { return &gameMod; }

} // extern "C"
