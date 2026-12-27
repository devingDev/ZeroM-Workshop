// The game's inventory codec is replaced by an in-memory value copy. The record
// ownership, save/clone/load paths, versioning and migration decisions are real.
namespace persistence {
static void *gameNew(size_t size) { return std::malloc(size); }
static void dispose(void *p) { std::free(p); }
#define sceClibMemset std::memset
#include "../src/save_index.h"
#undef sceClibMemset
struct SharedPtr { void *ptr; };
struct Tag {
    std::map<std::u16string, Tag *> children;
    std::map<std::u16string, std::vector<int>> arrays;
    Slot slots[MAX_EXTRA] = {};
    ~Tag() { for (auto &entry : children) delete entry.second; }
};
static void *tagOf(void *parent, const char16_t *name) { return static_cast<Tag *>(parent)->children[name]; }
static void put(void *parent, const char16_t *name, void *child) {
    static_cast<Tag *>(parent)->children[name] = static_cast<Tag *>(child);
}
static void putInts(void *parent, const char16_t *name, const int *d, unsigned n) {
    static_cast<Tag *>(parent)->arrays[name].assign(d, d + n);
}
static const int *ints(void *parent, const char16_t *name, unsigned &count) {
    auto &values = static_cast<Tag *>(parent)->arrays[name];
    count = values.size();
    return values.empty() ? nullptr : values.data();
}
static bool isCompound(void *) { return true; }
static void releaseExtra(Upgrades &u) { delete[] static_cast<Slot *>(u.extra); u.extra = nullptr; }
static void *saveInventory(Upgrades *u) {
    Tag *tag = new Tag;
    if (u->extra)
        std::memcpy(tag->slots, u->extra, sizeof tag->slots);
    return tag;
}
static void loadInventory(void *child, Upgrades *u) {
    u->extra = new Slot[MAX_EXTRA];
    std::memcpy(u->extra, static_cast<Tag *>(child)->slots, MAX_EXTRA * sizeof(Slot));
}
static void copySlots(const Upgrades *src, Upgrades *dst) {
    std::memcpy(dst->extra, src->extra, MAX_EXTRA * sizeof(Slot));
}
static void *allocateSlots(Upgrades *u) { return u->extra = new Slot[MAX_EXTRA](); }
static void *original(void *, void *arg = nullptr) { return arg; }
#define extrasOf allocateSlots
#define ZEROM_NEXT(fn, ref, ...) original(__VA_ARGS__)
struct SavedPosition { int x, y, z; };
static SavedPosition savedPosition(void *) { return {-210,150,196}; }
#include "../src/save_hooks.inc"
#undef ZEROM_NEXT
#undef extrasOf

static void testFaces()
{
    FrontIndex index = {};
    MachineFront predicted = {}, server = {}, other = {};
    for (int f = 2; f <= 5; ++f) {
        index.publish(predicted, 8 + f, -16, 140, 22);
        assert(index.face(0, -16, 140, 22) == f);
        index.publish(server, 8 + f, -16, 140, 22);
        index.remove(predicted);
        assert(index.face(0, -16, 140, 22) == f);
        assert(index.face(-1, -16, 140, 22) == (f == 2 ? 2 : 5));
        index.publish(other, 5, -16, 140, 22);
        assert(index.face(-1, -16, 140, 22) == 5);
        assert(index.face(0, -16, 140, 22) == f);
    }
    // A client with the same saved orientation may be the first to leave.
    index.publish(predicted, 13, -16, 140, 22);
    index.remove(predicted);
    assert(server.linked && index.face(0, -16, 140, 22) == 5);
    index.publish(predicted, 13, -16, 140, 22);
    MachineFront rotated = {};
    index.publish(rotated, 11, -16, 140, 22);
    assert(!server.linked && !predicted.linked && index.face(0,-16,140,22) == 3);
    index.publish(server, 10, -16, 140, 22);
    assert(!rotated.linked && index.face(0,-16,140,22) == 2);
    index.clear();
    assert(!other.linked && !server.linked && !predicted.linked);
    // Same hash and coordinates in three dimensions. Preserve independence
    // through removals, even when adjacent entries collide.
    MachineFront entries[2048] = {};
    for (int i=0; i<2048; ++i)
        index.publish(entries[i], 8*(i%3) + 2 + i%4, (i/3)%64-32, 95, i/192-4);
    for (int i=0; i<2048; ++i) {
        assert(index.face(i%3-1, (i/3)%64-32, 95, i/192-4) == 2 + i%4);
        index.remove(entries[i]);
        assert(index.face(i%3-1, (i/3)%64-32, 95, i/192-4) == 2);
    }
    for (int code=-1; code<257; ++code)
        assert(FrontIndex::valid(code) == (code>=0 && code<24 && (code&7)>=2 && (code&7)<=5));
    puts("PASS  machine fronts, prediction, replacement, collision and removal at 2048 locations across 3 dimensions");
}

// Quest order can change across versions. Exercise every individual save bit
// as well as prior releases that only wrote one or two arrays.
static void testJournalSave()
{
    uint64_t world[2] = {0, 1}, other[2] = {0, 1};
    auto roundTrip = [&](WorkshopMarks marks) {
        Tag nbt;
        World *current = records->worlds.get(world, true);
        current->milestones = marks;
        worldCopyHook(other, world);
        current->milestones = 0;
        worldSaveHook(other, &nbt);
        worldDestroyHook(other);
        auto verify = [&](const char16_t *name, int value) {
            if (value) {
                const auto &saved = nbt.arrays.at(name);
                assert(saved.size() == 1 && saved.front() == value && saved.front() > 0);
            } else {
                assert(!nbt.arrays.count(name));
            }
        };
        verify(u"ZmWorkshop", marks & 0x7fffffff);
        verify(u"ZmWorkshopPlus", (marks >> 31) & 1);
        verify(u"ZmWorkshopMore", marks >> 32);
        worldLoadHook(world, &nbt);
        assert(records->worlds.get(world, false)->milestones == marks);
    };
    roundTrip(0);
    roundTrip(0x1fffff);   // original 17 quests
    roundTrip(0x7fffffff);
    roundTrip(UINT32_MAX); // old journal plus the wireless suit
    roundTrip(UINT64_C(0x1fffffffffffffff)); // W36
    roundTrip(UINT64_C(0x3fffffffffffffff)); // W37
    roundTrip(WORKSHOP_ALL);
    for (WorkshopMarks bit = 1; bit <= WORKSHOP_ALL; bit <<= 1) roundTrip(bit);
    Tag malformed;
    malformed.arrays[u"ZmWorkshop"] = {Q_GRID};
    malformed.arrays[u"ZmWorkshopPlus"] = {1};
    // All 31 positive bits are now in use. The next bit is the sign bit.
    for (auto bits : {std::vector<int>{}, {0}, {-1}, {1, 2}, {INT32_MIN}}) {
        malformed.arrays[u"ZmWorkshopMore"] = bits;
        worldLoadHook(world, &malformed);
        assert(records->worlds.get(world, false)->milestones == (Q_GRID | Q_WIRELESS));
    }
    malformed.arrays[u"ZmWorkshop"] = {-1};
    malformed.arrays[u"ZmWorkshopPlus"] = {2};
    malformed.arrays[u"ZmWorkshopMore"] = {1};
    worldLoadHook(world, &malformed);
    assert(records->worlds.get(world, false)->milestones == Q_CABLE);
    worldDestroyHook(world);
    printf("PASS  Journal save migration, clone isolation, %d individual flags, malformed arrays\n",
           __builtin_popcountll(WORKSHOP_ALL));
}

static void testResourceSaves() {
    int a, b, copy, cube;
    Tag savedTank, savedCube;
    NetEnergy net = {};
    net.energy=399000;
    net.hydrogen=2000;
    net.oxygen=1000;
    Upgrades *gas = records->machines.get(&a,true);
    Upgrades *fluid = records->machines.get(&b,true);
    for (int i=0; i<10; ++i) {
        balanceReserve(gas->reserve.hydrogen,net.hydrogen);
        balanceReserve(gas->reserve.oxygen,net.oxygen);
    }
    assert(net.hydrogen==667 && net.oxygen==334);
    assert(gas->reserve.hydrogen==1333 && gas->reserve.oxygen==666);
    fluid->reserve.water=742;
    net.water=258;
    uint32_t now=0xfffffffc;
    TankIndex &tanks=records->tanks;
    tanks.update(*gas,true,&net,now);
    tanks.update(*fluid,false,&net,now);
    auto r=tanks.totals(&net,now+IO_DELAY);
    assert(r.hydrogen==2000 && r.oxygen==1000 && r.water==1000 && r.energyFE==159600);
    assert(r.gasTanks==1 && r.fluidTanks==1 && r.gasCapacity==24000 && r.waterCapacity==24000);
    auto stale=tanks.totals(&net,now+IO_DELAY+1);
    assert(stale.gasCapacity==8000 && !stale.fluidTanks && stale.hydrogen==667);
    SharedPtr clone = {&copy};
    cloneHook(&clone,&a);
    assert(!records->machines.get(&copy,false)->tankLink);
    assert(tanks.totals(&net,now).hydrogen==2000);
    saveHook(&copy,&savedTank);
    forget(&copy);
    forget(&a);
    assert(tanks.totals(&net,now).gasCapacity==8000);
    loadHook(&a,&savedTank);
    gas=records->machines.get(&a,false);
    assert(!gas->tankLink && gas->reserve.hydrogen==1333);
    tanks.update(*gas,true,&net,now);
    assert(tanks.totals(&net,now).oxygen==1000);
    tanks.disconnect(&net);
    assert(!tanks.totals(&net,now).gasTanks && !tanks.totals(&net,now).fluidTanks);
    forget(&a);
    forget(&b);
    assert(!tanks.head);
    Upgrades *power=records->machines.get(&cube,true);
    power->work=18;
    power->cubeRemainder=2449;
    saveHook(&cube,&savedCube);
    loadHook(&cube,&savedCube);
    power=records->machines.get(&cube,false);
    assert(power->work*PACKET_J + power->cubeRemainder==47449);
    for (auto v : {std::vector<int>{}, {-1}, {PACKET_J}, {2499,1}}) {
        savedCube.children.at(u"ZmMek")->arrays[u"CubeJ"]=v;
        loadHook(&cube,&savedCube);
        power=records->machines.get(&cube,false);
        assert(power->work==18 && !power->cubeRemainder);
    }
    forget(&cube);
    puts("PASS  Network 2000 / 24000 H2, controller 667 + tank 1333, clone, unload, link expiry, cube joule save");
}

static void testSaveHooks() {
    testFaces();
    Records store = {};
    records = &store;
    testJournalSave();
    testResourceSaves();
    int live, clone, vanilla;
    Tag save, furnace;
    loadHook(&vanilla, &furnace);
    saveHook(&vanilla, &furnace);
    assert(!tagOf(&furnace, u"ZmMek"));
    destroyHook(&vanilla, nullptr);
    auto *u = store.machines.get(&live, true);
    allocateSlots(u);
    addToSlot(u->extra, 0, itemById(SPEED_UPGRADE), 0, 8);
    addToSlot(u->extra, 9, itemById(WOOL), 4, 1);
    addToSlot(u->extra, LANE_IN, itemById(296), 0, 13);
    addToSlot(u->extra, LANE_OUT + 6, itemById(BIO_FUEL), 0, 5);
    store.fronts.publish(u->front, 11, -210, 150, 196);
    assert(store.fronts.face(0, -210, 150, 196) == 3);
    u->lane[0] = 41;
    SharedPtr out = {&clone};
    cloneHook(&out, &live);
    assert(!store.machines.get(&clone, false)->front.linked);
    assert(u->front.linked);
    takeFromSlot(u->extra, 0, 8);
    takeFromSlot(u->extra, LANE_IN, 1);
    u->lane[0] = 67;
    saveHook(&clone, &save);
    destroyHook(&clone, nullptr);
    assert(!store.machines.get(&clone, false));
    for (int i = 0; i < 3; ++i) {
        loadHook(&live, &save);
        u = store.machines.get(&live, false);
        assert(u && !u->legacy && u->lane[0] == 41);
        assert(u->front.linked && store.fronts.face(0, -210, 150, 196) == 3);
        assert(readSlot(u->extra, 0).count == 8 && readSlot(u->extra, 9).aux == 4);
        assert(readSlot(u->extra, LANE_IN).count == 13 && readSlot(u->extra, LANE_OUT + 6).count == 5);
    }
    forget(&live);
    assert(store.fronts.face(0, -210, 150, 196) == 2);
    Tag empty;
    store.machines.get(&live, true);
    saveHook(&live, &empty);
    loadHook(&live, &empty);
    u = store.machines.get(&live, false);
    assert(!u->legacy && !readSlot(u->extra, 0).item);
    assert(!u->front.linked && !u->front.code);
    destroyHook(&live, nullptr);

    uint64_t world[2] = {0,1}, other[2] = {0,1};
    Tag snapshot;
    store.worlds.get(world, true)->pools[0] = {true, 0, 1, 2, 3, 2000, 90, 45};
    store.worlds.get(world,false)->milestones = 0x80000104u;
    World *settings = store.worlds.get(world,false);
    assert(settings->rule(0,1,64,2,35)==35 && settings->rule(-1,1,64,2,0)==0);
    waystone::Table &stones = settings->waystones;
    assert(stones.add(0,5,64,-9)==0 && stones.add(-1,5,64,-9)==1);
    stones.rename(1,2);
    assert(settings->torches.add(0,-300,70,41) && settings->torches.add(-1,8,99,8));
    const int fell[5] = {1,-1,40,12,-77};
    for (int i=0;i<5;++i) settings->death[i] = fell[i];
    int cube = 7230;
    assert(settings->wireless.pair(1,{38,143,-19},cube) && !cube);
    worldCopyHook(other, world);
    assert(settings->wireless.unpair(1,{38,143,-19},cube) && cube == 7230);
    stones.remove(0,5,64,-9);
    settings->torches.drop(0);
    settings->death[0] = 0;
    settings->rule(0,1,64,2,-2);
    store.worlds.get(world,false)->milestones = 0;
    store.worlds.get(world, false)->pools[0].energy = 1;
    worldSaveHook(other, &snapshot);
    assert(snapshot.arrays[u"ZmWorkshop"].at(0) == 0x104);
    assert(snapshot.arrays[u"ZmWorkshopPlus"].at(0) == 1);
    worldDestroyHook(other);
    worldLoadHook(world, &snapshot);
    settings = store.worlds.get(world,false);
    assert(settings->wireless.at(1,{38,143,-19}) && settings->wireless.stored == 7230);
    assert(settings->milestones == 0x80000104u && settings->pipeCount==2);
    assert(settings->waystones.count==2 && settings->waystones.find(0,5,64,-9)==0 &&
           settings->waystones.stones[1].dim==-1 && settings->waystones.stones[1].name==2);
    assert(snapshot.arrays[u"ZmWaystones"].size()==13);
    assert(settings->torches.count==2 && settings->torches.find(0,-300,70,41)==0 && settings->torches.guard(-1,0,0)==1 && snapshot.arrays[u"ZmTorches"].size()==9);
    assert(snapshot.arrays[u"ZmDeath"].size()==4 && !std::memcmp(settings->death,fell,sizeof fell));
    snapshot.arrays[u"ZmDeath"][0] = 7;                 // damaged or missing: no marker
    uint64_t third[2] = {0,1};
    worldLoadHook(third,&snapshot);
    assert(!store.worlds.get(third,false)->death[0]);
    worldDestroyHook(third);
    snapshot.arrays.erase(u"ZmDeath");
    worldLoadHook(third,&snapshot);
    assert(!store.worlds.get(third,false)->death[0]);
    worldDestroyHook(third);
    assert(settings->rule(0,1,64,2,-1)==35 && settings->rule(-1,1,64,2,-1)==0);
    assert(settings->rule(0,1,64,2,-2)==-1 && settings->pipeCount==1);
    for (int n=1;n<PIPE_LIMIT;++n) assert(settings->rule(0,n,40,1,1)==1);
    assert(settings->rule(0,0,40,1,1)==-1 && settings->rule(0,1,40,1,32)==32);
    NetEnergy &net = store.worlds.get(world, false)->pools[0];
    assert(net.energy == 2000 && net.hydrogen == 90 && net.oxygen == 45);
    worldDestroyHook(world);
    records = nullptr;
    puts("PASS  save clone isolation, repeated reload, empty replacement, vanilla furnace, network snapshot");
}
}
