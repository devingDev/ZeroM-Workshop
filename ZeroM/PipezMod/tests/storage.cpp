#include "../../common/include/workshop_ids.h"
// Host tests for the production Grid, network, import/export, API and direct pipes.
// Only the game's objects and native calls are simulated.
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <set>
#include <tuple>
#include <vector>
#include "../../common/include/pipez_controls.h"
#include "../../common/include/container_slots.h"
#include "../../common/include/pipez_routes.h"
#include "../../common/include/pipez_geometry.h"

namespace {
enum {
    PIPE_ID = ZM_BLOCK_PIPEZ, V_PIPE = pipez::ITEM, V_UNIVERSAL = pipez::UNIVERSAL,
    V_EXTRACT = pipez::EXTRACT, V_FILTER = 6, MAX_PIPES = 256, MAX_DESTS = 32,
    V_CONTROLLER = 8, V_CABLE, V_GRID, V_IMPORTER, V_EXPORTER, V_DRIVE,
    IO_ITEMS = 8, MAX_TYPES = 512, MAX_NODES = 256, MAX_STORES = 64, DISK_MAX_KINDS = 512, MAX_DISKS = 64,
    ITEM_GET_MAX_STACK = 42, FN_ITEMINSTANCE_CTOR, FN_ITEMINSTANCE_COPY, FN_HOPPER_ADD_ITEM, FN_FURNACE_CAN_PLACE, BE_LEVEL, BE_POS,
    FN_TAG_GET, FN_TAG_PUT, FN_COMPOUND_CTOR, FN_INTARRAY_CTOR, INTARRAY_VT, FN_NEW_ARRAY, FN_II_SET_TAG
};
struct BlockPos { int x, y, z; };
struct SharedPtr { void *ptr, *ctrl; uint32_t pad[2]; };
#include "../src/layout_endpoints.inc"
struct StorageNet {
    int nNodes, nStores, controllers;
    BlockPos ctrl, nodes[MAX_NODES];
    Store stores[MAX_STORES];
} snet;
struct Totals { int stores, slots, used, items, types, disks, diskUsed, diskCap; };
struct TypeCount { void *item; int aux, count; } types[MAX_TYPES];
struct DiskData { int n, total; int id[DISK_MAX_KINDS], aux[DISK_MAX_KINDS], count[DISK_MAX_KINDS]; } disk;
struct DiskRef { int tier, slot; } disks[MAX_DISKS];
struct DiskAccess { SharedPtr it; };
struct { int nPipes, nDests; BlockPos pipes[MAX_PIPES]; Dest dests[MAX_DESTS]; } net;
static const int DX[] = {0,0,0,0,-1,1}, DY[] = {-1,1,0,0,0,0}, DZ[] = {0,0,-1,1,0,0};
static const int DISK_CAPACITY[] = {1000};
static int nDisks, diskReads, diskWrites, lookups, warnings, level, otherLevel;
static bool failWrite, valid;
static uint32_t tick, blockReads, chunkChecks;
static bool haveClock, haveSource, driveOpen;
static int driveSlots, getCalls, removeCalls, setCalls, cloneCalls, changeCalls;
static int refuseRemove, mutateRemove, refuseSet, refuseClone;
static bool swappedDisks;
static std::set<std::pair<int,int>> unloaded;
static std::map<std::tuple<int,int,int>,int> masks;
static bool networkTime(void *, uint32_t &t) { t = tick; return haveClock; }
static void *chunkSource(void *l) { return haveSource ? l : nullptr; }
static bool hasChunk(void *, int cx, int cz) { ++chunkChecks; return !unloaded.count({cx,cz}); }
static int opposite(int d) { return d ^ 1; }
static void *direction(int) { return nullptr; }
static int items[1200];
static void *itemById(int id) { return id > 0 && id < 1200 ? items + id : nullptr; }
static int itemIdOf(void *item) { return item ? int(static_cast<int *>(item) - items) : -1; }

// Keep the aux field at 0x1C on 32- and 64-bit hosts. marker stands in for
// extra ItemInstance state that cannot be recovered from ID, aux or NBT.
struct Stack {
    void *item, *tag;
    int count;
    char padding[0x1c - 2 * sizeof(void *) - sizeof(int)];
    int aux, marker;
};
static_assert(offsetof(Stack, aux) == 0x1c, "aux offset");
enum { II_ITEM = offsetof(Stack,item), II_TAG = offsetof(Stack,tag), II_COUNT = offsetof(Stack,count) };
struct Container { int size; Stack slots[54]; } chest, endpoint, second, inventory, screen;
struct Player { void *world, *inv; } player;
static std::deque<Stack> temporary, dropped;
static Stack stack(int id, int count, int aux = 0, void *tag = nullptr)
{
    return {itemById(id), tag, count, {}, aux, tag ? 219 : 0};
}
static SharedPtr ref(void *p) { return {p, nullptr, {}}; }
static SharedPtr copy(Stack s) { temporary.push_back(s); return ref(&temporary.back()); }
static bool isEmptyStack(const SharedPtr &p)
{
    return !p.ptr || !static_cast<Stack *>(p.ptr)->item || static_cast<Stack *>(p.ptr)->count <= 0;
}
static void release(SharedPtr &p) { p = {}; }
template<class T> static T &field(void *p, unsigned off)
{
    if (p == &player) {
        assert(off == 0xFC || off == 0x60C);
        off = off == 0xFC ? offsetof(Player,world) : offsetof(Player,inv);
    }
    return *reinterpret_cast<T *>(static_cast<char *>(p) + off);
}
static bool inList(BlockPos *p, int n, int x, int y, int z)
{
    for (int i = 0; i < n; ++i)
        if (p[i].x == x && p[i].y == y && p[i].z == z) return true;
    return false;
}
struct State { int pad[2], code; Container *container; };
static std::map<std::tuple<int,int,int>,State> world;
static State *stateAt(void *, int x, int y, int z)
{
    ++blockReads;
    auto it = world.find({x,y,z});
    return it == world.end() ? nullptr : &it->second;
}
static int blockIdAt(void *l, int x, int y, int z)
{
    State *p = stateAt(l,x,y,z);
    return p ? p->code >> 4 : 0;
}
static int ourDataAt(void *l, int x, int y, int z)
{
    return blockIdAt(l,x,y,z) == PIPE_ID ? stateAt(l,x,y,z)->code & 15 : -1;
}
static bool isNetAt(void *l, int x, int y, int z) { return pipez::storageBlock(ourDataAt(l,x,y,z)); }
static bool isItemPipe(int d) { return d == V_PIPE || d == V_EXTRACT || d == V_FILTER || d == V_UNIVERSAL; }
static int pullMask(void *, const BlockPos &p, int data)
{
    auto found = masks.find({p.x,p.y,p.z});
    return found != masks.end() ? found->second : data == V_EXTRACT || data == V_FILTER ? 63 : 0;
}
static bool visited(int n, int x, int y, int z) { return inList(net.pipes,n,x,y,z); }
static SharedPtr containerAt(void *l, int x, int y, int z)
{
    ++lookups;
    State *s = stateAt(l,x,y,z);
    return ref(s ? s->container : nullptr);
}
static SharedPtr containerAtAny(void *l, int x, int y, int z) { return containerAt(l,x,y,z); }
static const char *rttiName(void *) { return "Chest"; }
static bool nameHas(const char *s, const char *sub) { return std::strstr(s,sub); }
static void collectDisks(void *, int, int, int)
{
    for (int i = 0; !driveOpen && i < driveSlots && nDisks < MAX_DISKS; ++i)
        disks[nDisks++] = {0,i};
}
struct GameWString { const char16_t *key; };
struct GameString { GameWString s; explicit GameString(const char16_t *k) : s{k} {} };
struct ArrayTag { void *vt; int *values; unsigned length; };
struct Compound { ArrayTag *contents; int other; } tags;
static Stack diskItem, otherDisk;
static std::deque<ArrayTag> arrays;
static std::deque<std::array<int,1+3*DISK_MAX_KINDS>> payloads;
static int arrayType, allocations;
static bool diskOpen(void *, DiskRef d, DiskAccess &a)
{
    a.it = ref((d.slot != 0) != swappedDisks ? &otherDisk : &diskItem);
    return true;
}
static bool stillValid(void *, void *) { return valid; }
static void tell(void *, const char *) { ++warnings; }
static void appendItemName(char16_t *out, int start, int cap, void *item, int)
{
    const char16_t *s = itemIdOf(item)%2 ? u"Iron" : u"Gold";
    while (*s && start+1 < cap) out[start++] = *s++;
    out[start] = 0;
}
static void *nativeSlots[22], *guardedSlots[22];
static Stack apiItem;
static void *gameText(uint32_t id) { return id == INTARRAY_VT ? (void *)&arrayType : (void *)(nativeSlots + 2); }
static void *gameNew(size_t n)
{
    if (n == 0x48) return &apiItem;
    if (n == 0x30) return &tags;
    if (n == 0xC) { arrays.push_back({}); return &arrays.back(); }
    assert(n == sizeof guardedSlots);
    return guardedSlots;
}
template<class F> static F vslot(void *, int);
template<class F> static F gameFn(uint32_t, bool = true);
#include "../src/disk.inc"
static void diskClose(DiskAccess &a, bool changed)
{
    if (changed) {
        ++diskWrites;
        assert(diskRead(a.it.ptr,disk));
    }
}
static void (*queuedTask)(void *);
static bool queueFull;
static int resyncs;
static struct { int apiVersion; unsigned (*getSticks)(); void *Server; int (*runOnServerTick)(void (*)(void *),void *); }
    loader = {9,nullptr,nullptr,[](void (*task)(void *),void *) {
        if (queueFull) return -1;
        assert(!queuedTask);
        queuedTask = task;
        return 0;
    }}, *zm = &loader;
static void logStub(const char *, ...) {}
#define LOG(...) logStub(__VA_ARGS__)
#define sceClibMemset std::memset
#define sceClibMemcpy std::memcpy
#include "../src/network_cache.inc"
#include "../src/pull.inc"
#include "../src/item_transfer.inc"
#include "../src/storage.inc"
#define GRID_COUNT_COMPARISONS
static unsigned gridComparisons;
#include "../src/returns.inc"
static void resyncView(void *) { ++resyncs; }
static void nextTick()
{
    auto task = queuedTask;
    queuedTask = nullptr;
    if (task) task(nullptr);
    assert(!nHeldReturns && !queuedTask);
}
#include "../src/grid.inc"
#include "../src/storage_api.inc"
#undef sceClibMemcpy
#undef sceClibMemset
#undef LOG

static unsigned size(void *c) { return static_cast<Container *>(c)->size; }
static Stack &at(void *c, unsigned i) { assert(i < size(c)); return static_cast<Container *>(c)->slots[i]; }
static void get(SharedPtr *out, void *c, unsigned i) { ++getCalls; *out = ref(&at(c,i)); }
static void removeWhole(SharedPtr *out, void *c, unsigned i)
{
    *out = copy(at(c,i));
    at(c,i) = {};
}
static void removeItems(SharedPtr *out, void *c, unsigned i, int n)
{
    Stack &s = at(c,i);
    ++removeCalls;
    if (removeCalls == refuseRemove) { *out = {}; return; }
    if (removeCalls == mutateRemove) { s = {}; *out = {}; return; }
    if (n >= s.count) return removeWhole(out,c,i);
    Stack part = s;
    part.count = n;
    s.count -= n;
    *out = copy(part);
}
static void set(void *c, unsigned i, SharedPtr *s)
{
    if (++setCalls != refuseSet) at(c,i) = *static_cast<Stack *>(s->ptr);
}
static void change(void *) { ++changeCalls; }
static int limit(void *item) { return items[itemIdOf(item)] ? items[itemIdOf(item)] : 64; }
static void *ctor(void *out, void *item, int count, int aux)
{
    *static_cast<Stack *>(out) = stack(itemIdOf(item),count,aux);
    return out;
}
static int exportCapacity = 64;
static bool failCopy;
static void clone(SharedPtr *out, void *s)
{
    *out = ++cloneCalls == refuseClone || failCopy ? SharedPtr{} : copy(*static_cast<Stack *>(s));
}
static void hopper(SharedPtr *out, void *, void *dst, SharedPtr *in, void *)
{
    Stack s = *static_cast<Stack *>(in->ptr);
    assert(s.count <= limit(s.item));
    int rejected = dst == &endpoint && s.count > exportCapacity ? s.count - exportCapacity : 0;
    s.count -= rejected;
    if (dst == &endpoint && exportCapacity < 64)
        exportCapacity -= s.count;
    for (unsigned i = 0; i < size(dst) && s.count > 0; ++i) {
        Stack &d = at(dst,i);
        if (!d.item) {
            d = s;
            s.count = 0;
        } else if (d.item == s.item && d.aux == s.aux && d.tag == s.tag) {
            int n = limit(s.item) - d.count;
            if (n > s.count) n = s.count;
            d.count += n;
            s.count -= n;
        }
    }
    s.count += rejected;
    *out = copy(s);
}
static void returnWhole(void *inv, void *l, SharedPtr *it)
{
    assert(l == player.world && inv == player.inv);
    for (Stack &s : inventory.slots) if (!s.count) s = {};  // the game sees count 0 as a free slot
    SharedPtr rest = {};
    hopper(&rest,nullptr,inv,it,nullptr);
    if (!isEmptyStack(rest)) dropped.push_back(*static_cast<Stack *>(rest.ptr));
}
template<class F> static F vslot(void *, int s)
{
    void *fn = nullptr;
    switch (s) {
    case C_GET_SIZE: fn = reinterpret_cast<void *>(size); break;
    case C_GET_ITEM: fn = reinterpret_cast<void *>(get); break;
    case C_REMOVE_NO_UPDATE: fn = reinterpret_cast<void *>(removeWhole); break;
    case C_REMOVE_ITEM: fn = reinterpret_cast<void *>(removeItems); break;
    case C_SET_ITEM: fn = reinterpret_cast<void *>(set); break;
    case C_SET_CHANGED: fn = reinterpret_cast<void *>(change); break;
    case ITEM_GET_MAX_STACK: fn = reinterpret_cast<void *>(limit); break;
    default: assert(false);
    }
    return reinterpret_cast<F>(fn);
}
static void *tagGet(void *t, GameWString *key)
{
    ++diskReads;
    assert(key->key[0] == 'z' && key->key[1] == 'd' && !key->key[2]);
    return static_cast<Compound *>(t)->contents;
}
static void tagPut(void *t, GameWString *, void *data)
{
    static_cast<Compound *>(t)->contents = static_cast<ArrayTag *>(data);
}
static void setTag(void *ii, void *t) { field<void *>(ii,II_TAG) = t; }
static void *newArray(size_t bytes)
{
    assert(bytes <= (1 + 3 * DISK_MAX_KINDS) * sizeof(int));
    ++allocations;
    if (failWrite) return nullptr;
    payloads.push_back({});
    return payloads.back().data();
}
static void *arrayCtor(void *p) { static_cast<ArrayTag *>(p)->vt = &arrayType; return p; }
static void *compoundCtor(void *p) { return p; }
template<class F> static F gameFn(uint32_t address, bool)
{
    void *fn = nullptr;
    switch (address) {
    case FN_ITEMINSTANCE_CTOR: fn = reinterpret_cast<void *>(ctor); break;
    case FN_ITEMINSTANCE_COPY: fn = reinterpret_cast<void *>(clone); break;
    case FN_HOPPER_ADD_ITEM: fn = reinterpret_cast<void *>(hopper); break;
    case FN_INVENTORY_RETURN: fn = reinterpret_cast<void *>(returnWhole); break;
    case FN_TAG_GET: fn = reinterpret_cast<void *>(tagGet); break;
    case FN_TAG_PUT: fn = reinterpret_cast<void *>(tagPut); break;
    case FN_II_SET_TAG: fn = reinterpret_cast<void *>(setTag); break;
    case FN_NEW_ARRAY: fn = reinterpret_cast<void *>(newArray); break;
    case FN_INTARRAY_CTOR: fn = reinterpret_cast<void *>(arrayCtor); break;
    case FN_COMPOUND_CTOR: fn = reinterpret_cast<void *>(compoundCtor); break;
    default: assert(false);
    }
    return reinterpret_cast<F>(fn);
}
enum { IRON = 265, Y = 32 };
static void block(int x, int y, int z, int variant)
{
    world[{x,y,z}] = {{}, (PIPE_ID << 4) | variant, nullptr};
    BlockPos pos = {x,y,z};
    layoutChanged(&level,&pos);
}
static void reset(bool drive = false)
{
    world.clear();
    masks.clear();
    unloaded.clear();
    tick = 1;
    haveClock = haveSource = true;
    driveOpen = false;
    swappedDisks = false;
    driveSlots = 1;
    getCalls = removeCalls = setCalls = cloneCalls = changeCalls = 0;
    refuseRemove = mutateRemove = refuseSet = refuseClone = 0;
    networkLeave(nullptr);
    checkWorld();
    temporary.clear();
    dropped.clear();
    grid = {};
    snet = {};
    storageSelection = {};
    nDisks = diskReads = diskWrites = lookups = warnings = 0;
    disk = {};
    tags = {};
    arrays.clear();
    payloads.clear();
    allocations = 0;
    diskItem = otherDisk = stack(1020,1);
    valid = true;
    failWrite = failCopy = false;
    exportCapacity = 64;
    chest = endpoint = second = inventory = screen = {};
    chest.size = second.size = endpoint.size = 9;
    inventory.size = 36;
    screen.size = GRID_SLOTS;
    player = {&level, &inventory};
    origStillValid = reinterpret_cast<void *>(stillValid);
    queuedTask = nullptr;
    queueFull = false;
    loader.Server = &player;
    grid.container = &screen;
    grid.player = &player;
    grid.level = &level;
    grid.open = true;
    grid.x = -1;
    grid.y = Y;
    block(0,Y,0,V_CONTROLLER);
    block(-1,Y,0,V_GRID);
    block(0,Y,-1,V_IMPORTER);
    if (drive) block(0,Y+1,0,V_DRIVE);
    world[{0,Y-1,0}] = {{}, 54 << 4, &chest};
    world[{0,Y,-2}] = {{}, 54 << 4, &endpoint};
    net.nDests = 1;
    net.dests[0] = {0,-2,Y,0};
    routeStats = storageStats = pullStats = searchStats = {};
    blockReads = chunkChecks = 0;
}

static void taggedItems(int id)
{
    reset(true);
    int payload = 1234;
    Stack special = stack(id,1,2,&payload);
    chest.slots[1] = special;
    gridRefresh();
    Totals t;
    int kinds;
    storageTotals(&level,t,kinds);
    assert(t.used == 1 && t.items == 0 && kinds == 0 && !screen.slots[0].item);
    bool freeSlot = false;
    assert(!(readStore(&chest,special.item,2,64,freeSlot) & STORE_HAS));
    assert(apiCount(&level,id,2) == 0 && apiExtract(&level,id,2,1) == 0);
    assert(storageInsert(&level,&special,1) == 0 && diskWrites == 0);

    // This path uses a whole native ItemInstance and must keep working.
    int next = 0;
    Samples filter = {};
    filter.item[0] = special.item;
    filter.aux[0] = 2;
    filter.count = 1;
    assert(moveOne(&level,&chest,0,8,next,&filter));
    assert(!chest.slots[1].item && endpoint.slots[0].tag == &payload && endpoint.slots[0].marker == 219);
    importRun(&level,0,Y,-1);
    assert(diskWrites == 0 && endpoint.slots[0].tag == &payload);
    block(0,Y,-1,V_EXPORTER);
    chest.slots[0] = stack(id,3,2);
    exportRun(&level,0,Y,-1);
    assert(chest.slots[0].count == 3 && endpoint.slots[0].count == 1 && !endpoint.slots[1].item);
    chest.slots[8] = special;  // extraction searches from the end
    assert(apiCount(&level,id,2) == 3 && apiExtract(&level,id,2,8) == 3);
    assert(chest.slots[8].tag == &payload && !chest.slots[0].item);

    // Simulate a native change that bypassed Slot::mayPlace.
    screen.slots[53] = special;
    gridApplyChange();
    assert(!screen.slots[53].item && !grid.viewItem[53] && diskWrites == 0);
    assert(!inventory.slots[0].item);  // never inside the click
    nextTick();
    assert(inventory.slots[0].tag == &payload && inventory.slots[0].marker == 219);
    for (int i = 1; i < 36; ++i) inventory.slots[i] = stack(1,64);
    assert(giveBack(&player,special.item,2,1) == 1 && inventory.slots[0].tag == &payload);
    inventory.slots[0] = stack(1,64);
    screen.slots[53] = special;
    gridApplyChange();
    nextTick();
    assert(dropped.size() == 1 && dropped[0].tag == &payload && dropped[0].marker == 219);
}

static void slotGuards()
{
    reset();
    struct Slot { void **methods; void *index, *owner; } slots[90];
    void *ptr[90];
    struct Menu { char padding[0x18]; void **begin, **end; } menu = {{},ptr,ptr+90};
    for (int i = 0; i < 90; ++i) {
        slots[i] = {nativeSlots+2,nullptr,i < GRID_SLOTS ? &screen : &inventory};
        ptr[i] = slots+i;
    }
    slots[20].owner = &inventory;
    assert(!guardGridSlots(&menu) && slots[0].methods == nativeSlots+2);
    slots[20].owner = &screen;
    assert(guardGridSlots(&menu) && slots[54].methods == nativeSlots+2);
    Stack tagged = stack(1020,1,0,&disk), plain = stack(IRON,1);
    SharedPtr t = ref(&tagged), p = ref(&plain);
    for (int i = 0; i < GRID_SLOTS; ++i) {
        auto mayPlace = reinterpret_cast<bool (*)(void *,SharedPtr *)>(slots[i].methods[GRID_SLOT_MAY_PLACE]);
        assert(!mayPlace(&slots[i],&t) && mayPlace(&slots[i],&p));
    }
    assert(warnings == 1 && tagged.tag == &disk && !screen.slots[0].item);
    void *original[SC_SLOTS] = {}, *current[SC_SLOTS] = {};
    current[C_STILL_VALID] = reinterpret_cast<void *>(gridStillValid);
    gridVtableFrom = original;
    gridVtable = current;
    restoreGridMethods();
    assert(!slots[0].methods[GRID_SLOT_MAY_PLACE] && !current[C_STILL_VALID]);
    gridVtable = gridVtableFrom = nullptr;
}

static void withdrawal(int automated, bool drive)
{
    reset(drive);
    if (drive) {
        storageWalk(&level,0,Y,0);
        assert(apiInsert(&level,IRON,0,12) == 12);
    } else {
        chest.slots[0] = stack(IRON,12);
    }
    chest.slots[1] = stack(IRON,3,1);            // separate aux
    chest.slots[2] = stack(IRON,15,0,&disk);      // tagged
    gridRefresh();
    assert(screen.slots[0].count == 12 && grid.viewCount[0] == 12);
    assert(apiExtract(&level,IRON,0,automated) == automated);
    assert(gridStillValid(&screen,&player));
    assert(screen.slots[0].count == 12 - automated && grid.viewCount[0] == 12 - automated);
    assert(screen.slots[1].aux == 1 && screen.slots[1].count == 3);
    // A second check must never refill/reorder the stack before the click.
    assert(gridStillValid(&screen,&player));
    SharedPtr taken;
    removeWhole(&taken,&screen,0);
    int received = static_cast<Stack *>(taken.ptr)->count;
    gridApplyChange();
    assert(received + automated == 12 && apiCount(&level,IRON,0) == 0);
    assert(chest.slots[1].count == 3 && chest.slots[2].tag == &disk);
}

static void splitAndDisconnect()
{
    reset();
    chest.slots[0] = stack(IRON,12);
    gridRefresh();
    screen.slots[0].count = 5;
    screen.slots[3] = stack(IRON,7);
    gridApplyChange();
    assert(apiExtract(&level,IRON,0,4) == 4);
    assert(gridStillValid(&screen,&player));
    assert(screen.slots[0].count == 5 && screen.slots[3].count == 3);
    SharedPtr taken;
    removeItems(&taken,&screen,0,2);
    gridApplyChange();
    assert(apiCount(&level,IRON,0) == 6);
    assert(apiInsert(&level,IRON,0,4) == 4);
    assert(gridStillValid(&screen,&player));
    assert(screen.slots[0].count == 3 && screen.slots[3].count == 3);
    valid = false;
    assert(!gridStillValid(&screen,&player));
    valid = true;
    world.erase({0,Y,0});
    assert(!gridStillValid(&screen,&player));
    assert(gridStillValid(&endpoint,&player));  // Drive/filter retains vanilla behavior.
}

static void plainTransfers()
{
    reset(true);
    endpoint.slots[0] = stack(IRON,11);
    importRun(&level,0,Y,-1);
    assert(disk.total == 8 && endpoint.slots[0].count == 3);
    block(0,Y,-1,V_EXPORTER);
    exportRun(&level,0,Y,-1);
    assert(disk.total == 0 && endpoint.slots[0].count == 11);
    assert(apiInsert(&level,IRON,0,998) == 998);
    failWrite = true;
    int before = allocations;
    assert(apiExtract(&level,IRON,0,2) == 2 && disk.total == 996);
    assert(apiInsert(&level,IRON,0,2) == 2 && disk.total == 998 && allocations == before);
    world.erase({0,Y-1,0});
    storageWalk(&level,0,Y,0);
    assert(apiInsert(&level,IRON,1,1) == 0 && disk.total == 998);
    failWrite = false;
    screen.slots[53] = stack(IRON,5);
    gridApplyChange();
    nextTick();
    assert(disk.total == 1000 && screen.slots[53].count == 2 && inventory.slots[0].count == 3);
    assert(gridStillValid(&screen,&player));
    world.erase({0,Y+1,0});
    assert(gridStillValid(&screen,&player) && !screen.slots[53].item);
    reset();
    items[276] = 1;
    chest.slots[0] = chest.slots[1] = stack(276,1);
    endpoint.slots[0] = stack(276,1);
    block(0,Y,-1,V_EXPORTER);
    exportRun(&level,0,Y,-1);
    assert(endpoint.slots[1].count == 1 && endpoint.slots[2].count == 1);
}

static void exportAtCapacity()
{
    // A full target used to drop a disk's last item if a subsequent
    // allocation to re-create that kind failed. There is no other storage.
    reset(true);
    world.erase({0,Y-1,0});
    block(0,Y,-1,V_EXPORTER);
    storageWalk(&level,0,Y,0);
    assert(apiInsert(&level,IRON,0,4) == 4);
    endpoint.size = 1;
    endpoint.slots[0] = stack(IRON,64);
    failWrite = true;
    int writes = diskWrites;
    exportRun(&level,0,Y,-1);
    std::printf("Full export, no allocations: endpoint %d/64, disk %d/4, writes %d\n",
                 endpoint.slots[0].count,disk.total,diskWrites-writes);
    assert(endpoint.slots[0].count == 64 && disk.total == 4 && diskWrites == writes);
    endpoint.slots[0] = stack(IRON,63);
    exportRun(&level,0,Y,-1);
    assert(endpoint.slots[0].count == 64 && disk.total == 3);
    endpoint.slots[0] = stack(IRON,61);
    exportRun(&level,0,Y,-1);
    assert(endpoint.slots[0].count == 64 && !disk.total);
}

static void carefulExport()
{
    int cases = 0;
    for (int onDisk = 0; onDisk <= 8; ++onDisk) {
        for (int inChest = 0; inChest <= 12; ++inChest) {
            for (int accepts = -1; accepts <= 8; ++accepts) {
                reset(true);
                block(0,Y,-1,V_EXPORTER);
                storageWalk(&level,0,Y,0);
                if (onDisk) assert(apiInsert(&level,IRON,3,onDisk) == onDisk);
                if (inChest) chest.slots[0] = stack(IRON,inChest,3);
                chest.slots[1] = stack(IRON,42,2);
                endpoint.slots[0] = stack(IRON,1,3);
                int before = allocations;
                exportCapacity = accepts < 0 ? 8 : accepts;
                failCopy = accepts < 0;
                failWrite = true;
                exportRun(&level,0,Y,-1);
                int sent = accepts < 0 ? 0 : std::min(accepts,onDisk+inChest);
                int fromChest = std::min(inChest,sent);
                assert(endpoint.slots[0].count == 1+sent && !endpoint.slots[1].item);
                assert(chest.slots[1].count == 42 && chest.slots[0].count == inChest-fromChest);
                assert(disk.total == onDisk-(sent-fromChest) && allocations == before);
                if (inChest > fromChest)
                    assert(chest.slots[0].item == itemById(IRON) && chest.slots[0].aux == 3);
                ++cases;
            }
        }
    }
    reset(true);
    world.erase({0,Y-1,0});
    block(0,Y,-1,V_EXPORTER);
    storageWalk(&level,0,Y,0);
    assert(apiInsert(&level,IRON,1,1) == 1);  // tagged disk, no matching aux
    endpoint.size = 54;
    for (int i=0;i<54;++i) endpoint.slots[i] = stack(IRON,64);
    diskReads = diskWrites = 0;
    exportRun(&level,0,Y,-1);
    assert(!diskReads && !diskWrites);
    for (int i=0;i<54;++i) endpoint.slots[i] = stack(IRON,1);
    exportRun(&level,0,Y,-1);
    assert(diskReads == 1 && !diskWrites);
    std::printf("PASS  %d partial, refused and failed exports from chests and disks, 54 duplicate samples -> one lookup, full -> zero\n",cases);
}

static void diskDebits()
{
    reset(true);
    world.erase({0,Y-1,0});
    storageWalk(&level,0,Y,0);
    assert(apiInsert(&level,IRON,0,12) == 12 && apiInsert(&level,IRON,1,9) == 9);
    ArrayTag *tag = tags.contents;
    int *payload = tag->values;
    int initial = allocations;
    assert(tag->length == 7);
    tags.other = 137;
    failWrite = true;
    assert(apiExtract(&level,IRON,0,12) == 12 && tag->length == 4);
    assert(payload[0] == 1 && payload[1] == IRON && payload[2] == 1 && payload[3] == 9);
    gridRefresh();
    assert(gridStillValid(&screen,&player) && screen.slots[0].count == 9);
    SharedPtr got;
    removeWhole(&got,&screen,0);
    gridApplyChange();
    assert(tags.contents == tag && tag->values == payload && tag->length == 1 && payload[0] == 0);
    assert(tags.other == 137 && allocations == initial && disk.total == 0);
    payload[0] = 2;   // malformed short array: never treat it as free space
    assert(apiInsert(&level,IRON,1,1) == 0 && apiCount(&level,IRON,1) == 0);
    assert(allocations == initial && payload[0] == 2);
}

static void lazyRoute()
{
    reset();
    block(1,Y,0,V_PIPE);
    block(8,Y,0,V_CONTROLLER);
    world[{8,Y-1,0}] = {{}, 54 << 4, &second};
    chest.slots[0] = stack(IRON,8);
    second.slots[0] = stack(IRON,16);
    int ctrl[3];
    for (int i = 0; i < 100; ++i)
        assert(apiRoute(&level,2,Y,0,ctrl) & PIPE_ITEMS);
    assert(lookups == 0 && storageSelection.pending);
    assert(apiCount(&otherLevel,IRON,0) == 0 && lookups == 0);
    assert(apiCount(&level,IRON,0) == 8 && !storageSelection.pending);
    int first = lookups;
    assert(apiCount(&level,IRON,0) == 8 && lookups == first + 1);
    assert(apiRoute(&level,2,Y,0,ctrl) & PIPE_ITEMS);
    assert(apiRoute(&level,9,Y,0,ctrl) & PIPE_ITEMS);
    assert(apiExtract(&level,IRON,0,3) == 3 && second.slots[0].count == 13 && chest.slots[0].count == 8);
    assert(apiRoute(&level,9,Y,0,ctrl) & PIPE_ITEMS);
    storageWalk(&level,0,Y,0);
    assert(apiInsert(&level,IRON,0,1) == 1 && chest.slots[0].count == 9);
    block(1,Y,0,pipez::RF);
    assert(apiRoute(&level,2,Y,0,ctrl) == PIPE_RF && apiCount(&level,IRON,0) == 0);
    assert(apiOpen(&level,0,Y,0,ctrl) == 1 && apiCount(&level,IRON,0) == 9);
    assert(apiOpen(&level,60,Y,0,ctrl) < 0 && apiCount(&level,IRON,0) == 0);
}

static void largeCatalogue()
{
    reset();
    int n = 0;
    std::memset(typeScratch,0,sizeof typeScratch);
    for (int pass = 0; pass < 3; ++pass)
        for (int i = 0; i < MAX_TYPES + 30; ++i)
            countStock(itemById(i / 12 + 1), i % 12, 1, n);
    assert(n == MAX_TYPES);
    for (int i = 0; i < n; ++i)
        assert(types[i].item == itemById(i / 12 + 1) && types[i].aux == i % 12 && types[i].count == 3);
    chest.size = 54;
    for (int i = 0; i < 54; ++i) chest.slots[i] = stack(i + 1,i + 1);
    gridRefresh();
    assert(screen.slots[0].count == 54 && screen.slots[52].count == 2 && !screen.slots[53].item);
    gridScroll(1);
    assert(screen.slots[0].count == 45 && screen.slots[44].count == 1);
    assert(gridStillValid(&screen,&player));
    assert(screen.slots[0].count == 45 && screen.slots[44].count == 1);
}

static void line()
{
    reset();
    world.clear();
    for (int i = 0; i < 32; ++i)
        block(i,Y,8,i == 0 ? V_CONTROLLER : V_UNIVERSAL);
    world[{16,Y-1,8}] = {{},54 << 4,&chest};
    chest.slots[0] = stack(IRON,16);
}

static void lookupBudget()
{
    line();
    int ctrl[3];
    auto machines = [&]() {
        for (int i = 0; i < 16; ++i) {
            assert(apiRoute(&level,2*i,Y,9,ctrl) == PIPE_ALL);
            assert(ctrl[0] == 0 && ctrl[1] == Y && ctrl[2] == 8);
        }
    };
    machines();
    assert(routeStats.misses == 16 && routeStats.reads == blockReads);
    uint32_t first = routeStats.reads, probes = chunkChecks;
    for (int i = 0; i < 20; ++i) {
        ++tick;
        machines();
    }
    assert(routeStats.hits == 320 && routeStats.misses == 16 && lookups == 0);
    uint32_t hot = (routeStats.reads - first) / 20;
    uint32_t checks = (chunkChecks - probes) / 20;
    assert(hot <= 32 && first > hot * 50 && checks < 160);
    assert(apiCount(&level,IRON,0) == 16 && storageStats.misses == 1);
    uint32_t storageCold = storageStats.reads;
    for (int i = 0; i < 16; ++i) {
        chest.slots[0].count = 24 + i;
        assert(apiRoute(&level,2*i,Y,9,ctrl) == PIPE_ALL);
        assert(apiCount(&level,IRON,0) == 24 + i);
    }
    uint32_t storageHot = (storageStats.reads - storageCold) / 16;
    assert(storageStats.hits == 16 && storageHot == 2 && storageCold > 100);
    walk(&level,31,Y,8,1);
    assert(net.nPipes == 31 && net.nDests == 1 && net.dests[0].x == 16);
    uint32_t pullCold = pullStats.reads;
    walk(&level,31,Y,8,1);
    uint32_t pullHot = pullStats.reads - pullCold;
    assert(pullStats.hits == 1 && pullHot == 1 && pullCold > 100);
    uint32_t reads = routeStats.reads, misses = routeStats.misses;
    for (int step = 0; step < 120; ++step) {
        ++tick;
        machines();
    }
    uint32_t sustained = routeStats.reads - reads;
    assert(routeStats.misses > misses && sustained < first * 120 / 10);
    std::printf("32 nodes: 16 machine routes %u -> %u block reads (%u chunk checks), "
                "storage %u -> %u, pull %u -> %u, cache %u B on host, "
                "120 ticks with refreshes %u -> %u reads\n",
                first,hot,checks,storageCold,storageHot,pullCold,pullHot,CACHE_BYTES,first * 120,sustained);
}

// At 65 machines a plain LRU cache holding 64 has no hits at all.
// Match the server tick order, then push well past cache capacity.
static void routePressure()
{
    for (int machines : {63,64,65,71,96,103,128,129,135,159,160,161,192,256,257,320}) {
        reset();
        world.clear();
        for (int i=0;i<machines;++i) {
            int y = Y + (i/32)*5;
            if (i%32 == 0)
                for (int x=0;x<=16;++x)
                    block(x,y,8,x ? V_UNIVERSAL : V_CONTROLLER);
        }
        int ctrl[3];
        for (int pass=0;pass<60;++pass) {
            if (pass==10) routeStats = {};
            for (int phase=0;phase<10;++phase,++tick) {
                for (int i=0;i<machines;++i) {
                    int x=1+(i/2)%16, z=i%2 ? 9 : 7, y=Y+(i/32)*5;
                    if ((x*7+z*13+y)%10 != phase) continue;
                    int result = apiRoute(&level,x,y,z,ctrl);
                    assert(result == PIPE_ALL && ctrl[0]==0 && ctrl[1]==y && ctrl[2]==8);
                }
            }
        }
        unsigned n=routeStats.hits+routeStats.misses;
        assert(n==50u*machines);
        // Each line serves 32 machines. Beyond eight lines the independent
        // scan cache also overflows, so more routes need full refreshes.
        unsigned minimum = machines <= 256 ? 46u : 39u;
        assert(routeStats.hits >= minimum * std::min(machines, 160));
        if (machines <= 160)
            assert(routeStats.reads < 10u*n);
        std::printf("Pressure %d machines %u/%u hits, %u reads, %u checks\n",
            machines,routeStats.hits,n,routeStats.reads,routeStats.probes);
    }
}

static void collisionChains()
{
    reset();
    world.clear();
    std::vector<int> xs;
    const int colliders = MACHINE_SLOTS + 40;
    for (int x=-50000; xs.size()<colliders; ++x) {
        if ((layoutHash(x,Y,8) & 127) || (!xs.empty() && x-xs.back()<4)) continue;
        xs.push_back(x);
        block(x,Y,9,V_CONTROLLER);
    }
    int ctrl[3];
    for (int pass=0;pass<50;++pass) {
        if (pass%10 == 3) networkLeave(nullptr);
        if (pass%10 == 8) tick += 60;
        ++tick;
        for (int i=0;i<colliders;++i) {
            int x = xs[(i+pass)%colliders];
            void *l = i%3 ? (void *)&level : (void *)&otherLevel;
            assert(apiRoute(l,x,Y,8,ctrl)==PIPE_ALL && ctrl[0]==x && ctrl[1]==Y && ctrl[2]==9);
            if ((i+pass)%7 == 0) {
                block(x,Y,9,V_UNIVERSAL);
                assert(!apiRoute(&level,x,Y,8,ctrl));
                block(x,Y,9,V_CONTROLLER);
            }
        }
        int count = 0;
        for (int i=routeHeads[0];i;i=routeNext[i-1]) {
            assert(i<=MACHINE_SLOTS);
            ++count;
            assert(count<=MACHINE_SLOTS);
        }
        assert(count == MACHINE_SLOTS);
    }
    std::printf("PASS  %d colliding route lookups, edits, invalidations, level changes and bounded cache pressure\n",
                50 * colliders);
}

static void layoutEdits()
{
    world.clear();
    layoutChanged(&level);
    {
        int ctrl[] = {-15,-16,-17};
        int8_t faces[6] = {};
        PipePorts p = {};
        auto endpoint = [](int x,int y,int z,int meta) {
            world[{x,y,z}] = {{},(ZM_BLOCK_INDUSTRY << 4) + meta,nullptr};
            BlockPos pos{x,y,z};
            layoutChanged(&level,&pos);
        };
        auto supply = [&](int x) { return apiRouteResources(&level,x,Y,0,ctrl,faces,&p); };
        block(0,Y+1,0,pipez::GAS);
        block(1,Y,0,pipez::GAS);
        block(-1,Y,0,pipez::FLUID);
        block(0,Y,1,pipez::RF);
        endpoint(1,Y+1,0,15);
        endpoint(-2,Y,0,14);
        endpoint(0,Y,2,7);
        assert(!supply(0) && ctrl[0] == -15 && !apiCount(&level,IRON,0));
        assert(p.gas[0].dx==1 && p.gas[0].y==Y+1 && p.gas[0].dz==0);
        assert(p.gas[0].faces==17 && !p.gas[1].faces);
        assert(p.fluid[0].faces==32 && p.fluid[0].dx==-2 && p.power[0].faces==4);
        auto misses = routeStats.misses;
        for (int i=0; i<128; ++i) assert(!supply(0) && p.gas[0].faces==17);
        assert(routeStats.misses==misses);
        auto drill = [](int x,int y,int z) {
            world[{x,y,z}] = {{},(ZM_BLOCK_WORKSHOP << 4) + 10,nullptr};
            BlockPos pos{x,y,z};
            layoutChanged(&level,&pos);
        };
        drill(1,Y,1);                                    // nearer than the cube, still after it
        assert(!supply(0) && p.power[0].faces==4 && p.power[0].dz==2 && p.power[1].faces==16 && p.power[1].dx==1);
        world.erase({1,Y,1});
        BlockPos gone{1,Y,1};
        layoutChanged(&level,&gone);
        assert(!supply(0) && p.power[0].faces==4 && !p.power[1].faces);
        faces[1]=FACE_OFF;
        assert(!supply(0) && p.gas[0].faces==1);
        faces[5]=FACE_RF;
        assert(!supply(0) && !p.gas[0].faces);
        faces[1]=faces[5]=FACE_AUTO;
        endpoint(1,Y+1,0,14);
        assert(!supply(0) && !p.gas[0].faces && !p.fluid[1].faces);
        endpoint(1,Y+1,0,15);
        block(0,Y,2,V_CONTROLLER);
        assert(supply(0)==PIPE_RF && !p.power[0].faces && p.gas[0].faces==17);
        assert(ctrl[0]==0 && ctrl[1]==Y && ctrl[2]==2);
        for (int pass=0; pass<3; ++pass) {
            for (int i=1; i<=48; ++i) {
                if (!pass) endpoint(4*i+1,Y,0,15);
                assert(!supply(4*i) && p.gas[0].faces==16 && p.gas[0].dx==1);
                assert(!p.power[0].faces && !p.fluid[0].faces);
            }
            assert(supply(0)==PIPE_RF && p.gas[0].faces==17 && p.fluid[0].dx==-2);
        }
        puts("PASS  Cube, gas and fluid endpoints, two paths to one tank, 128 hits, 48 banks under pressure");
        world.clear();
        layoutChanged(&level);
    }
    {
        int coord[] = {-15,-16,-17};
        int8_t faces[6] = {};
        block(1,Y,0,pipez::FLUID);
        block(2,Y,0,pipez::SINK);
        auto supply = [&]() { return apiRouteResources(&level,0,Y,0,coord,faces); };
        assert(supply() == PIPE_WATER_SOURCE);
        auto misses = routeStats.misses;
        for (int i=0; i<128; ++i) assert(supply() == PIPE_WATER_SOURCE);
        assert(routeStats.misses == misses);
        assert(!apiRouteSides(&level,0,Y,0,coord,faces) && !apiRoute(&level,0,Y,0,coord));
        assert(coord[0] == -15 && coord[1] == -16 && coord[2] == -17);
        assert(!apiCount(&level,IRON,0));
        faces[5] = FACE_RF;
        assert(!supply());
        faces[5] = FACE_FLUID;
        assert(supply() == PIPE_WATER_SOURCE);
        world.erase({2,Y,0}); // direct source validation also handles missing callbacks
        assert(!supply());
        block(2,Y,0,pipez::SINK);
        block(3,Y,0,V_CONTROLLER); // the sink must not pass a channel through
        assert(supply() == PIPE_WATER_SOURCE);
        block(1,Y,1,V_CONTROLLER);
        assert(supply() == (PIPE_FLUID | PIPE_WATER_SOURCE));
        assert(coord[0] == 1 && coord[1] == Y && coord[2] == 1);
        assert(apiRoute(&level,0,Y,0,coord) == (PIPE_FLUID | PIPE_WATER_SOURCE));
        block(1,Y,0,pipez::RF);
        assert(!supply());
        faces[5] = FACE_AUTO;
        assert(supply() == PIPE_RF);
        block(1,Y,0,V_UNIVERSAL);
        assert(supply() == (PIPE_ALL | PIPE_WATER_SOURCE));
        puts("PASS  Sink, isolated fluid line, face rules, v3/v4 compatibility, 128 cache hits and source removal");
    }
    line();
    int ctrl[3], mask = apiRoute(&level,1,Y,9,ctrl);
    assert(mask == PIPE_ALL);
    int8_t faces[6] = {};
    faces[2] = FACE_OFF;
    assert(apiRouteSides(&level,1,Y,9,ctrl,faces) == 0);
    faces[2] = FACE_INPUT;
    assert(apiRouteSides(&level,1,Y,9,ctrl,faces) == (PIPE_ITEMS | PIPE_NO_PUSH));
    faces[2] = FACE_OUTPUT;
    assert(apiRouteSides(&level,1,Y,9,ctrl,faces) == (PIPE_ITEMS | PIPE_NO_PULL));
    assert(apiRoute(&level,1,Y,9,ctrl) == PIPE_ALL);
    BlockPos unrelated = {256,Y,256};
    uint32_t hits = routeStats.hits;
    layoutChanged(&level,&unrelated);
    assert(apiRoute(&level,1,Y,9,ctrl) == PIPE_ALL && routeStats.hits == hits + 1);

    BlockPos notified = {19,Y,8};
    world[{19,Y+1,8}] = {{},9 << 4,nullptr};
    layoutChanged(&level,&notified);
    assert(apiRoute(&level,1,Y,9,ctrl) == (PIPE_ALL | PIPE_WATER_SOURCE));
    world[{19,Y+1,8}].code |= 1;  // flowing now, even without a notification
    assert(apiRoute(&level,1,Y,9,ctrl) == PIPE_ALL);

    // Invalidate a selected but unused network before its first item operation.
    world.erase({9,Y,8});
    layoutChanged(&level);
    assert(apiCount(&level,IRON,0) == 0 && apiRoute(&level,30,Y,9,ctrl) == 0);
    block(9,Y,8,pipez::RF);
    assert(apiRoute(&level,30,Y,9,ctrl) == PIPE_RF);
    block(9,Y,8,V_UNIVERSAL);
    assert(apiRoute(&level,30,Y,9,ctrl) == PIPE_ALL && ctrl[0] == 0);
    block(0,Y,8,V_UNIVERSAL);
    block(31,Y,8,V_CONTROLLER);
    assert(apiRoute(&level,1,Y,9,ctrl) == PIPE_ALL && ctrl[0] == 31);
    world.erase({31,Y,8});  // no block callback
    assert(apiRoute(&level,1,Y,9,ctrl) == 0);
    block(31,Y,8,V_CONTROLLER);
    assert(apiRoute(&level,1,Y,9,ctrl) == PIPE_ALL);
    world.erase({17,Y,8});  // bypass all callbacks and the sampled links
    tick += 60;
    assert(apiRoute(&level,1,Y,9,ctrl) == 0);
}

static void cacheLifetime()
{
    line();
    int ctrl[3];
    assert(apiRoute(&level,30,Y,9,ctrl) == PIPE_ALL && apiCount(&level,IRON,0) == 16);
    unloaded.insert({1,0});
    assert(apiRoute(&level,1,Y,9,ctrl) == PIPE_ALL && apiCount(&level,IRON,0) == 0);
    assert(apiRoute(&level,30,Y,9,ctrl) == 0);
    unloaded.clear();
    assert(apiRoute(&level,30,Y,9,ctrl) == PIPE_ALL && apiCount(&level,IRON,0) == 16);
    world.erase({13,Y,8});
    assert(apiRoute(&otherLevel,30,Y,9,ctrl) == 0);
    networkLeave(nullptr);  // same level address reused
    assert(apiCount(&level,IRON,0) == 0 && apiRoute(&level,30,Y,9,ctrl) == 0);

    line();
    tick = 100;
    assert(apiRoute(&level,30,Y,9,ctrl) == PIPE_ALL);
    world.erase({13,Y,8});
    tick = 4;
    assert(apiRoute(&level,30,Y,9,ctrl) == 0);
    haveClock = false;
    world[{13,Y,8}] = {{},(PIPE_ID << 4) | V_UNIVERSAL,nullptr};
    assert(apiRoute(&level,30,Y,9,ctrl) == PIPE_ALL);
    world.erase({13,Y,8});
    assert(apiRoute(&level,30,Y,9,ctrl) == 0);

    reset();
    world.clear();
    block(-17,Y,-5,V_CONTROLLER);
    block(-16,Y,-5,V_PIPE);
    assert(apiRoute(&level,-15,Y,-5,ctrl) == PIPE_ITEMS);
    unloaded.insert({-2,-1});
    assert(apiRoute(&level,-15,Y,-5,ctrl) == 0);
    unloaded.clear();
    assert(apiRoute(&level,-15,Y,-5,ctrl) == PIPE_ITEMS);
    // Beyond the bounded chunk list, retain uncached traversal and never
    // publish a layout whose loaded edges could not all be monitored.
    reset();
    world.clear();
    for (int i = 0; i < 192; ++i) block(i,Y,0,i ? V_PIPE : V_CONTROLLER);
    for (int i = 0; i < 2; ++i) {
        storageWalk(&level,0,Y,0);
        assert(snet.nNodes == 192 && storageStats.hits == 0);
    }
    reset();
    world.clear();
    for (int i = 0; i < 96; ++i) block(8*i,Y,0,V_CONTROLLER);
    for (int i = 0; i < 192; ++i) {
        int x = (i % 96) * 8;
        assert(apiRoute(&level,x,Y,1,ctrl) == PIPE_ALL && ctrl[0] == x);
    }
    for (int i = 0; i < 12; ++i) {
        int x = i * 8;
        block(x+1,Y,0,V_UNIVERSAL);
        world[{x+1,Y-1,0}] = {{},54 << 4,&chest};
    }
    for (int i = 0; i < 24; ++i) {
        int x = (i % 12) * 8;
        storageWalk(&level,x,Y,0);
        assert(snet.ctrl.x == x && snet.nStores == 1 && snet.stores[0].x == x + 1);
        walk(&level,x+1,Y,0,2);
        assert(net.nDests == 1 && net.dests[0].x == x + 1);
    }
}

static void endpointBounds()
{
    for (int x : {-100008,100008}) for (int y : {0,1,254,255}) for (int d=0;d<6;++d) {
        int z = -x;
        BlockPos p = {x+DX[d],y+DY[d],z+DZ[d]};
        bool validHeight = p.y >= 0 && p.y <= 255;
        reset();
        world.clear();
        block(x,y,z,V_UNIVERSAL);
        // Deliberately populate invalid neighbours too. Neither walk may
        // wrap a container above the ceiling to the floor or vice versa.
        int id = x < 0 ? 54 : 65535;
        world[{p.x,p.y,p.z}] = {{},id << 4,&chest};
        for (unsigned pass=0;pass<2;++pass) {
            storageWalk(&level,x,y,z);
            walk(&level,x,y,z,0);
            assert(storageStats.hits == pass && pullStats.hits == pass);
            if (!validHeight) {
                assert(!snet.nStores && !net.nDests);
                continue;
            }
            assert(snet.nStores == 1 && net.nDests == 1);
            const Store &s = snet.stores[0];
            const Dest &t = net.dests[0];
            assert(s.x == p.x && s.y == p.y && s.z == p.z && s.face == opposite(d));
            assert(t.x == p.x && t.y == p.y && t.z == p.z && t.face == opposite(d));
        }
        if (!validHeight) continue;
        // Same chunk, beyond even the extra storage check for adjacent IO.
        BlockPos outside = {x+3,y,z};
        layoutChanged(&level,&outside);
        assert(!storageStats.invalidations && !pullStats.invalidations);
        // A change to the high byte alone must be caught without a callback.
        world[{p.x,p.y,p.z}].code = (id ^ 256) << 4;
        storageWalk(&level,x,y,z);
        assert(storageStats.misses == 2 && snet.nStores == 1);
        world.erase({p.x,p.y,p.z});
        layoutChanged(&level,&p);
        assert(storageStats.invalidations == 1 && pullStats.invalidations == 1);
        storageWalk(&level,x,y,z);
        walk(&level,x,y,z,0);
        assert(!snet.nStores && !net.nDests);
    }
    std::puts("PASS  Storage and pull endpoints at world limits, all six faces, full IDs and local edits");
}

static void liveEndpoints()
{
    line();
    storageWalk(&level,0,Y,8);
    second.slots[0] = stack(IRON,29);
    world[{16,Y-1,8}].container = &second;
    storageWalk(&level,0,Y,8);
    assert(storageStats.hits == 1 && apiCount(&level,IRON,0) == 29);
    walk(&level,31,Y,8,1);
    assert(net.nDests == 1);
    masks[{16,Y,8}] = 1;  // the remote pipe now pulls from this chest
    layoutChanged(&level);
    walk(&level,31,Y,8,1);
    assert(net.nDests == 0);
    masks.clear();
    layoutChanged(&level);
    walk(&level,16,Y,8,2);
    assert(net.nDests == 1);
    walk(&level,16,Y,8,1);
    assert(net.nDests == 0);
    block(17,Y-1,8,V_IMPORTER);
    storageWalk(&level,0,Y,8);
    assert(snet.nStores == 0);
    reset(true);
    storageWalk(&level,0,Y,0);
    assert(apiInsert(&level,IRON,0,19) == 19);
    driveOpen = true;
    storageWalk(&level,0,Y,0);
    assert(storageStats.hits == 1 && apiCount(&level,IRON,0) == 0);
    driveOpen = false;
    storageWalk(&level,0,Y,0);
    assert(storageStats.hits == 2 && apiCount(&level,IRON,0) == 19);
}

// Mirror the block callbacks. The workloads below count the same queries,
// face settings and edits used in the server, including the quiet intervals.
static void edited(const BlockPos &p) { layoutChanged(&level,&p); }
static void notified(const BlockPos &pipe, const BlockPos &from) { layoutChanged(&level,&pipe,&from); }
struct Work {
    unsigned calls, walks, reads, chunks;
    void add(const CacheStats &before, const CacheStats &after)
    {
        calls += after.hits + after.misses - before.hits - before.misses;
        walks += after.misses - before.misses;
        reads += after.reads - before.reads;
        chunks += after.probes - before.probes;
    }
    void print(const char *name) const
    {
        std::printf("  %-14s %4u/%4u walks, %6u layout reads, %4u chunk checks\n",
                    name,walks,calls,reads,chunks);
    }
};
struct Cadence {
    Work machines[4], storage[2], pulls[2];
    unsigned reads, chunks;
};
static Cadence regularWork(bool changes)
{
    reset();
    world.clear();
    for (int group = 0; group < 3; ++group) {
        int base = 128 * group;
        for (int i = 0; i < 32; ++i)
            block(base+i,Y,8,i == 0 && group < 2 ? V_CONTROLLER : V_UNIVERSAL);
        if (group < 2) {
            block(base+32,Y,8,V_EXTRACT);
            world[{base+24,Y-1,8}] = {{},54 << 4,group ? &second : &chest};
        }
    }
    world[{32,Y+1,8}] = {{},69 << 4,nullptr};  // lever above the first extractor
    Cadence work = {};
    bool connected = true, extra = false;
    unsigned start = blockReads;
    for (tick = 1; tick <= 600; ++tick) {
        if (changes && tick % 16 == 0) {
            world[{32,Y+1,8}].code ^= 8;
            notified({32,Y,8},{32,Y+1,8});
        }
        if (changes && (tick % 120 == 7 || tick % 120 == 37)) {
            connected = !connected;
            if (connected)
                world[{11,Y,8}] = {{},(PIPE_ID << 4) | V_UNIVERSAL,nullptr};
            else
                world.erase({11,Y,8});
            edited({11,Y,8});
        }
        if (changes && tick % 100 == 51) {
            extra = !extra;
            if (extra)
                world[{18,Y+1,8}] = {{},54 << 4,&endpoint};
            else
                world.erase({18,Y+1,8});
            notified({18,Y,8},{18,Y+1,8});
        }
        chest.slots[0] = stack(IRON,1 + tick % 29);
        second.slots[0] = stack(IRON,1 + tick % 41);
        for (int group = 0; group < 4; ++group) {
            int base = group * 128;
            CacheStats before = routeStats, beforeStorage = storageStats;
            for (int i = 0; i < (group == 2 ? 8 : 16); ++i) {
                int x = base + i * (group == 3 ? 8 : 2);
                if ((tick + x*7 + 9*13 + Y) % 10) continue;
                int ctrl[3];
                int mask = apiRoute(&level,x,Y,9,ctrl);
                bool live = group == 1 || (group == 0 && (connected || x < 11));
                assert(mask == (live ? PIPE_ALL : 0));
                if (!live) continue;
                assert(ctrl[0] == base && ctrl[1] == Y && ctrl[2] == 8);
                if (i % 4 == 0) {
                    int stock = group ? second.slots[0].count : connected ? chest.slots[0].count : 0;
                    assert(apiCount(&level,IRON,0) == stock);
                }
            }
            work.machines[group].add(before,routeStats);
            if (group >= 2) continue;
            work.storage[group].add(beforeStorage,storageStats);
            if (tick % 8) continue;
            int x = base + 32;
            bool stopped = false;
            for (int d = 0; d < 6 && !stopped; ++d) {
                State *s = stateAt(&level,x+DX[d],Y+DY[d],8+DZ[d]);
                stopped = s && pipez::stopSignal(s->code);
            }
            if (stopped) continue;
            before = pullStats;
            walk(&level,x,Y,8,63);
            assert(net.nDests == (group || !extra ? 1 : 2));
            work.pulls[group].add(before,pullStats);
        }
    }
    work.reads = blockReads - start;
    work.chunks = chunkChecks;
    std::printf("600 ticks, %s: %u total state reads, %u chunk checks\n",
                changes ? "edits + lever" : "stable",work.reads,work.chunks);
    work.machines[0].print("machines A");
    work.machines[1].print("machines B");
    work.machines[2].print("no controller");
    work.machines[3].print("isolated");
    work.storage[0].print("storage A");
    work.storage[1].print("storage B");
    work.pulls[0].print("pull A");
    work.pulls[1].print("pull B");
    return work;
}

static void realCadence()
{
    Cadence stable = regularWork(false);
    Cadence active = regularWork(true);
    assert(stable.machines[0].calls == 960 && active.machines[2].calls == 480);
    assert(stable.pulls[0].calls == 75 && active.pulls[0].calls < 75 && active.pulls[1].calls == 75);
    // The same workload before local invalidation and shared observations:
    // 151,150 reads stable, 260,319 with edits. Include every actual mock
    // state read in the budget, including the lever and live endpoints.
    assert(stable.reads < 65000 && active.reads < 100000);
    assert(stable.machines[2].reads < 12000 && stable.machines[3].reads < 800);
    for (int i = 1; i < 4; ++i)
        assert(stable.machines[i].reads == active.machines[i].reads &&
               stable.machines[i].walks == active.machines[i].walks);
    assert(stable.pulls[1].reads == active.pulls[1].reads);
    assert(stable.storage[1].reads == active.storage[1].reads);
}

static void sharedObservations()
{
    // A second machine rechecks the interior just as the first one's
    // observation expires. The first must still check its own six ports.
    for (int change = 0; change < 3; ++change) {
        line();
        int ctrl[3];
        assert(apiRoute(&level,2,Y,9,ctrl) == PIPE_ALL);
        assert(apiRoute(&level,30,Y,9,ctrl) == PIPE_ALL);
        tick = 26;
        assert(apiRoute(&level,2,Y,9,ctrl) == PIPE_ALL);
        if (change == 1)
            world[{2,Y,10}] = {{},(PIPE_ID << 4) | V_CONTROLLER,nullptr};
        if (change == 2)
            world[{18,Y,8}].code = (PIPE_ID << 4) | pipez::RF;
        tick = 1 + 40 + (layoutHash(2,Y,9) & 15);
        assert(apiRoute(&level,30,Y,9,ctrl) == (change == 2 ? PIPE_RF : PIPE_ALL));
        unsigned misses = routeStats.misses;
        assert(apiRoute(&level,2,Y,9,ctrl) == PIPE_ALL);
        assert(ctrl[0] == (change == 1 ? 2 : 0));
        assert(routeStats.misses == misses + (change != 0));
    }
}

static void localEdits()
{
    line();
    int ctrl[3];
    assert(apiRoute(&level,30,Y,9,ctrl) == PIPE_ALL);
    block(11,Y+8,8,V_PIPE);  // same chunk but outside the queried vertical range
    assert(apiCount(&level,IRON,0) == 16);
    block(11,Y,13,V_PIPE);   // outside the queried sides
    assert(apiExtract(&level,IRON,0,1) == 1);
    assert(apiRoute(&level,30,Y,9,ctrl) == PIPE_ALL && routeStats.misses == 1);
    walk(&level,31,Y,8,1);
    masks[{16,Y,8}] = 1;
    pullChanged(&level,{16,Y,8});
    walk(&level,31,Y,8,1);
    assert(net.nDests == 0 && pullStats.misses == 2);
    assert(apiCount(&level,IRON,0) == 15 && storageStats.misses == 1);
    assert(apiRoute(&level,30,Y,9,ctrl) == PIPE_ALL && routeStats.misses == 1);
    world.erase({17,Y,8});
    edited({17,Y,8});
    assert(apiExtract(&level,IRON,0,1) == 0);
    assert(apiRoute(&level,30,Y,9,ctrl) == 0);

    // A disconnected machine must notice a new first hop on a chunk edge,
    // plus the full set of upgrades when masks are changed and then removed.
    reset();
    world.clear();
    assert(apiRoute(&level,15,Y,2,ctrl) == 0);
    block(16,Y,2,V_CONTROLLER);
    assert(apiRoute(&level,15,Y,2,ctrl) == PIPE_ALL);
    int8_t sides[6] = {};
    sides[5] = FACE_GAS;
    assert(apiRouteSides(&level,15,Y,2,ctrl,sides) == PIPE_GAS);
    assert(apiRoute(&level,15,Y,2,ctrl) == PIPE_ALL);
    world.erase({16,Y,2});
    edited({16,Y,2});
    assert(apiRoute(&level,15,Y,2,ctrl) == 0);
}
#include "craft_storage_tests.inc"
} // namespace

#include "grid_order.inc"

#include "refused.inc"

// Data 14 and 15 are a Waystone. It must never act as a free Storage Cable.
static void waystoneIsNoCable()
{
    for (int data = 14; data <= 15; ++data) {
        reset();
        block(1,Y,0,data);
        block(2,Y,0,V_CABLE);
        storageWalk(&level,0,Y,0);
        for (int i = 0; i < snet.nNodes; ++i) assert(snet.nodes[i].x < 1);
        assert(!isNetAt(&level,1,Y,0) && apiOpen(&level,1,Y,0,nullptr) == -1);
        for (int pipe : {0,1,2,3,4,5,6,9}) assert(!pipez::joins(pipe,(PIPE_ID << 4) | data));
    }
    reset();
    block(1,Y,0,V_CABLE);
    storageWalk(&level,0,Y,0);
    assert(inList(snet.nodes,snet.nNodes,1,Y,0));
    std::puts("PASS  a Waystone joins no pipe, cable or storage network");
}

#include "full_storage.inc"
int main()
{
    fullStorage();
    waystoneIsNoCable();
    refusedDeposits();
    quickCraftTests();
    gridScale();
    for (int id : {1020,219,1030,276}) taggedItems(id);
    slotGuards();
    for (int n = 0; n <= 12; ++n) {
        withdrawal(n,false);
        withdrawal(n,true);
    }
    splitAndDisconnect();
    plainTransfers();
    exportAtCapacity();
    carefulExport();
    diskDebits();
    lazyRoute();
    largeCatalogue();
    lookupBudget();
    routePressure();
    collisionChains();
    layoutEdits();
    cacheLifetime();
    endpointBounds();
    liveEndpoints();
    realCadence();
    sharedObservations();
    localEdits();
    std::puts("Pipez storage: tags, Grid withdrawals, disks, I/O and lazy routes passed");
}
