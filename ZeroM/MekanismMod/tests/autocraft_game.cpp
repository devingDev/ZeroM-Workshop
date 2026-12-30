// The game side of automatic crafting: slots, factories, storage that
// refuses, and other hands in the same chest. No item may appear or vanish.
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <vector>
#include "../src/machines.h"
#include "../../common/include/pipez_api.h"
#include "../../common/include/container_slots.h"
#include "../../common/include/item_index.h"
#include "../src/work_status.h"
#include "../src/workshop_recipe_data.h"

static int items[2255];
static void *itemById(int id) { assert(id > 0 && id < 2255); return items + id; }
static void *ourItem(int id) { return itemById(id); }
static void *anyItem(int id) { return itemById(id); }
static int itemIdOf(void *item) { return int(static_cast<int *>(item) - items); }
static int maxStackOf(void *item) { const int id = itemIdOf(item); return id == 310 ? 1 : 64; }
static BlockPos makePos(int x, int y, int z) { return {x,y,z}; }
struct Box { Slot slots[MAX_EXTRA]; };
static Slot readSlot(void *c, int i) { return static_cast<Box *>(c)->slots[i]; }
static Slot readExtraSlot(void *c, int i) { return readSlot(c,i); }
static void addToSlot(void *c, int i, void *item, int aux, int n)
{
    Slot &s = static_cast<Box *>(c)->slots[i];
    assert(n > 0 && (!s.item || (s.item == item && s.aux == aux && !s.tagged)) && s.count + n <= maxStackOf(item));
    s = {item,aux,s.count+n,false};
}
static void takeFromSlot(void *c, int i, int n)
{
    Slot &s = static_cast<Box *>(c)->slots[i];
    assert(n > 0 && n <= s.count);
    if (!(s.count -= n)) s = {};
}
static void *extrasOf(Upgrades *u) { return u->extra; }
static void chooseInfusion(void *, Tank &tank, int material) { tank.select(material); }
#define LOG(...) ((void)0)
#include "../src/recipes.inc"

struct Level { int64_t time; };
struct ServerPlayer { Box bag; };
static Level world;
static ServerPlayer player;
static struct { ServerPlayer *Server; } mods = {&player}, *zm = &mods;
template<class T> static T field(void *p, int) { return static_cast<T>(static_cast<void *>(&static_cast<ServerPlayer *>(p)->bag)); }
static void *playerLevel(int &x, int &y, int &z) { x = y = z = 0; return &world; }
static int64_t gameTime(void *) { return world.time; }
namespace persistence { static bool ready = true; }
static WorkshopRecipes recipeBook;
namespace quickCraft { enum { SLOTS = 27 }; static WorkshopBench bench; static int refreshed; static void refresh(int) { ++refreshed; } }
namespace machineLoad { static int machineCard(int type) { return type < 0 ? 0 : 1; } }

typedef std::map<std::pair<int,int>,int> Stock;
static Stock chest;
static std::mt19937 rng(7);
static int grudge, selected = 1;      // one in `grudge` calls gives or takes less than asked
static int apiExtract(void *, int id, int aux, int n)
{
    assert(selected && n > 0);
    int k = std::min(n,chest[{id,aux}]);
    if (grudge && !(rng() % unsigned(grudge))) k = k ? int(rng() % unsigned(k)) : 0;
    chest[{id,aux}] -= k;
    return k;
}
static bool full;
static int apiInsert(void *, int id, int aux, int n)
{
    assert(selected && n > 0);
    int k = full ? int(rng() % unsigned(n)) : n;
    chest[{id,aux}] += k;
    return k;
}
static int apiStock(void *, int x, int y, int z, int *ctrl, PipeCraftItem *q, int n)
{
    assert(n <= PIPE_CRAFT_KEYS);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < i; ++j) assert(q[i].id != q[j].id || q[i].aux != q[j].aux);
        q[i].count = chest[{q[i].id,q[i].aux}];
    }
    ctrl[0] = x; ctrl[1] = y; ctrl[2] = z;
    return 1;
}
static PipezStorageApi service;
static const PipezStorageApi *storage() { return &service; }
#include "../src/autocraft.inc"
using namespace autocraft;

struct Machine { int type; Box slots, extra; Upgrades up; };
static std::vector<Machine> machines;
static NetEnergy net;

static Stock everything()
{
    Stock all = chest;
    auto count = [&](const Box &b) { for (auto &s : b.slots) if (s.item) all[{itemIdOf(s.item),s.aux}] += s.count; };
    for (auto &m : machines) { count(m.slots); count(m.extra); }
    for (auto &p : pocket) if (p.n) all[{p.id,p.aux}] += p.n;
    for (auto i = all.begin(); i != all.end();) if (i->second) ++i; else i = all.erase(i);
    return all;
}
static bool put(Box &b, int slot, int id, int aux, int n)
{
    Slot &s = b.slots[slot];
    if (s.item && (s.item != itemById(id) || s.aux != aux || s.count + n > 64)) return false;
    addToSlot(&b,slot,itemById(id),aux,n);
    return true;
}
// The real machines are tested elsewhere. These follow the same recipes.
static int work(Machine &m, Box &b, int in, int out)
{
    const Slot s = b.slots[in];
    const int base = baseOf(m.type);
    if (!s.item) return NEED_INPUT;
    Slot left = m.slots.slots[SLOT_SECOND];
    if (base == M_OVEN) {
        const bool steel = s.item == itemById(IRON_INGOT);
        if (steel && left.item != itemById(COAL_COKE)) return NEED_INPUT;
        if (!put(b,out,steel ? STEEL_INGOT : COAL_COKE,0,1)) return BLOCKED;
        if (steel) takeFromSlot(&m.slots,SLOT_SECOND,1);
    } else if (base == M_PRC) {
        if (s.count < 2) return NO_BIO;
        if (!put(b,out,SUBSTRATE,0,1)) return BLOCKED;
        takeFromSlot(&b,in,1);
    } else if (base == M_INFUSE) {
        const int r = recipeFor(M_INFUSE,s,m.up.tank.type);
        if (r < 0) return BAD_INPUT;
        if (m.up.tank.amount < RECIPES[r].infAmount) {
            const InfuseSource *src = infuseSource(left.item,left.aux);
            if (!src || src->type != m.up.tank.type) return BAD_INPUT;
            takeFromSlot(&m.slots,SLOT_SECOND,1);
            m.up.tank.amount += src->amount;
        }
        if (!put(b,out,RECIPES[r].outId,0,RECIPES[r].outCount)) return BLOCKED;
        m.up.tank.amount -= RECIPES[r].infAmount;
    } else {
        const int r = recipeFor(base,s);
        int id = r < 0 ? 0 : RECIPES[r].outId, n = r < 0 ? 1 : RECIPES[r].outCount;
        if (r < 0) {
            assert(base == M_SMELT);
            const int from = itemIdOf(s.item);
            id = from == IRON_ORE ? IRON_INGOT : from == GOLD_ORE ? GOLD_INGOT : from == SAND ? GLASS : from == COBBLESTONE ? STONE : OSMIUM_INGOT;
        }
        if (!put(b,out,id,r < 0 ? 0 : RECIPES[r].outAux,n)) return BLOCKED;
    }
    takeFromSlot(&b,in,1);
    return RUNNING;
}
static void exchange(int i)
{
    Machine &m = machines[i];
    const int channels = PIPE_ITEMS | PIPE_RF;
    assert(serves(&world,&net,m.type,channels) == (order.card != 0));
    const Stock before = everything();
    if (order.card) hand(&service,&world,m.type,nullptr,&m.slots,m.type == M_INFUSE ? &m.up.tank : nullptr,m.up);
    assert(everything() == before);
    auto deliver = [&](Box &b, int slot) {
        Slot &s = b.slots[slot];
        if (!s.item) return;
        const int n = apiInsert(nullptr,itemIdOf(s.item),s.aux,s.count);
        if (n) takeFromSlot(&b,slot,n);
    };
    if (isFactory(m.type)) for (int l = 0; l < lanesOf(m.type); ++l) deliver(m.extra,LANE_OUT+l);
    else deliver(m.slots,SLOT_OUT);
    if (order.card) record(i,64,0,m.type,&m.slots,m.type == M_INFUSE ? &m.up.tank : nullptr,m.up,m.up.status);
    for (int turn = 0; turn < 3; ++turn)
        if (isFactory(m.type)) {
            int best = NEED_INPUT;
            for (int l = 0; l < lanesOf(m.type); ++l) { int s = work(m,m.extra,LANE_IN+l,LANE_OUT+l); if (s == RUNNING || best != RUNNING) best = s; }
            m.up.status = best;
        } else m.up.status = work(m,m.slots,SLOT_IN,SLOT_OUT);
}
static bool satisfied(int card)
{
    RecipeList list = recipeList(&recipeBook.recipes[card]);
    for (int i = 0; i < list.size; ++i) {
        const auto &item = recipeBook.items[list.item[i]];
        int have = 0;
        for (const auto &s : chest)
            if (s.first.first == item.id && workshopPartMatches(&item,s.first.second)) have += s.second;
        for (const auto &s : player.bag.slots)
            if (s.item == itemById(item.id) && !s.tagged && workshopPartMatches(&item,s.aux)) have += s.count;
        if (have < list.count[i]) return false;
    }
    return true;
}

static void testTorchOrder(const int *ctrl)
{
    const int card = recipeMaker(&recipeBook,workshop_recipes::data::BigTorch,-1,-1);
    assert(card >= 0);
    chest[{50,5}] = 2;
    chest[{76,5}] = 4;
    chest[{STEEL_INGOT,0}] = 2;
    chest[{COAL_COKE,0}] = 1;
    addToSlot(&player.bag,0,itemById(50),5,1);
    toggle(card,&world,ctrl);
    world.time += 40;
    think();
    assert(orderKind(quickCraft::bench.order,card) == ORDER_NEEDS);
    addToSlot(&player.bag,1,itemById(50),0,1);
    world.time += 40;
    think();
    assert(orderKind(quickCraft::bench.order,card) == ORDER_READY);
    assert((chest[{50,5}] == 2 && chest[{76,5}] == 4));
    finished(card);
    puts("PASS  Big Torch order counts mixed torch facings across the bag and storage");
}

int main()
{
    setvbuf(stdout,nullptr,_IONBF,0);
    recipeBook = workshop_recipes::catalogue();
    resolveRecipes();
    service.version = 6;
    service.extract = apiExtract;
    service.insert = apiInsert;
    service.craftStock = apiStock;
    net = {};
    net.x = 5; net.y = 6; net.z = 7;
    const int ctrl[3] = {5,6,7};
    testTorchOrder(ctrl);
    int orders = 0, seconds = 0;
    for (int card = 0; card < recipeBook.recipeCount; ++card) for (int round = 0; round < 12; ++round) {
        chest.clear();
        machines.clear();
        player = {};
        grudge = round % 3 ? 9 : 0;
        for (int type : {M_ENRICH,M_CRUSH,M_SMELT,M_INFUSE,M_PURIFY,M_INJECT,M_DISSOLVE,M_WASH,M_CRYSTAL,M_PRC,M_OVEN})
            for (int k = 0; k < 1 + round % 2; ++k) {
                Machine m = {};
                m.type = round % 4 == 3 && type <= M_SMELT ? M_FACTORY + type * 3 + int(rng() % 3) : type;
                machines.push_back(m);
            }
        for (auto &m : machines) { m.up.extra = &m.extra; m.up.status = IDLE; }
        // Something of the player's own in the second slots.
        if (round % 5 == 4) for (auto &m : machines) if (m.type == M_INFUSE) addToSlot(&m.slots,SLOT_SECOND,itemById(rng() % 2 ? COAL : DIAMOND),0,3);
        // Iron somebody left in the ovens, without coke or with less than it needs.
        if (round % 4 == 1) for (auto &m : machines) if (m.type == M_OVEN) {
            addToSlot(&m.slots,SLOT_IN,itemById(IRON_INGOT),0,7);
            if (round % 8 == 5) addToSlot(&m.slots,SLOT_SECOND,ourItem(COAL_COKE),0,2);
        }
        if (round % 6 == 5) addToSlot(&player.bag,3,itemById(IRON_INGOT),0,2);
        world.time += 1000;
        toggle(card,&world,ctrl);
        assert(order.card == card+1 && orderKind(quickCraft::bench.order,card) == ORDER_CHECK);
        int t = 0;
        for (; orderKind(quickCraft::bench.order,card) != ORDER_READY; ++t) {
            if (t > 60000) {
                printf("card %d round %d stuck, word %08x\n",card,round,unsigned(quickCraft::bench.order));
                for (auto &i : everything()) printf("  %d:%d x%d\n",i.first.first,i.first.second,i.second);
                abort();
            }
            world.time += 10;
            full = round % 3 == 2 && !(rng() % 5);
            const Stock before = everything();
            think();
            if (order.planned && orderKind(quickCraft::bench.order,card) == ORDER_NEEDS)
                for (int k = 0; k < plan.nKeys; ++k) if (plan.s.missing[k]) chest[{plan.keys[k].id,firstKind(k)}] += plan.s.missing[k];
            full = false;
            for (size_t i = 0; i < machines.size(); ++i) exchange(int(i));
        }
        assert(satisfied(card));
        seconds += t / 2;
        ++orders;
        if (round % 2) { finished(card); assert(!order.card && !quickCraft::bench.order); }
        else { toggle(card,&world,ctrl); assert(!order.card); }
        assert(!serves(&world,&net,M_CRUSH,PIPE_ITEMS));
    }
    // Failed table crafts change nothing.
    int refused = 0;
    for (int card = 0; card < recipeBook.recipeCount; ++card) for (int round = 0; round < 40; ++round) {
        begin(card,&world,ctrl,world.time);
        for (int i = 0; i < plan.nRoutes; ++i) {
            const Route &r = plan.routes[i];
            if (r.type != CARD) continue;
            chest.clear();
            for (int j = 0; j < r.inputs; ++j) chest[{plan.keys[r.in[j]].id,firstKind(r.in[j]) + int(rng()%unsigned(kinds(r.in[j])))}] = 2*r.n[j] - int(rng()%4 == 0);
            const Stock before = everything();
            grudge = 0;
            full = round % 2;
            const int made = assemble(&service,&world,r,2);
            full = false;
            if (!made) assert(everything() == before);
            emptyPocket(&service,&world);
            if (!made) assert(everything() == before);
            if (!made) ++refused;
            else assert((chest[{plan.keys[r.out].id,plan.keys[r.out].aux}]) >= 2*r.yield);
        }
        stop();
    }
    assert(refused > 100);
    // Lines that do not carry items both ways, other controllers and generators stay out of it.
    begin(0,&world,ctrl,world.time);
    assert(!serves(&world,&net,M_CRUSH,PIPE_RF) && !serves(&world,&net,M_CRUSH,PIPE_ITEMS|PIPE_NO_PUSH) && !serves(&world,nullptr,M_CRUSH,PIPE_ITEMS));
    assert(!serves(&world,&net,M_GENERATOR,PIPE_ITEMS) && !serves(&world,&net,M_CLOCHE,PIPE_ITEMS) && !serves(&world,&net,M_FARM,PIPE_ITEMS));
    ++net.x;
    assert(!serves(&world,&net,M_CRUSH,PIPE_ITEMS));
    printf("PASS  %d orders through real slots and factories, %d s of play, %d refused table crafts, nothing lost or doubled\n",orders,seconds,refused);
}
