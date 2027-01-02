#include "../../common/include/workshop_ids.h"
// The game supplies world reads, player state and permission-aware harvests.
// Exercise the actual Extras hook, survey, job ownership and tick schedule.
#include <algorithm>
#include <array>
#include <cmath>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <vector>
#include "../src/tree_felling.h"

using tree::Pos;
using Cell = std::array<int,3>;
static Cell cell(const Pos &p) { return {{p.x,p.y,p.z}}; }
static Pos root;
static Pos at(int x, int y, int z) { return {root.x+x,root.y+y,root.z+z}; }
static std::map<Cell,int> blocks;
static std::set<Cell> denied;
static std::set<std::pair<int,int>> unloaded;
static int calls, drops, reads, queries, uses, lastResult, lastCount, lastCut;
static uint32_t tick;
static bool enabled, rejectQueue, missingSource, harvestable;
static int damage, maxDamage;
enum { SCE_CTRL_DOWN = 0x40 };
static uint32_t buttons;

template<class T> struct GameSharedPtr { T *ptr; void *ctrl; };
struct ServerPlayer;
struct Level {
    std::vector<ServerPlayer *> list;
    std::vector<ServerPlayer *> &players() { return list; }
} level, otherLevel;
static int mode, otherMode, survival, creative, inventory, stack, control, tool;
static int quantity, selected;
static void *gameType;
static GameSharedPtr<void> slots[9];
struct ServerPlayer {
    bool alive, sneak, sleeping;
    void *gameMode;
    Level *world;
    double x;
    bool isAlive() { return alive; }
    bool isSneaking() { return sneak; }
    bool isSleeping() { return sleeping; }
    void *GetGameMode() { return gameMode; }
    Level *getLevel() { return world; }
    double getX() { return x; }
    double getY() { return root.y; }
    double getZ() { return root.z; }
} player, otherPlayer;

static bool hasChunk(void *, int x, int z)
{
    ++queries;
    return !unloaded.count({x,z});
}
static void *table[10], **source = table;
static void *chunks(Level *l)
{
    assert(l == &level);
    return missingSource ? nullptr : &source;
}
static void *readState(Level *l, const Pos *p)
{
    assert(l == &level && unsigned(p->y) < 256);
    assert(!unloaded.count({p->x >> 4,p->z >> 4}));
    ++reads;
    return &blocks[cell(*p)];
}

using Task = void (*)(void *);
static Task pending;
static int queue(Task task, void *)
{
    assert(!pending);
    if (rejectQueue) return -1;
    pending = task;
    return 0;
}
static void *install(uint32_t fn, const void *)
{
    assert(fn == 0x8185A1AE);
    return &mode;
}
static struct Loader {
    ServerPlayer *Server;
    int (*runOnServerTick)(Task,void *);
    void *(*hookGameFunction)(uint32_t,const void *);
    uint32_t apiVersion;
    uint32_t (*getButtons)();
} loader = {&player,queue,install,9,[] { return buttons; }}, *zm = &loader;

static bool canDestroy(void *who, void *state)
{
    assert(who == &player && *static_cast<int *>(state) > 0);
    return harvestable;
}

namespace zitems {
static const uint32_t ITEM_MAX_DAMAGE = 0x14;
static void init(Loader *api) { assert(api == zm); }
static void *gameData(uint32_t address)
{
    static void *ptr = &survival;
    assert(address == 0x81DA5908);
    return &ptr;
}
static int itemIdOf(void *item) { assert(item == &tool); return tool; }
template<class T> static T gameFn(uint32_t fn);
template<> decltype(&readState) gameFn(uint32_t fn) { assert(fn == 0x8126A50A); return readState; }
template<> decltype(&chunks) gameFn(uint32_t fn) { assert(fn == 0x81279536); return chunks; }
template<> decltype(&canDestroy) gameFn(uint32_t fn) { assert(fn == 0x813353B8); return canDestroy; }
template<class T> static T field(void *p,int off);
template<> void *field(void *p,int off)
{
    if (p == &mode && off == 8) return gameType;
    if (p == &mode && off == 0xC) return &level;
    if (p == &mode && off == 0x10) return &player;
    if (p == &player && off == 0x60C) return &inventory;
    assert(p == &stack && off == 0x10);
    return &tool;
}
template<> GameSharedPtr<void> *field(void *p,int off)
{
    assert(p == &inventory && off == 4);
    return slots;
}
template<> int field(void *p,int off)
{
    if (p == &inventory && off == 0x80) return selected;
    if (p == &tool && off == 0x14) return maxDamage;
    if (p == &stack && off == 0x1C) return damage;
    assert(off == 8);
    if (p == &stack) return quantity;
    return *static_cast<int *>(p);
}
template<> uint32_t field(void *p,int off) { assert(p == &mode && off == 0x28); return tick; }
template<> uint8_t field(void *p,int off) { assert(p == &level && off == 0x170); return 0; }
}
static void dropped(const Pos *p);
static int harvest(void *gm,const Pos *p)
{
    assert(gm == &mode);
    ++calls;
    if (denied.count(cell(*p))) return 0;
    int &key = blocks[cell(*p)];
    assert(key && quantity > 0 && uses > 0);
    ++drops;
    dropped(p);
    if (!--uses) quantity = 0;
    key = 0;
    return 1;
}
static void report(const char *,int,int,int,int cut,int count,int result)
{
    lastResult = result;
    lastCount = count;
    lastCut = cut;
}
enum { F_TREE, F_VEIN };
static bool featureEnabled(int) { return enabled; }
#define LOG report
#define ZEROM_NEXT(fn,ref,gm,p) harvest(gm,p)
#include "../src/tree.inc"
#undef ZEROM_NEXT
#undef LOG

// Every drop of a vein is at the player's feet. Logs and single blocks stay where they were.
static int gathered;
static void dropped(const Pos *p)
{
    const Pos *to = vein::landing(&level,p);
    int elsewhere = 0;
    assert(vein::landing(&elsewhere,p) == p);
    if (!vein::job.queued) { assert(to == p); return; }
    assert(to != p && to->x == int(std::floor(player.getX())) && to->z == int(std::floor(player.getZ())) &&
           to->y == int(std::floor(player.getY() + 0.2)));
    ++gathered;
}

static void start(int axe = 258, int x = 0, int y = 64, int z = 0)
{
    assert(!pending && !tree::job.queued);
    blocks.clear(); unloaded.clear(); denied.clear();
    root = {x,y,z};
    loader.Server = &player;
    player = {true,false,false,&mode,&level,x + 0.5};
    level.list = {&player};
    gameType = &survival;
    tool = axe;
    selected = 0;
    slots[0] = slots[1] = {&stack,&control};
    tick = UINT32_MAX - 2;
    quantity = 1;
    uses = 1000;
    enabled = true;
    rejectQueue = missingSource = false;
    harvestable = true;
    damage = maxDamage = 0;
    calls = drops = reads = queries = 0;
    lastResult = lastCount = lastCut = -1;
}
static int &block(int x,int y,int z) { return blocks[cell(at(x,y,z))]; }
static void crown(int type,int x,int y,int z)
{
    int leaves = ((type >> 4) == 17 ? 18 : 161) * 16 + (type & 3);
    for (int dx = -1; dx <= 1; ++dx)
        for (int dz = -1; dz <= 1; ++dz)
            block(x+dx,y+1,z+dz) = leaves | (dx ? 8 : 0);
}
static constexpr int OAK = 17*16, SPRUCE = OAK+1, BIRCH = OAK+2, JUNGLE = OAK+3;
static constexpr int ACACIA = 162*16, DARK = ACACIA+1;
static void trunk(int wood = OAK,int height = 5,int x = 0,int z = 0)
{
    block(x,-1,z) = 3 * 16;
    for (int y = 0; y < height; ++y) block(x,y,z) = wood;
}
static void oak(int height = 5) { trunk(OAK,height); crown(OAK,0,height-1,0); }
static void chop() { assert(tree::destroyBlock(&mode,&root) == 1); }
static void runTick()
{
    assert(pending && tree::job.queued);
    Task fn = pending;
    pending = nullptr;
    ++tick;
    int before = calls;
    queries = reads = 0;
    fn(nullptr);
    assert(queries <= 4);
    assert(reads <= tree::SURVEY_PER_TICK*26 + tree::CUTS_PER_TICK*7 + 1);
    assert(calls-before <= tree::CUTS_PER_TICK);
}
static void drain()
{
    int budget = tree::MAX_LOGS/tree::SURVEY_PER_TICK + tree::MAX_LOGS/tree::CUTS_PER_TICK;
    while (pending) {
        assert(budget-- > 0);
        runTick();
    }
    assert(!tree::job.queued);
}
static void expectTree(int n)
{
    chop(); drain();
    assert(lastResult == tree::Complete && lastCount == n && lastCut == n);
    assert(drops == n && calls == n && uses == 1000 - n);
    // Foliage stays in place for native decay.
    int leafCount = 0;
    for (const auto &p : blocks) if (p.second >> 4 == 18 || p.second >> 4 == 161) ++leafCount;
    assert(leafCount >= 4);
}
static void expectSingle()
{
    chop(); drain();
    assert(drops == 1 && calls == 1 && lastResult != tree::Complete);
}

#include "tree_shapes.inc"
#include "vein.inc"

static void testSurveyCache()
{
    struct Samples {
        int calls;
        bool unloaded;
        int read(const Pos &p) {
            ++calls;
            if (unloaded) return -1;
            return ((p.y + 3 * p.x + 11 * p.z) & 4095) | 0x1000;
        }
    } world = {};
    tree::SurveyCache cache = {};
    const Pos anchor = {-17,64,15};
    int positions = 0;
    for (int y=-1; y<=tree::HEIGHT; ++y)
        for (int x=-tree::RADIUS-1; x<=tree::RADIUS+1; ++x)
            for (int z=-tree::RADIUS-1; z<=tree::RADIUS+1; ++z) {
                int expected = world.read({anchor.x+x,anchor.y+y,anchor.z+z});
                int calls = world.calls;
                assert(cache.read(world,anchor,x,y,z) == expected);
                assert(cache.read(world,anchor,x,y,z) == expected);
                assert(world.calls == calls+1);
                ++positions;
            }
    world.unloaded = true;
    assert(cache.read(world,anchor,0,1,0) == -1);
    world.unloaded = false;
    assert(cache.read(world,anchor,0,1,0) >= 0);

    auto measure = [](int logs) {
        chop();
        int total = reads;
        while (pending) { runTick(); total += reads; }
        assert(lastResult == tree::Complete && drops == logs && uses == 1000-logs);
        return total;
    };
    start(); oak();
    int small = measure(5);
    start(279,-16,65,15);
    trunk(JUNGLE,31); trunk(JUNGLE,30,1); trunk(JUNGLE,30,0,1); trunk(JUNGLE,30,1,1);
    crown(JUNGLE,0,30,0);
    int large = measure(121);
    // Measured before the local cache, including live checks on each cut.
    assert(small <= 158*2/3 && large <= 2862*2/3);
    std::printf("PASS  %d survey coordinates, 5 logs 158 -> %d world reads, 121 logs 2862 -> %d\n",
                positions,small,large);
}

int main()
{
    table[9] = reinterpret_cast<void *>(hasChunk);
    assert(tree::install());
    testVeins();
    testSurveyCache();
    int forks = testForks(), broad = testBroadTrunks();
    int jungle = testJungleBranches(), oakBranches = testOakBranches();
    std::printf("PASS  full harvest and tool wear on %d acacia, %d dark oak, %d jungle and %d oak shapes\n",
                forks,broad,jungle,oakBranches);
    int cases = 0;
    for (int id : {258,271,275,279,286,1005})
        for (int wood : {OAK,SPRUCE,BIRCH,JUNGLE,ACACIA,DARK})
            for (int h = 3; h <= 12; ++h)
                for (int x : {-17,-16,-1,0,15,16}) {
                    start(id,x,64,-x);
                    trunk(wood,h); crown(wood,0,h-1,0);
                    expectTree(h);
                    ++cases;
                }
    std::printf("PASS  %d axe, species, height and chunk boundary combinations\n",cases);

    start(); oak(9); block(1,4,0) = OAK|4; block(2,5,0) = OAK|4;
    block(0,5,1) = OAK|8; block(0,6,2) = OAK|8;
    crown(OAK,2,5,0); crown(OAK,0,6,2);
    expectTree(13);
    start(); trunk(ACACIA,3);
    for (int i = 1; i <= 3; ++i) block(i,2+i,0) = ACACIA;
    block(0,2,-1) = block(0,3,-2) = ACACIA;
    crown(ACACIA,3,5,0); crown(ACACIA,0,3,-2);
    expectTree(8);
    for (int wood : {SPRUCE,JUNGLE,DARK})
        for (int x : {-1,1}) for (int z : {-1,1}) {
            int h = wood == DARK ? 8 : 31;
            start(); trunk(wood,h); trunk(wood,h-1,x); trunk(wood,h-1,0,z); trunk(wood,h-1,x,z);
            crown(wood,0,h-1,0);
            int n = 4*h-3;
            if (wood != SPRUCE) {
                block(-x,5,0) = block(-2*x,6,0) = wood;
                n += 2;
            }
            expectTree(n);
        }
    std::puts("PASS  large oak limbs, bent acacia and 2x2 trees from all four corners");

    for (int id : {0,1,256,257,260,278,1148,1149}) {
        start(id); oak(); expectSingle();
    }
    start(); oak(); enabled = false; expectSingle(); assert(reads == 0);
    start(); oak(); player.sneak = true; expectSingle();
    start(); oak(); gameType = &creative; expectSingle();
    start(); oak(); level.list.push_back(&otherPlayer); expectSingle();
    start(); oak(); player.alive = false; expectSingle();
    start(); oak(); player.sleeping = true; expectSingle();
    start(); oak(); selected = 9; expectSingle();
    start(); oak(); root.y += 2; expectSingle();
    start(); oak(); block(0,-1,0) = 4*16; expectSingle();
    start(); oak(); block(0,0,0) |= 4; expectSingle();
    start(); oak(); block(0,0,0) = 295*16; expectSingle();
    start(); oak(); block(0,3,0) |= 12; expectSingle();
    start(); trunk(); expectSingle();
    start(); trunk(); crown(BIRCH,0,4,0); expectSingle();
    start(); oak(); for (auto &p : blocks) if (p.second >> 4 == 18) p.second |= 4;
    expectSingle();
    for (int material : {5,20,50,54,65,85,96,134,254,281}) {
        start(); oak(); block(1,2,0) = material*16; expectSingle();
    }
    start(); oak(); trunk(OAK,4,1,0); expectSingle();
    start(); oak(); trunk(OAK,4,2,0); block(1,3,0) = OAK|4; expectSingle();
    start(); oak(8); block(1,3,0) = block(2,3,0) = OAK|4; expectSingle();
    start(); oak(); trunk(OAK,4,2,0); expectTree(5); assert(block(2,3,0) == OAK);
    start(); oak(); trunk(BIRCH,6,2,2); expectTree(5); assert(block(2,5,2) == BIRCH);
    std::puts("PASS  axes only, sneak bypass, Survival, soil, canopy, structures and separate neighbours");

    start(); oak(12); uses = 5; chop(); drain(); assert(drops == 5 && uses == 0 && block(0,5,0) == OAK);
    start(); oak(); uses = 1; expectSingle();
    start(); oak(); denied.insert(cell(root)); assert(!tree::destroyBlock(&mode,&root) && !pending && !drops);
    start(); oak(); denied.insert(cell(at(0,2,0))); chop(); drain();
    assert(lastResult == tree::Denied && drops == 2 && calls == 3);
    start(); oak(); rejectQueue = true; expectSingle();
    start(); oak(); missingSource = true; expectSingle();
    start(); oak(); unloaded.insert({-1,-1}); expectSingle(); assert(lastResult == tree::Unloaded);
    for (int change = 0; change < 15; ++change) {
        start(); oak(10); chop(); runTick(); assert(drops == 4 && pending);
        switch (change) {
        case 0: enabled = false; break;
        case 1: player.sneak = true; break;
        case 2: selected = 1; break;
        case 3: slots[0].ctrl = nullptr; break;
        case 4: slots[0].ptr = nullptr; break;
        case 5: player.alive = false; break;
        case 6: player.x += 20; break;
        case 7: player.world = &otherLevel; break;
        case 8: player.gameMode = &otherMode; break;
        case 9: loader.Server = &otherPlayer; break;
        case 10: tick += 4; break;
        case 11: block(0,4,0) = BIRCH; break;
        case 12: unloaded.insert({0,0}); break;
        case 13: block(0,0,0) = OAK; break;
        case 14: block(1,4,0) = 5*16; break;
        }
        drain();
        assert(drops == 4 && lastResult != tree::Complete);
    }
    std::puts("PASS  exact native harvest calls, worn tools, blocked cuts and 15 interruption paths");

    start(); oak(41); expectSingle(); assert(lastResult == tree::TooLarge);
    start(); oak(10); for (int x = 1; x <= 7; ++x) block(x,5,0) = OAK|4;
    expectSingle(); assert(lastResult == tree::TooLarge);
    start(); trunk(JUNGLE,15);
    for (int y = 3; y < 8; ++y)
        for (int x = -5; x <= 5; ++x) for (int z = -5; z <= 5; ++z)
            block(x,y,z) = JUNGLE;
    expectSingle(); assert(lastResult == tree::TooLarge);
    start(); oak(40); expectTree(40);
    std::printf("PASS  bounded tree jobs, %zu-byte plan, at most %d surveys and %d cuts per tick\n",
                sizeof(tree::Plan),tree::SURVEY_PER_TICK,tree::CUTS_PER_TICK);
    return 0;
}
