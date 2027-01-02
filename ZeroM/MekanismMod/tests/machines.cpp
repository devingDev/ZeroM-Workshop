#include "../../common/include/workshop_ids.h"
// Host checks. Use the same machine code and shaped recipe calls as the Vita build.
#include <algorithm>
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "../src/machines.h"
#include "../../common/include/waystones.h"
#include "../../common/include/pipez_routes.h"
#include "../../common/include/item_index.h"
#include "../src/gauges.h"
#include "../src/mobs.h"
#include <tuple>

static int items[2255];
static int bucketLookups, stateReads;
static void *volatile openBe = nullptr;
static void *itemById(int id)
{
    assert(id > 0 && id < 2255);
    if (id == WATER_BUCKET || id == BUCKET) ++bucketLookups;
    return items + id;
}
static void *ourItem(int id) { return itemById(id); }
static void *anyItem(int id) { return itemById(id); }
static int itemIdOf(void *item) { return static_cast<int *>(item) - items; }
static int maxStackOf(void *item) { return item == itemById(WATER_BUCKET) ? 1 : 64; }

static Slot readSlot(void *c, int i) { return static_cast<Slot *>(c)[i]; }
static int extraReads;
static Slot readExtraSlot(void *c, int i)
{
    assert(c && i >= 0 && i < MAX_EXTRA);
    ++extraReads;
    return readSlot(c,i);
}
static bool roomFor(const Slot &s, void *item, int aux, int count);
static bool rejectOutput;
static void addToSlot(void *c, int i, void *item, int aux, int count)
{
    if (rejectOutput && i == SLOT_OUT) return;
    Slot &s = static_cast<Slot *>(c)[i];
    assert(roomFor(s, item, aux, count) && count > 0 && count <= maxStackOf(item));
    s = {item, aux, s.count + count};
}
static void takeFromSlot(void *c, int i, int count)
{
    Slot &s = static_cast<Slot *>(c)[i];
    assert(count > 0 && count <= s.count);
    if (!(s.count -= count))
        s = {};
}
static bool rejectTaggedCopy;
static bool copyTaggedStack(void *src, int si, void *dst, int di)
{
    assert(readSlot(src,si).tagged && !readSlot(dst,di).item);
    if (rejectTaggedCopy) return false;
    static_cast<Slot *>(dst)[di] = readSlot(src,si);
    return true;
}
#include "../src/stack_transfer.inc"
struct Machine {
    int fields[32];
    Slot slots[3], extra[MAX_EXTRA];
    Upgrades up;
    void init() { up.extra = extra; }
};
template<class T> static T &field(void *p, int offset) { return *reinterpret_cast<T *>(static_cast<char *>(p) + offset); }
static Upgrades *upgradesOf(void *be, bool) { return &static_cast<Machine *>(be)->up; }
static void *extrasOf(Upgrades *u) { return u->extra; }
static uint32_t testTime = 0;
static uint32_t gameTime(void *) { return testTime; }
static int adjacent[3];
using Cell = std::tuple<int,int,int>;
static std::map<Cell,int> terrain;
static int blockIdAt(void *, int x, int y, int z)
{
    auto cell = terrain.find({x,y,z});
    return cell == terrain.end() ? 0 : cell->second >> 4;
}
static int state[3];
static bool locked;
static void *stateAt(void *level, int x, int y, int z)
{
    ++stateReads;
    if (!level)
        return adjacent;
    state[2] = terrain[{x,y,z}];
    return state;
}
static bool mineBlock(void *, int x, int y, int z, int code)
{
    int &cell = terrain[{x,y,z}];
    if (locked || cell != code)
        return false;
    cell = 0;
    return true;
}
static bool furnaceResult(void *c, Op &op, int index = 0)
{
    if (readSlot(c, index).item != itemById(IRON_ORE))
        return false;
    op = {-1, itemById(IRON_INGOT), 0, 1, 0, 0};
    return true;
}
#include "../src/recipes.inc"
#include "../src/wireless.h"
static flight::Wireless *selectedRadio;
static int selectedDim;
static int *wirelessBalance(void *,void *be)
{
    return selectedRadio && selectedRadio->at(selectedDim,field<BlockPos>(be,BE_POS)) ? &selectedRadio->stored : nullptr;
}
#include "../src/processing.inc"
#include "../src/menu_inputs.inc"
#include "../src/menu_feedback.inc"
#include "../src/ghosts.inc"
#include "../src/menu_navigation.h"

using Key = std::pair<int,int>;
static std::map<Key,int> stock;
static int extract(void *, int id, int aux, int want)
{
    int &n = stock[{id, aux}];
    int got = std::min(n, want);
    n -= got;
    return got;
}
static int insert(void *, int id, int aux, int n) { stock[{id, aux}] += n; return n; }
static PipezStorageApi api = {3, nullptr, nullptr, nullptr, extract, insert, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
static void exchange(Machine &m, int type, NetEnergy &net)
{
    networkIo(&api, nullptr, type, &m, m.slots, net, &m.up.tank);
}
static void testPulls()
{
    NetEnergy net = {};
    net.energy = NET_CAPACITY;
    Machine m = {};
    m.init();
    insert(nullptr, 296, 0, 1);
    insert(nullptr, 295, 0, 6);
    exchange(m, M_CRUSH, net);
    assert(!m.slots[0].item);
    addToSlot(m.extra, FILTER_FIRST + 2, itemById(296), 1, 1);
    exchange(m, M_CRUSH, net);
    assert(!m.slots[0].item);
    addToSlot(m.extra, FILTER_FIRST + 7, itemById(296), 0, 1);
    for (int tick = 0; tick < OP_TICKS; ++tick) {
        if (tick % IO_DELAY == 0)
            exchange(m, M_CRUSH, net);
        process(M_CRUSH, &m, m.slots, nullptr);
    }
    assert(m.slots[2].item == itemById(BIO_FUEL) && m.slots[2].count == 4);
    exchange(m, M_CRUSH, net);
    assert(!m.slots[2].item && stock[Key(295,0)] == 6 && stock[Key(BIO_FUEL,0)] == 4);
    Machine bio = {};
    bio.init();
    addToSlot(bio.extra, FILTER_FIRST, itemById(BIO_FUEL), 0, 1);
    net.energy = 0;
    exchange(bio, M_BIO, net);
    assert(net.energy == BIO_JOULES_PER_TICK * IO_DELAY && bio.slots[1].count == 3);
    Machine smelter = {};
    smelter.init();
    addToSlot(smelter.extra, FILTER_FIRST, itemById(295), 0, 1);
    addToSlot(smelter.extra, FILTER_FIRST + 6, itemById(IRON_ORE), 0, 1);
    insert(nullptr, IRON_ORE, 0, 20);
    exchange(smelter, M_SMELT, net);
    assert(smelter.slots[0].count == PULL && smelter.slots[0].item == itemById(IRON_ORE));
    assert(stock[Key(295,0)] == 6);
    int plants = 0;
    for (const MRecipe &r : RECIPES)
        if (r.outId == BIO_FUEL) {
            Slot in = {itemById(r.inId), r.inAux < 0 ? 2 : r.inAux, 1};
            Op op = {};
            assert(opFor(M_CRUSH, m.slots, in, nullptr, op) && op.out == ourItem(BIO_FUEL));
            ++plants;
        }
    assert(plants == 16 + farm::CROPS + 8 + 5);
    puts("PASS  empty, sparse, aux and smelter filters, 40 Crusher plants, wheat -> 4 Bio Fuel -> power");
}
static void testGeneratorFuel()
{
    stock.clear();
    terrain.clear();
    for (int type : {M_GENERATOR, M_BIO}) {
        void *item = itemById(type == M_GENERATOR ? COAL : BIO_FUEL);
        int ticks = type == M_GENERATOR ? fuelTicks({item,0,1}) : BIO_FUEL_TICKS;
        int rate = genJoulesPerTick(type);
        // From a nearly idle grid to more than the generator can supply.
        for (int draw : {50, 500, 2000, 4000}) {
            Machine gen = {};
            gen.init();
            addToSlot(gen.slots, SLOT_SECOND, item, 0, 1);
            NetEnergy grid = {};
            grid.energy = NET_CAPACITY;
            int delivered = 0, exchanges = 0;
            int &burn = field<int>(&gen, BE_BURN);
            while (gen.slots[SLOT_SECOND].item || burn) {
                assert(++exchanges <= ticks * rate / draw + ticks);
                assert(grid.energy >= draw);
                grid.energy -= draw;
                int before = grid.energy;
                exchange(gen, type, grid);
                int sent = grid.energy - before;
                assert(sent >= 0 && sent <= IO_DELAY * rate && grid.energy <= NET_CAPACITY);
                assert(gen.up.rate == sent / IO_DELAY);
                delivered += sent;
                int remaining = ticks * gen.slots[SLOT_SECOND].count + burn;
                assert(delivered + remaining * rate == ticks * rate);
            }
            assert(delivered == ticks * rate);
            if (draw >= rate * IO_DELAY) assert(exchanges == ticks / IO_DELAY);
        }
        Machine gen = {};
        gen.init();
        NetEnergy grid = {};
        auto run = [&](int channels) {
            routedIo(&api,&terrain,type,&gen,gen.slots,grid,nullptr,gen.up,channels);
        };
        addToSlot(gen.slots,SLOT_SECOND,item,0,1);
        if (type == M_BIO) {
            addToSlot(gen.extra,FILTER_FIRST,item,0,1);
            gen.slots[SLOT_SECOND].aux = 1;
            insert(nullptr,BIO_FUEL,0,4);
            run(PIPE_ALL);
            assert(!gen.up.rate && !grid.energy && gen.slots[SLOT_SECOND].count == 1);
            assert(stock[Key(BIO_FUEL,0)] == 4);
            gen.slots[SLOT_SECOND].aux = 0;
            stock.clear();
        }
        for (int channels : {0,int(PIPE_ITEMS),int(PIPE_GAS)}) {
            run(PIPE_RF);
            int before = grid.energy, burn = field<int>(&gen,BE_BURN);
            assert(gen.up.rate == rate && burn > 0);
            run(channels);
            assert(!gen.up.rate && grid.energy == before && field<int>(&gen,BE_BURN) == burn);
        }
        grid.energy = NET_CAPACITY - rate;
        run(PIPE_RF);
        assert(gen.up.rate == rate / IO_DELAY && grid.energy == NET_CAPACITY);
        run(PIPE_RF);
        assert(!gen.up.rate && field<int>(&gen,BE_BURN) > 0);
    }
    for (int lava : {LAVA, FLOWING_LAVA}) {
        terrain[{1,0,0}] = lava << 4;
        Machine gen = {};
        gen.init();
        addToSlot(gen.slots, SLOT_SECOND, itemById(COAL), 0, 1);
        NetEnergy grid = {};
        int passive = LAVA_JOULES_PER_TICK * IO_DELAY;
        for (int room : {0, passive - 1, passive, passive + GEN_JOULES_PER_TICK - 1}) {
            grid.energy = NET_CAPACITY - room;
            exchange(gen, M_GENERATOR, grid);
            assert(grid.energy == NET_CAPACITY - room + std::min(passive, room));
            assert(gen.up.rate == std::min(passive,room) / IO_DELAY);
            assert(gen.slots[SLOT_SECOND].count == 1 && !field<int>(&gen, BE_BURN));
        }
        grid.energy = NET_CAPACITY - passive - GEN_JOULES_PER_TICK;
        exchange(gen, M_GENERATOR, grid);
        int left = fuelTicks({itemById(COAL),0,1}) - 1;
        assert(grid.energy == NET_CAPACITY && field<int>(&gen, BE_BURN) == left);
        assert(gen.up.rate == (passive + GEN_JOULES_PER_TICK) / IO_DELAY);
        grid.energy -= passive;
        exchange(gen, M_GENERATOR, grid);
        assert(grid.energy == NET_CAPACITY && field<int>(&gen, BE_BURN) == left);
        assert(gen.up.rate == LAVA_JOULES_PER_TICK);
    }
    terrain.clear();
    puts("PASS  Heat and Bio fuel conservation and actual rates under load, clamping, disconnects and lava");
}
static void testFactories()
{
    for (int t = M_FACTORY; t < M_BIO; ++t) {
        Machine m = {};
        m.init();
        NetEnergy net = {};
        net.energy = NET_CAPACITY;
        int id = baseOf(t) == M_CRUSH ? 296 : baseOf(t) == M_SMELT ? IRON_DUST : IRON_ORE;
        addToSlot(m.extra, FILTER_FIRST + 3, itemById(id), 0, 1);
        stock.clear();
        insert(nullptr, id, 0, 200);
        for (int tick = 0; tick < OP_TICKS; ++tick) {
            if (tick % IO_DELAY == 0)
                exchange(m, t, net);
            processFactory(t, &m);
        }
        int lanes = 3 + 2 * ((t - M_FACTORY) % 3);
        for (int i = 0; i < MAX_LANES; ++i)
            assert(m.extra[LANE_OUT + i].count == (i >= lanes ? 0 : id == 296 ? 4 : id == IRON_ORE ? 2 : 1));
    }
    puts("PASS  all nine factory types and inactive lanes");
}
static void testGas()
{
    Machine m = {};
    m.init();
    NetEnergy n = {};
    n.energy = 100000;
    addToSlot(m.slots, SLOT_IN, itemById(WATER_BUCKET), 0, 1);
    m.slots[2] = {itemById(COAL), 0, 1};
    int (*insertFn)(void *,int,int,int) = api.insert;
    api.insert = [](void *,int,int,int) { return 0; };
    exchange(m, M_SEPARATOR, n);
    assert(m.slots[0].count == 1 && !n.hydrogen);
    m.slots[2] = {};
    exchange(m, M_SEPARATOR, n);
    assert(!m.slots[0].item && m.slots[2].item == itemById(BUCKET) && m.up.water == 990);
    api.insert = insertFn;
    for (int i = 1; i < 100; ++i)
        exchange(m, M_SEPARATOR, n);
    assert(!n.energy && !m.up.water && n.hydrogen == 2000 && n.oxygen == 1000);
    exchange(m, M_GAS, n);
    assert(n.hydrogen == 1900 && n.energy == 2000 && n.oxygen == 1000);
    n.energy = NET_CAPACITY - 19;
    assert(!burnHydrogen(n) && n.hydrogen == 1900);
    n.hydrogen = GAS_CAPACITY;
    assert(!splitWater(n, m.up, true));
    testTime += 2 * IO_DELAY;  // Disconnect the burner before prefilling from a source.
    adjacent[2] = (WATER << 4) | 1;
    n.hydrogen = 0;
    exchange(m, M_SEPARATOR, n);
    assert(!n.hydrogen);
    adjacent[2] = WATER << 4;
    exchange(m, M_SEPARATOR, n);
    assert(n.hydrogen == 20);
    for (int speed = 0; speed <= 8; ++speed)
        for (int energy = 0; energy <= 8; ++energy) {
            m.up.n[0] = speed;
            m.up.n[1] = energy;
            n = {};
            n.energy = NET_CAPACITY;
            n.oxygen = GAS_CAPACITY;
            assert(splitWater(n, m.up, true) > 0);
            while (burnHydrogen(n)) {}
            assert(n.energy < NET_CAPACITY && n.oxygen == GAS_CAPACITY);
            // Upgrades cost the same here as in a machine: per mB what they cost there per item, but never below 50 J.
            const float item = usageOf(&m.up) * opTicksOf(&m.up) / OP_TICKS;
            const int cost = splitCost(m.up);
            assert(cost == 50 ? item <= 0.51f : cost >= int(100 * item) && cost <= int(100 * item) + 1);
        }
    Upgrades full = {};
    full.n[0] = full.n[1] = 8;
    assert(splitCost(full) == 100);
    puts("PASS  water source, bucket return, blocked output, gas caps, burn limits, 81 upgrade combinations");
}

static void *oreItem = itemById(ORE_ITEM_ID), *machineItem = itemById(MACHINE_ITEM_ID), *gasItem = itemById(GAS_ITEM_ID), *workshopItem = itemById(WORKSHOP_ITEM_ID);
static std::map<Key,std::vector<Key>> recipes;
static std::map<Key,std::map<Key,int>> recipeCost;
struct NativeShape {
    Key cells[9];
    int quantity, group, tableOrder;
};
static std::map<Key,NativeShape> nativeShapes;
static int tableShapes;
static bool rebuilt;
static Slot stacks[128];
static void *newStack(void *item, int count, int aux)
{
    static int used;
    assert(item && used < 128);
    stacks[used] = {item, aux, count};
    return &stacks[used++];
}
static Key stackKey(void *p) { Slot s = *static_cast<Slot *>(p); return {itemIdOf(s.item), s.aux}; }
static void record(void *, void *out, const char16_t *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    std::set<int> used, defined;
    std::map<int,int> cells;
    Key key = stackKey(out);
    assert(!recipes.count(key));
    auto &ingredients = recipes[key];
    NativeShape &shape = nativeShapes[key];
    shape.quantity = static_cast<Slot *>(out)->count;
    char16_t symbols[9] = {};
    int rows = 0;
    while (*fmt == 's') {
        std::u16string row(va_arg(ap, const char16_t *));
        assert(rows < 3 && row.size() <= 3);
        std::copy(row.begin(),row.end(),symbols+3*rows++);
        for (auto c : row)
            if (c != ' ') {
                used.insert(c);
                ++cells[c];
            }
        ++fmt;
    }
    while (*fmt == 'c') {
        int symbol = va_arg(ap, int);
        assert(defined.insert(symbol).second);
        void *arg = va_arg(ap, void *);
        assert(arg && (fmt[1] == 'z' || fmt[1] == 'i'));
        const Key input = fmt[1] == 'z' ? stackKey(arg) : Key(itemIdOf(arg), 0);
        // Keep the native wildcard in the grid. The Survival cost model
        // spends the ordinary piston produced by the table recipe.
        ingredients.push_back(input == Key(PISTON,-1) ? Key(PISTON,0) : input);
        recipeCost[key][ingredients.back()] += cells[symbol];
        for (int i=0; i<9; ++i)
            if (symbols[i] == symbol) shape.cells[i] = input;
        fmt += 2;
    }
    int group = va_arg(ap, int);
    assert(*fmt++ == 'g' && used == defined);
    shape.group = group;
    if (group == 'S') shape.tableOrder = ++tableShapes;
    bool gear = key.first >= MEKA_HELM && key.first <= GRAVITY_UNIT;
    if (gear) assert(group == (key.first == MEKA_PICK || key.first == MEKA_BLADE ? 'T' : 'A'));
    else if (key == Key(WORKSHOP_ITEM_ID,V_CLOCHE) || key == Key(WORKSHOP_ITEM_ID,V_FARM) || key == Key(WORKSHOP_ITEM_ID,V_SOLAR) || key == Key(WORKSHOP_ITEM_ID,V_SOLAR2) || key == Key(WORKSHOP_ITEM_ID,V_SOLAR3) || key == Key(MOB_CARD,0) || key == Key(ZM_BLOCK_PIPEZ,waystone::DATA) || key == Key(1016,0) || key == Key(1017,0) || key == Key(1018,0)) assert(group == 'A');
    else assert(group == 'D' || group == 'S');
    if (key.first == WORKSHOP_ITEM_ID || key.first == ZM_BLOCK_PIPEZ || key.first == 1016 || key.first == 1017 || key.first == 1018 || key.first >= FIRST_ITEM || (key.first == GAS_ITEM_ID && key.second > 0) || (key.first == ORE_ITEM_ID && key.second >= V_CASING && key.second != V_STEEL_BLOCK)) {
        assert(*fmt++ == 'b');
        static const int columns[] = {7,8,9,10,3,1,8};
        assert(va_arg(ap, int) == (gear ? columns[key.first-MEKA_HELM] : key.first == OSMIUM_INGOT || key.first == STEEL_INGOT ? 31 : 30));
    }
    assert(!*fmt);
    va_end(ap);
}
static void rebuild(void *) { rebuilt = true; }
enum { RECIPES_INSTANCE, FN_ADD_SHAPED, FN_BUILD_INGREDIENTS };
static void *gameData(int) { return &machineItem; }
template<class F> static F gameFn(int id)
{
    return reinterpret_cast<F>(id == FN_ADD_SHAPED ? (void *)record : (void *)rebuild);
}
static std::map<Key,Key> smelting;
static void addSmelting(int id,int aux,int result,float) { smelting[{id,aux}] = {result,0}; }
#define LOG(...) ((void)0)
#include "../src/crafting.inc"
// Fixed point over registered recipes. Withhold one milestone to check
// that shortcuts cannot skip it and the other branch stays playable.
static void testProgression()
{
    auto machine = [](int t) -> Key {
        if (t == M_OVEN) return {ORE_ITEM_ID,V_OVEN_BRICK};
        if (t == M_CLOCHE) return {WORKSHOP_ITEM_ID,V_CLOCHE};
        if (t == M_FARM) return {WORKSHOP_ITEM_ID,V_FARM};
        return t < M_GAS ? Key(MACHINE_ITEM_ID,t) : Key(GAS_ITEM_ID,t-M_GAS);
    };
    auto reachable = [&](int blocked) {
        std::set<Key> seen = {{ORE_ITEM_ID,V_ORE},{STAR_CORE_ITEM,0},{1381,0}};       // the Warden drops the core
        auto has = [&](Key k) { return k.first < 1000 || seen.count(k); };
        size_t previous;
        do {
            previous = seen.size();
            for (const auto &r : recipes)
                if (r.first != machine(blocked) && std::all_of(r.second.begin(),r.second.end(),has))
                    seen.insert(r.first);
            for (const auto &s : smelting)
                if (has(s.first)) seen.insert(s.second);
            if (has(machine(M_OVEN))) {
                seen.insert({COAL_COKE,0});
                seen.insert({STEEL_INGOT,0});
            }
            if (!has(machine(M_GENERATOR))) continue;
            if (has(machine(M_REACTOR)) && has(machine(M_BARREL)) && has({FISSILE_FUEL,0}) && has({ORE_ITEM_ID,V_CASING}))
                seen.insert({DECAY_CORE,0});
            bool gases = has(machine(M_SEPARATOR));
            if (gases && has(machine(M_PRC)) && has({BIO_FUEL,0})) seen.insert({SUBSTRATE,0});
            for (const auto &r : RECIPES) {
                if (!has(machine(r.type)) || !has({r.inId,r.inAux})) continue;
                if (chemical(r.type) && !gases) continue;
                seen.insert({r.outId,r.outAux});
            }
        } while (previous != seen.size());
        return seen;
    };
    auto all = reachable(NUM_MACHINES);
    for (const auto &r : recipes) assert(all.count(r.first));
    for (int t : {M_SEPARATOR,M_CRUSH,M_PRC,M_PURIFY,M_INJECT,M_DISSOLVE,M_WASH,M_CRYSTAL}) {
        auto subset = reachable(t);
        assert(!subset.count(machine(M_REACTOR)));
        assert(bool(subset.count(machine(M_BUILDER))) == chemical(t));
    }
    assert(reachable(M_BUILDER).count(machine(M_REACTOR)));
    auto noOven = reachable(M_OVEN);
    assert(!noOven.count(machine(M_GENERATOR)) && !noOven.count(machine(M_INFUSE)));
    assert(!noOven.count(machine(M_CLOCHE)) && !reachable(M_INFUSE).count(machine(M_CLOCHE)));
    assert(reachable(M_CLOCHE).count(machine(M_REACTOR))); // optional renewable power
    for (int t : {M_OVEN,M_INFUSE,M_REACTOR,M_BARREL,M_CUBE}) {
        auto subset = reachable(t);
        for (int id = MEKA_HELM; id <= GRAVITY_UNIT; ++id) assert(!subset.count({id,0}));
    }
    auto noElite = reachable(M_ELITE_CUBE);
    assert(!noElite.count({GRAVITY_UNIT,0}));
    for (int id = MEKA_HELM; id <= MEKA_BLADE; ++id) assert(noElite.count({id,0}));
    puts("PASS  survival recipe reachability, independent quarry branch and fission prerequisites");
}
static void testCrafting()
{
    addRecipes();
    rebuilt = false;
    addFlightRecipe();
    addCompactOven();
    assert(rebuilt && recipes.size() == 64);
    const std::map<Key,int> bricks = {{{336,0},4},{{COBBLESTONE,0},4},{{COAL,0},1}}, compact = {{{ORE_ITEM_ID,V_OVEN_BRICK},4},{{1381,0},4},{{FURNACE,0},1}};
    assert(recipeCost.at({ORE_ITEM_ID,V_OVEN_BRICK}) == bricks && recipeCost.at({WORKSHOP_ITEM_ID,V_OVEN}) == compact);
    const std::map<Key,int> garden = {{{GLASS,0},5},{{BASIC_CIRCUIT,0},1},{{STEEL_INGOT,0},2},{{BUCKET,0},1}};
    assert(recipeCost.at({WORKSHOP_ITEM_ID,V_CLOCHE}) == garden);
    const std::map<Key,int> stone = {{{COBBLESTONE,0},4},{{GLASS,0},1},{{OSMIUM_INGOT,0},2},{{REDSTONE,0},1},{{STEEL_INGOT,0},1}};
    assert(recipeCost.at({ZM_BLOCK_PIPEZ,waystone::DATA}) == stone);
    const std::map<Key,int> pack = {{{287,0},2},{{334,0},6},{{54,0},1}};
    assert(recipeCost.at({1016,0}) == pack);
    const std::map<Key,int> wand = {{{266,0},2},{{368,0},1},{{280,0},2}};
    assert(recipeCost.at({1017,0}) == wand);
    const std::map<Key,int> stoneWand = {{{4,0},3},{{280,0},2}};
    assert(recipeCost.at({1018,0}) == stoneWand);
    const std::map<Key,int> farm = {{{GLASS,0},3},{{INFUSED_ALLOY,0},2},{{STEEL_CASING,0},1},{{STEEL_INGOT,0},2},{{ADVANCED_CIRCUIT,0},1}};
    const std::map<Key,int> blank = {{{287,0},2},{{334,0},2},{{BASIC_CIRCUIT,0},1}};
    assert(recipeCost.at({WORKSHOP_ITEM_ID,V_FARM}) == farm && recipeCost.at({MOB_CARD,0}) == blank);
    const int bases[] = {310,311,312,313,278,276};
    const int trim[] = {OSMIUM_CRYSTAL,0,SUBSTRATE,288,0,0};
    for (int n = 0; n < 6; ++n) {
        std::map<Key,int> bill = {{{REINFORCED_ALLOY,0},2},{{DECAY_CORE,0},1},{{bases[n],0},1},
                                  {{GAS_ITEM_ID,(trim[n] ? M_CUBE : M_ADV_CUBE)-M_GAS},1}};
        if (trim[n]) bill[{trim[n],0}] = 2;
        assert(recipeCost.at({MEKA_HELM+n,0}) == bill);
    }
    const std::map<Key,int> unit = {{{REINFORCED_ALLOY,0},2},{{DECAY_CORE,0},2},{{SUBSTRATE,0},2},
                                    {{STAR_CORE_ITEM,0},1},{{GAS_ITEM_ID,M_ELITE_CUBE-M_GAS},1}};
    assert(recipeCost.at({GRAVITY_UNIT,0}) == unit);
    testProgression();
    for (int i = M_REACTOR; i < M_OVEN; ++i)
        assert(recipes.count({GAS_ITEM_ID, i - M_GAS}));
    assert(recipes.count({QUARRY_CARD, 0}));
    for (int t = 0; t < M_GAS; ++t) {
        auto it = recipes.find({MACHINE_ITEM_ID, t});
        assert(it != recipes.end());
        if (isFactory(t))
            assert(it->second.back() == Key(MACHINE_ITEM_ID, lanesOf(t) == 3 ? baseOf(t) : t - 1));
    }
    assert(recipes[Key(GAS_ITEM_ID,0)].back() == Key(MACHINE_ITEM_ID,M_GENERATOR));
    assert(recipes[Key(MACHINE_ITEM_ID,M_BIO)][1] == Key(BIO_FUEL,0));
    for (int id : UP_ITEM)
        assert(recipes.count({id,0}));
    puts("PASS  64 native recipes, Garden Cloche, Waystone, Backpack, Stone and Builder's Wands, Mob Farm, equipment bills, exact factory inputs, upgrades, both generators and menu rebuild request");
}
#include "../src/save_data.h"
#include <cstring>
// Emulate read-only sidecar I/O in short reads, including a record split across buffers.
static std::string legacy;
static size_t cursor;
using SceUID = int;
static const int SCE_O_RDONLY = 0, FN_LEVEL_GET_SEED = 3;
#define sceClibSnprintf snprintf
static int sceIoOpen(const char *, int, int) { cursor = 0; return 1; }
static int sceIoRead(int, char *buf, int size)
{
    int n = std::min<int>(std::min(size, 17), legacy.size() - cursor);
    std::memcpy(buf, legacy.data() + cursor, n);
    cursor += n;
    return n;
}
static void sceIoClose(int) {}
static int testDim;
static int dimOf(void *) { return testDim; }
static uint64_t fakeSeed(void *) { return 1; }
namespace persistence {
template<class F> static F gameFn(int) { return reinterpret_cast<F>(fakeSeed); }
#include "../src/legacy.inc"
}
static void testPersistence()
{
    using namespace persistence;
    Machine m = {};
    m.init();
    field<BlockPos>(&m, BE_POS) = {245,95,98};
    legacy = "mekanism 3\nE 0 214 93 76 210700\nX 0 245 95 98 0 1115 8 0\n"
             "X 0 245 95 98 11 4 10 0\nX 0 245 95 98 11 4 10 0\n"
             "X 0 245 95 98 24 1 1 0\nX 0 245 95 98 25 4 11 0\n"
             "X 0 245 95 98 10 15 1 0\nX 0 245 95 99 9 15 1 0\n"
             "X 0 245 95 98 3 999999999999999 1 0\nX 0 245 95 98 4 4 1";
    m.up.legacy = true;
    importMachine(m.up, &m, nullptr, 13);
    assert(!m.up.legacy && m.extra[0].count == 8 && m.extra[11].count == 10 && m.extra[24].count == 1);
    assert(m.extra[10].count == 1 && !m.extra[9].item && !m.extra[25].item && !m.extra[3].item && !m.extra[4].item);
    m.up.tank = {INF_CARBON, 930};
    m.up.lane[6] = 89;
    m.up.water = 500;
    m.up.work = 862;
    m.up.debt = 0.75f;
    StateData snap = encodeMachine(&m.up);
    m.up = {};
    Upgrades restored = {};
    decodeMachine(&restored, snap.values, META - 1);
    assert(!restored.water);
    decodeMachine(&restored, snap.values, META);
    assert(restored.work == 862);
    snap.values[0] = 2;
    Upgrades previous = {};
    decodeMachine(&previous,snap.values,V2_META);
    assert(previous.work==862 && !previous.reserve.ethylene);
    snap.values[0] = 1;
    restored = {};
    decodeMachine(&restored, snap.values, OLD_META);
    assert(!restored.work);
    assert(restored.water == 500 && restored.debt == 0.75f && restored.tank.amount == 930 && restored.lane[6] == 89);
    const int oldWorld[] = {1,0,3,40,5,1234,90,120};
    World old = {};
    decodeWorld(&old,oldWorld,8);
    assert(old.pools[0].used && old.pools[0].energy==1234 && !old.pools[0].water && !old.pools[0].ethylene);
    World a = {}, b = {};
    importEnergy(a, 1);
    a.pools[31] = {true, -1, -4, 90, 71, 0, 100, GAS_CAPACITY};
    int d[1 + MAX_NETS * WIDTH];
    unsigned count = encodeWorld(&a, d);
    assert(count == 19);
    decodeWorld(&b, d, count - 1);
    assert(!b.pools[0].used);
    decodeWorld(&b, d, count);
    assert(b.pools[0].energy == 210700 && b.pools[1].dim == -1 && b.pools[1].hydrogen == 100 &&
           b.pools[1].oxygen == GAS_CAPACITY);
    unsigned rng = 17;
    auto randomAmount = [&](int max) { rng=rng*1664525u+1013904223u; return int(rng%(max+1)); };
    for (int n=0;n<1000;++n) {
        for (int i=0;i<MAX_NETS;++i)
            a.pools[i]={true,i%3-1,i,60,-i,1+randomAmount(NET_CAPACITY-1),randomAmount(GAS_CAPACITY),
                        randomAmount(GAS_CAPACITY),randomAmount(GAS_CAPACITY),randomAmount(GAS_CAPACITY),0};
        unsigned len=encodeWorld(&a,d);
        assert(len==1+MAX_NETS*WIDTH);
        b={};
        decodeWorld(&b,d,len);
        int copy[1+MAX_NETS*WIDTH];
        assert(encodeWorld(&b,copy)==len && std::equal(d,d+len,copy));
    }
    puts("PASS  1000 full network snapshots with 32000 randomized controller records");
    puts("PASS  sidecar migration, duplicates, malformed records, machine metadata and controller round trips");
}
#include <cstdlib>
#include "save.inc"
#include "local_supply.inc"
#include "industry.inc"
#include "machine_io.inc"
#include "gas_fairness.inc"
#include "flight.inc"
#include "grave.inc"
#include "wireless.inc"
#include "progression.inc"
#include "recipe_index.inc"
#include "process_guides.inc"
#include "gauges.inc"
#include "block_status.inc"
#include "../src/neighbours.h"
#include "neighbours.inc"
int main()
{
    neighbours::check();
    testGauges();
    testPersistence();
    persistence::testSaveHooks();
    resolveRecipes();
    supplyChecks::all();
    testPulls();
    testGeneratorFuel();
    testFactories();
    machineIoTests::run();
    testGas();
    testCrafting();
    recipeIndex::run();
    testIndustry();
    gasFairness::run();
    testFlight();
    testGrave();
    testWireless();
    testControllerLifetime();
    processGuides::run();
    progression::run();
    testBlockStatus();
}
