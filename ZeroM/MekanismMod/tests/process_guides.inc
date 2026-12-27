#include "../../common/include/workshop_machine.h"
#include "../include/screen_machine.h"
#include "../include/screen_industry.h"

namespace processGuides {
struct Coverage { int passes, meters, selections, samples; };

static void prepare(Machine &m, int type)
{
    terrain.clear();
    stock.clear();
    m.init();
    if (type != M_REACTOR) return;
    field<BlockPos>(&m,BE_POS) = {0,20,0};
    for (int x = -1; x <= 1; ++x)
        for (int y = 19; y <= 22; ++y)
            for (int z = 0; z <= 2; ++z)
                if (x || z != 1 || y == 19 || y == 22)
                    terrain[{x,y,z}] = ORE_BLOCK_ID * 16 + V_CASING;
    terrain[{0,20,0}] = GAS_BLOCK_ID * 16 + 1;
}

static void advance(Machine &m, int type, NetEnergy &net, int channels)
{
    testTime += IO_DELAY;
    gasTests::step(m,type,net,channels);
    if (type == M_INFUSE || type == M_CRUSH || type == M_ENRICH)
        for (int t=0; t<IO_DELAY; ++t) process(type,&m,m.slots,&m.up.tank);
}

// Check both manual placement and Triangle. A sample belongs in the left
// filter only when placed manually, so it uses a different path below.
static void place(Machine &m, int type, int slot, const Slot &s)
{
    auto noSmelting = [] { assert(false); return false; };
    assert(menuInputs::destination(type,s,noSmelting) == slot);
    if (slot == SLOT_IN) assert(menuInputs::ingredient(type,s,noSmelting));
    else assert(slot == SLOT_SECOND && menuInputs::second(type,s));
    addToSlot(m.slots,slot,s.item,s.aux,s.count);
}

// Read the gauge order from the actual embedded movie for each machine.
// The suffixes match the native BUILT_IN_SCREENS table in main.cpp.
static const char *nativeMeters(int type)
{
    switch (type) {
    case M_ENRICH:   return GAUGES_ZmMek0;
    case M_CRUSH:    return GAUGES_ZmMek1;
    case M_INFUSE:   return GAUGES_ZmMek4;
    case M_SEPARATOR: return GAUGES_ZmMekK;
    case M_REACTOR:  return GAUGES_ZmMekM;
    case M_BARREL:   return GAUGES_ZmMekO;
    case M_PURIFY:   return GAUGES_ZmMekT;
    case M_INJECT:   return GAUGES_ZmMekU;
    case M_DISSOLVE: return GAUGES_ZmMekV;
    case M_WASH:     return GAUGES_ZmMekW;
    case M_CRYSTAL:  return GAUGES_ZmMekX;
    case M_PRC:      return GAUGES_ZmMekY;
    case M_OVEN:     return GAUGES_ZmMek6;
    case M_CLOCHE:   return GAUGES_ZmMek7;
    default: assert(false); return "";
    }
}

struct Supply { int amount, row; };

static void checkMeters(const Machine &m, int type, const NetEnergy &net, const Supply *supply,
                        const WorkshopProcess &p, const WorkshopMachine &card, Coverage &checked)
{
    gauges::Levels levels = {};
    levels.routes = m.up.channels;
    levels.localWater = m.up.water;
    levels.pipeWater = net.water;
    levels.hydrogen = net.hydrogen;
    levels.oxygen = net.oxygen;
    levels.ethylene = net.ethylene;
    for (int inf=INF_CARBON; inf<NUM_INF; ++inf) levels.reserves[inf] = m.up.tank.amountOf(inf);
    const char *order = nativeMeters(type);
    for (const auto &meter : card.meters) {
        if (!*order) {
            assert(!meter.kind && !meter.source && !meter.change);
            continue;
        }
        const char k = *order++;
        assert(meter.kind && meter.kind <= WS_ETHYLENE && !strcmp(workshopResourceName(meter.kind),gauges::name(k)));
        auto reading = levels.read(type,k);
        const Supply &initial = supply[meter.kind];
        assert(reading.supply != gauges::OFFLINE && meter.source == initial.row);
        assert((meter.change < 0) == bool(meter.source));
        assert(meter.change == reading.amount - initial.amount);
        if (reading.supply == gauges::INFUSION && meter.source)
            assert(-meter.change * p.inputs[meter.source-1].batches == initial.amount);
        ++checked.meters;
    }
    assert(!*order);
}

static bool blank(const WorkshopSlot &s) { return !s.item && !s.count && !s.source; }

// The products go to the gas network. The pictured slots are an optional
// refill and its return, so test them separately from a single water split.
static void separator(const WorkshopRecipes &data, const WorkshopProcess &p,
                      const WorkshopMachine &card, Coverage &checked)
{
    using namespace workshop_recipes::data;
    assert(p.machine == Separator && p.layout.face == FACE_SEPARATOR);
    assert((p.product == Hydrogen || p.product == Oxygen) && !data.items[p.product].id);
    assert(p.yield == (p.product == Hydrogen ? 2 : 1));
    const auto &water = p.inputs[0];
    assert(water.item == Water && !data.items[Water].id && water.amount == 1 && water.batches == 1);
    assert(!p.inputs[1].item && !p.inputs[2].item);
    const auto &pass = card.pass[0], &next = card.pass[1];
    assert(blank(pass.left) && blank(next.left) && blank(next.centre) && blank(next.right));
    assert(pass.centre.item == WaterBucket && pass.centre.count == 1 && pass.centre.source == 1);
    assert(pass.right.item == Bucket && pass.right.count == 1 && !pass.right.source);

    Machine m = {};
    prepare(m,M_SEPARATOR);
    NetEnergy net = {};
    const int routes = PIPE_RF | PIPE_GAS | PIPE_FLUID;
    net.water = water.amount;
    net.energy = 99;
    advance(m,M_SEPARATOR,net,routes);
    assert(m.up.status == NO_POWER && net.energy == 99);
    net.energy = 100;
    advance(m,M_SEPARATOR,net,routes & ~PIPE_RF);
    assert(m.up.status == NO_RF);
    advance(m,M_SEPARATOR,net,routes & ~PIPE_GAS);
    assert(m.up.status == NO_GAS && net.energy == 100 && net.water == 1 && !net.hydrogen && !net.oxygen);
    advance(m,M_SEPARATOR,net,routes);
    assert(m.up.status == RUNNING && !net.energy && !net.water && net.hydrogen == 2 && net.oxygen == 1);
    assert(!m.slots[SLOT_IN].item && !m.slots[SLOT_OUT].item);
    Supply supply[WS_ETHYLENE+1] = {};
    supply[WS_WATER] = {water.amount,1};
    checkMeters(m,M_SEPARATOR,net,supply,p,card,checked);
    ++checked.selections;

    // A touching water source leaves the bucket alone. Removing the source
    // uses exactly one bucket for 1,000 splits, with no storage connection.
    const auto &in = data.items[pass.centre.item], &out = data.items[pass.right.item];
    place(m,M_SEPARATOR,SLOT_IN,{itemById(in.id),in.aux,pass.centre.count});
    field<BlockPos>(&m,BE_POS) = {0,20,0};
    terrain[{0,19,0}] = WATER << 4;
    net = {};
    net.energy = 100;
    advance(m,M_SEPARATOR,net,PIPE_RF | PIPE_GAS);
    assert(m.up.source && !m.up.water && !net.energy && net.hydrogen == 2 && net.oxygen == 1);
    assert(m.slots[SLOT_IN].item == itemById(WATER_BUCKET) && !m.slots[SLOT_OUT].item);
    terrain.clear();
    net = {};
    net.energy = 100;
    advance(m,M_SEPARATOR,net,PIPE_RF | PIPE_GAS);
    assert(!m.up.source && m.up.water == 999 && !net.energy && net.hydrogen == 2 && net.oxygen == 1);
    const auto &returned = m.slots[SLOT_OUT];
    assert(!m.slots[SLOT_IN].item && returned.item == itemById(out.id) && returned.aux == out.aux);
    assert(returned.count == pass.right.count && out.id == BUCKET);
    net.energy = 999 * 100;
    for (int i=0; i<1000 && m.up.water; ++i) advance(m,M_SEPARATOR,net,PIPE_RF | PIPE_GAS);
    assert(!net.energy && !m.up.water && net.hydrogen == 2000 && net.oxygen == 1000);
    assert(returned.item == itemById(BUCKET) && returned.count == 1 && stock.empty());
    ++checked.passes;
}

// Follow the pictured slots for one cycle. Derive resource changes from
// the actual finished machine, including reserves left after both passes.
static void diagram(const WorkshopRecipes &data, const WorkshopProcess &p, int type, Coverage &checked)
{
    using namespace workshop_recipes::data;
    const auto card = workshopMachine(&p);
    const auto labels = feedback::captions(type);
    assert(card.centre && labels.input && !strcmp(card.centre,labels.input));
    assert(card.right && labels.output && !strcmp(card.right,labels.output));
    assert(labels.second ? card.left && !strcmp(card.left,labels.second) : !card.left);
    assert(card.powered == (type != M_OVEN && type != M_BARREL));
    if (type == M_SEPARATOR) return separator(data,p,card,checked);

    Machine m = {};
    prepare(m,type);
    Supply supply[WS_ETHYLENE+1] = {};
    bool used[3] = {};
    for (int i=0; i<3; ++i) {
        const auto &s = p.inputs[i];
        assert(s.item < data.itemCount);
        if (!s.item || data.items[s.item].id) continue;
        int kind = s.item == Water ? WS_WATER : s.item == Hydrogen ? WS_HYDROGEN : WS_OXYGEN;
        assert((kind != WS_OXYGEN || s.item == Oxygen) && !supply[kind].row && s.batches == 1);
        supply[kind] = {s.amount,i+1};
        used[i] = true;
    }
    NetEnergy net = {};
    if (card.powered && type != M_REACTOR) net.energy = NET_CAPACITY;
    if (type != M_REACTOR) net.water = supply[WS_WATER].amount;
    net.hydrogen = supply[WS_HYDROGEN].amount;
    net.oxygen = supply[WS_OXYGEN].amount;
    const NetEnergy start = net;
    // No automatic pulls. The reactor only has the pictured bucket.
    const int channels = !card.powered ? 0 : type == M_REACTOR ? PIPE_RF : PIPE_RF | PIPE_GAS | PIPE_FLUID;
    Slot previous = {};
    auto put = [&](const WorkshopSlot &shown, int slot) {
        assert(shown.item && shown.item < data.itemCount && shown.count && shown.source <= 3);
        const auto &item = data.items[shown.item];
        Slot s = {itemById(item.id),item.aux,shown.count};
        if (!shown.source) {
            assert(previous.item == s.item && previous.aux == s.aux && previous.count == s.count);
            previous = {};
        } else if (type == M_REACTOR && slot == SLOT_SECOND) {
            assert(item.id == WATER_BUCKET && shown.count == 1);
            assert(shown.source == supply[WS_WATER].row && supply[WS_WATER].amount == WATER_CAPACITY);
        } else {
            const int i = shown.source-1;
            assert(!used[i] && shown.item == p.inputs[i].item && shown.count == processCost(&p.inputs[i],1));
            used[i] = true;
            if (type == M_INFUSE && slot == SLOT_SECOND) {
                const auto *src = infuseSource(s.item,s.aux);
                assert(src);
                int kind = src->type == INF_CARBON ? WS_CARBON : src->type == INF_REDSTONE ? WS_REDSTONE : WS_DIAMOND;
                supply[kind] = {src->amount * s.count,shown.source};
            }
        }
        place(m,type,slot,s);
    };

    int produced = 0;
    const int passes = p.product == Steel || p.product == SteelDust ? 2 : 1;
    for (int i=0; i<passes; ++i) {
        const auto &pass = card.pass[i];
        if (!blank(pass.left)) put(pass.left,SLOT_SECOND);
        put(pass.centre,SLOT_IN);
        assert(!previous.item && pass.right.item && pass.right.item < data.itemCount && !pass.right.source);
        int steps = 0;
        while ((!m.slots[SLOT_OUT].item || (type == M_REACTOR && m.up.work)) && steps < DECAY_CYCLES) {
            advance(m,type,net,channels);
            ++steps;
            if (type == M_REACTOR) {
                produced += net.energy;
                net.energy = 0;
            }
        }
        previous = m.slots[SLOT_OUT];
        const auto &out = data.items[pass.right.item];
        if (!previous.item || itemIdOf(previous.item) != out.id || previous.count != pass.right.count)
            fprintf(stderr,"%s pass %d expected %dx %s, got %dx ID %d after %d steps, status %d\n",
                    data.items[p.product].name,i+1,pass.right.count,out.name,previous.count,
                    previous.item ? itemIdOf(previous.item) : 0,steps,m.up.status);
        assert(previous.item == itemById(out.id) && previous.aux == out.aux && previous.count == pass.right.count);
        if (type == M_OVEN) assert(steps == OVEN_STEPS);
        if (type == M_BARREL) assert(steps == DECAY_CYCLES);
        if (type == M_REACTOR) assert(steps == REACTOR_CYCLES);
        takeFromSlot(m.slots,SLOT_OUT,previous.count);
        if (type == M_CLOCHE) {
            const auto &seed = m.slots[SLOT_IN];
            assert(seed.item == itemById(WHEAT_SEEDS) && seed.count == 1 && !seed.aux);
            assert(steps * IO_DELAY == 600 && start.energy - net.energy == 12000);
        } else assert(!m.slots[SLOT_IN].item);
        if (type == M_REACTOR) {
            Slot returned = m.slots[SLOT_SECOND];
            assert(returned.item == itemById(BUCKET) && !returned.aux && returned.count == 1);
            assert(!m.up.water && !net.water && produced == REACTOR_J*IO_DELAY*REACTOR_CYCLES);
        } else assert(!m.slots[SLOT_SECOND].item);
        ++checked.passes;
    }
    if (passes == 1) assert(blank(card.pass[1].left) && blank(card.pass[1].centre) && blank(card.pass[1].right));
    const auto &result = card.pass[passes-1].right;
    assert(result.item == p.product && result.count == p.yield && stock.empty());
    for (int i=0; i<3; ++i) {
        assert(used[i] == bool(p.inputs[i].item));
        checked.selections += used[i];
    }
    checkMeters(m,type,net,supply,p,card,checked);

    // An empty Filter works by hand. A single matching sample can also
    // pull the same batch from storage and must survive the operation.
    if (chemical(type) || type == M_PRC) {
        assert(blank(card.pass[0].left));
        const auto &input = card.pass[0].centre;
        const auto &item = data.items[input.item];
        Slot sample = {itemById(item.id),item.aux,1};
        assert(menuInputs::second(type,sample));
        addToSlot(m.slots,SLOT_SECOND,sample.item,sample.aux,1);
        insert(nullptr,item.id,item.aux,input.count);
        net = start;
        advance(m,type,net,PIPE_ALL);
        const Slot &left = m.slots[SLOT_SECOND], &out = m.slots[SLOT_OUT];
        assert(left.item == sample.item && left.aux == sample.aux && left.count == 1);
        assert(!stock.at(Key(item.id,item.aux)) && !m.slots[SLOT_IN].item);
        assert(out.item == previous.item && out.aux == previous.aux && out.count == previous.count);
        ++checked.samples;
    }
}

// Independently spend exactly the shopping list for requests of 1-9
// items. In these runs the reactor draws water over the fluid line.
static void run()
{
    const auto data = workshop_recipes::catalogue();
    const std::map<std::string,Key> parts = {
        {"Iron Ingot",{IRON_INGOT,0}}, {"Coal",{COAL,0}}, {"Coal Coke",{COAL_COKE,0}},
        {"Osmium Ore",{ORE_ITEM_ID,V_ORE}}, {"Gold Ore",{GOLD_ORE,0}}, {"Diamond",{DIAMOND,0}},
        {"Osmium Ingot",{OSMIUM_INGOT,0}}, {"Redstone",{REDSTONE,0}}, {"Wheat",{WHEAT,0}},
        {"Wheat Seeds",{WHEAT_SEEDS,0}},
        {"Infused Alloy",{INFUSED_ALLOY,0}}, {"Enriched Diamond",{ENRICHED_DIAMOND,0}},
        {"Osmium Clean Slurry",{OSMIUM_CLEAN_SLURRY,0}}, {"Bio Fuel",{BIO_FUEL,0}},
        {"Nuclear Waste",{NUCLEAR_WASTE,0}}, {"Fissile Fuel",{FISSILE_FUEL,0}},
        {"Uranium Ore",{ORE_ITEM_ID,V_URANIUM}}, {"Iron Ore",{IRON_ORE,0}},
        {"Iron Clump",{IRON_CLUMP,0}}, {"Gold Clump",{GOLD_CLUMP,0}}, {"Osmium Clump",{OSMIUM_CLUMP,0}},
        {"Iron Slurry",{IRON_SLURRY,0}}, {"Gold Slurry",{GOLD_SLURRY,0}}, {"Osmium Slurry",{OSMIUM_SLURRY,0}},
        {"Iron Clean Slurry",{IRON_CLEAN_SLURRY,0}}, {"Gold Clean Slurry",{GOLD_CLEAN_SLURRY,0}}
    };
    int trials = 0, gasTrials = 0;
    Coverage checked = {}, gas = {};
    std::set<int> gasProducts;
    for (int i=0; i<data.processCount; ++i) {
        const auto &p = data.processes[i];
        const auto &machine = data.items[p.machine], &product = data.items[p.product];
        int type = 0;
        while (type < NUM_MACHINES && progression::machine(type) != Key(machine.id,machine.aux)) ++type;
        assert(type < NUM_MACHINES);
        if (type == M_SEPARATOR) {
            assert(gasProducts.insert(p.product).second);
            diagram(data,p,type,gas);
            // Include a shortfall of one and the actual gas costs of the
            // Purifier, Injector, Dissolution Chamber and Reaction Chamber.
            for (int wanted : {1,2,3,4,5,6,7,8,9,20,40,80,100}) {
                Machine m = {};
                prepare(m,type);
                NetEnergy net = {};
                int batches = processBatches(&p,wanted,0);
                net.water = processCost(&p.inputs[0],batches);
                net.energy = NET_CAPACITY;
                for (int i=0; i<batches && net.water; ++i)
                    advance(m,type,net,PIPE_RF | PIPE_GAS | PIPE_FLUID);
                assert(!net.water && net.energy == NET_CAPACITY-100*batches);
                assert(net.hydrogen == 2*batches && net.oxygen == batches);
                int made = p.product == workshop_recipes::data::Hydrogen ? net.hydrogen : net.oxygen;
                assert(made == batches*p.yield && made >= wanted && made-p.yield < wanted);
                assert(!m.slots[SLOT_OUT].item && stock.empty());
                ++gasTrials;
            }
            continue;
        }
        diagram(data,p,type,checked);
        for (int wanted=1; wanted<=9; ++wanted) {
            Machine m = {};
            prepare(m,type);
            NetEnergy net = {};
            if (type != M_REACTOR) net.energy = NET_CAPACITY;
            Slot iron = {};
            int water = 0, produced = 0;
            int batches = processBatches(&p,wanted,0);
            assert(batches*p.yield >= wanted && (batches-1)*p.yield < wanted);
            for (int j=0; j<3; ++j) {
                const auto &s = p.inputs[j];
                if (!s.item) continue;
                assert(s.item < data.itemCount);
                const auto &part = data.items[s.item];
                int n = processCost(&s,batches);
                assert(n > 0);
                if (s.item == workshop_recipes::data::Hydrogen) net.hydrogen = n;
                else if (s.item == workshop_recipes::data::Oxygen) net.oxygen = n;
                else if (s.item == workshop_recipes::data::Water) water = n;
                else {
                    assert(parts.at(part.name) == Key(part.id,part.aux));
                    assert(j < 2);
                    Slot stack = {itemById(part.id),part.aux,n};
                    if (product.id == STEEL_INGOT && part.id == IRON_INGOT) iron = stack;
                    else place(m,type,j == 0 ? SLOT_IN : SLOT_SECOND,stack);
                }
            }
            auto convert = [&](int target, int count) {
                int actual = 0;
                for (int steps=0; actual < count && steps<2000; ++steps) {
                    if (water && !net.water) {
                        net.water = std::min(water,1000);
                        water -= net.water;
                    }
                    advance(m,type,net,PIPE_ALL);
                    if (type == M_REACTOR) {
                        produced += net.energy;
                        net.energy = 0; // an empty cube accepts each burst
                    }
                    Slot &out = m.slots[SLOT_OUT];
                    if (out.item) {
                        assert(itemIdOf(out.item)==target && !out.aux);
                        actual += out.count;
                        out = {};
                    }
                }
                const Slot &left = m.slots[SLOT_IN];
                bool ok = type == M_CLOCHE ? left.item == itemById(WHEAT_SEEDS) && left.count == 1 && !left.aux : !left.item;
                if (actual != count || !ok)
                    fprintf(stderr,"%s for %s wanted %d, expected %d of %d, got %d, status %d, centre %d, left %d, J %d\n",
                            machine.name,product.name,wanted,count,target,actual,m.up.status,
                            m.slots[SLOT_IN].count,m.slots[SLOT_SECOND].count,net.energy);
                assert(actual == count && ok);
            };
            if (product.id == STEEL_INGOT) {
                // Coal first, then move the iron into the centre.
                convert(COAL_COKE,batches);
                place(m,type,SLOT_SECOND,{itemById(COAL_COKE),0,batches});
                place(m,type,SLOT_IN,iron);
            }
            if (product.id == STEEL_DUST) {
                convert(ENRICHED_IRON,batches);
                place(m,type,SLOT_IN,{itemById(ENRICHED_IRON),0,batches});
            }
            convert(product.id,batches * p.yield);
            assert(!m.slots[SLOT_SECOND].item && !net.hydrogen && !net.oxygen && !net.water && !water);
            if (type == M_REACTOR) assert(produced == batches*REACTOR_J*IO_DELAY*REACTOR_CYCLES);
            if (type == M_PRC) assert(net.ethylene == 100*batches);
            if (type == M_CLOCHE) assert(net.energy == NET_CAPACITY - 12000*batches);
            if (type == M_INFUSE) {
                assert(m.up.tank.amountOf(INF_REDSTONE) == 0);
                assert(m.up.tank.amountOf(INF_CARBON) == (product.id == STEEL_DUST ? (batches%2)*20 : 0));
                assert(m.up.tank.amountOf(INF_DIAMOND) ==
                       (product.id == REINFORCED_ALLOY ? ((4-batches%4)%4)*20 : 0));
            }
            for (const auto &s : stock) assert(s.second == 0);
            ++trials;
        }
    }
    assert(data.processCount == 39 && gasProducts.size() == 2 && gasTrials == 26);
    assert(gas.passes == 2 && gas.selections == 2 && gas.meters == 6);
    assert(trials == 333 && checked.passes == 39 && checked.samples == 16);
    assert(checked.selections == 62 && checked.meters == 35);
    printf("PASS  %d diagrams, %d native passes, %d input links, %d gauge rows, %d filter samples and reactor bucket return\n",
           data.processCount,checked.passes+gas.passes,checked.selections+gas.selections,
           checked.meters+gas.meters,checked.samples);
    printf("PASS  %d machine runs using exactly the processing guide supplies, yields and unused reserves\n",trials);
    printf("PASS  %d Separator requests, 100 J (40 FE) per 1 mB water, 2 hydrogen and 1 oxygen together, source and bucket refill\n",gasTrials);
}
} // namespace processGuides
