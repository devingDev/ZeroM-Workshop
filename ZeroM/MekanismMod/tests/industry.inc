#include "../../common/include/pipez_crafting.h"
#include "../../common/include/pipez_controls.h"
#include "../../common/include/pipez_geometry.h"
#include "gas_contention.inc"
#include "cloche.inc"
#include "farm.inc"
#include "infusion.inc"
static void testShapes()
{
    for (unsigned mask=0;mask<64;++mask) {
        unsigned faces=0;
        int volume=0, count=0;
        pipez::mesh(mask,[&](const pipez::Bounds &box) {
            ++count;
            int size=1;
            for (int i=0;i<6;i+=2) {
                assert(box.v[i]>=0 && box.v[i+1]<=1 && box.v[i]<box.v[i+1]);
                size*=int((box.v[i+1]-box.v[i])*4);
            }
            volume+=size;
            for (int i=0;i<6;++i)
                if (box.v[pipez::bound(i)]==float(i&1)) faces|=1u<<i;
        });
        assert(faces==mask && volume==8+4*__builtin_popcount(mask) && count<=5);
    }
    assert(pipez::joins(0,54*16) && !pipez::joins(2,54*16));
    assert(pipez::joins(3,9*16) && !pipez::joins(2,254*16+4));
    assert(!pipez::slim(pipez::SINK));
    for (int d : {0,1,2,3,4,5,6,9})
        assert(pipez::joins(d,(ZM_BLOCK_PIPEZ << 4) | pipez::SINK) == (d == 3 || d == 5));
    assert(!pipez::joins(3,9*16+1)); // flowing water is not a source
    puts("PASS  all 64 pipe geometries, exact volume, endpoints and channel connections");
}
static void testPatterns()
{
    using namespace pipez;
    assert(!pattern(254,7) && !pattern(1,0));
    for (int i = 0; i <= 8; ++i)
        assert(batch(i) == std::min(4+4*i,16));
    for (int i = 0; i < 16; ++i) {
        assert(stopSignal(69*16+i) == (i>=8));
        assert(stopSignal(55*16+i) == (i>0));
    }
    assert(stopSignal(152*16) && !stopSignal(75*16) && stopSignal(76*16));
    assert(contains(u"Iron Ingot",u"ING") && !contains(u"Gold Ingot",u"iron"));
    Ingredient row[9] = {};
    row[6] = row[8] = {265,1,0};
    row[7] = {20,1,0};
    assert(matchGrid(row) == pattern(254,0));
    std::swap(row[6],row[7]);
    assert(!matchGrid(row));
    puts("PASS  pipe speeds, direct stop signals, search, shifted and malformed patterns");
    for (const auto &p : patterns) {
        assert(pattern(p.result.id,p.result.aux) == &p);
        Ingredient slots[9] = {};
        const char *shape = shapes[&p-patterns];
        for (int i = 0; i < 9; ++i) {
            if (*shape && shape[i] != '.') slots[i] = p.inputs[shape[i]-'1'];
            if (!*shape && i < 4) slots[8-i] = p.inputs[i];
        }
        assert(matchGrid(slots) == &p);
        std::map<Key,int> inventory;
        auto held = [&](Ingredient a) -> int & { return inventory[{a.id,a.aux}]; };
        auto take = [&](Ingredient a) { held(a) -= a.count; return a.count; };
        auto refund = [&](Ingredient a,int n) { held(a) += n; return true; };
        auto deliver = [&](Ingredient a) { held(a) += a.count; return true; };
        assert(craft(p,held,take,refund,deliver) == MISSING);
        for (auto a : p.inputs)
            if (a.count) held(a) = a.count;
        auto before = inventory;
        assert(craft(p,held,take,refund,[](Ingredient){ return false; }) == CANCELLED);
        assert(inventory == before);
        auto partial = [&](Ingredient a) { held(a) -= a.count-1; return a.count-1; };
        assert(craft(p,held,partial,refund,deliver) == CANCELLED);
        assert(inventory == before);
        assert(craft(p,held,take,refund,deliver) == CRAFTED);
        for (auto a : p.inputs)
            if (a.count) assert(!held(a));
        assert(held(p.result) == p.result.count);
    }
    puts("PASS  16 grid patterns, missing ingredients, partial take and failed delivery refunds");
}
static void testChemistry()
{
    for (int t = M_CUBE; t <= M_ULT_CUBE; ++t) {
        Upgrades cube = {};
        NetEnergy net = {};
        net.energy = NET_CAPACITY;
        assert(cubeStep(t,cube,net) == NO_RF && !cube.work);
        cube.channels = PIPE_RF;
        int cap = cubeCapacity(t);
        for (int phase : {1,-1}) {
            int target = phase > 0 ? cap : 0;
            for (int i = 0; i < cap && cube.work != target; ++i) {
                net.energy = phase > 0 ? NET_CAPACITY-1 : 1;
                int before = net.energy + PACKET_J*cube.work;
                assert(cubeStep(t,cube,net) == (phase > 0 ? CHARGING : DISCHARGING));
                assert(net.energy + PACKET_J*cube.work == before);
                assert(net.energy > 0 && net.energy < NET_CAPACITY);
            }
            auto state = persistence::encodeMachine(&cube);
            cube = {};
            persistence::decodeMachine(&cube,state.values,persistence::META);
            assert(cube.work == target);
            cube.channels = PIPE_RF;
            net.energy = NET_CAPACITY/2;
            cubeStep(t,cube,net);
            assert(cube.work == target && net.energy == NET_CAPACITY/2);
        }
    }
    puts("PASS  four Energy Cube tiers, RF isolation, exact energy conservation and save round trips");
    int ores[] = {IRON_ORE,GOLD_ORE,ORE_ITEM_ID}, ingots[] = {IRON_INGOT,GOLD_INGOT,OSMIUM_INGOT};
    int stages[] = {M_DISSOLVE,M_WASH,M_CRYSTAL,M_INJECT,M_PURIFY,M_CRUSH,M_ENRICH,M_SMELT};
    for (int metal = 0; metal < 3; ++metal)
        for (int yield = 3; yield <= 5; ++yield) {
            int id = ores[metal], count = 1;
            NetEnergy net = {};
            net.energy = NET_CAPACITY;
            net.hydrogen = net.oxygen = 1000;
            for (int i = yield == 5 ? 0 : yield == 4 ? 3 : 4; i < 8; ++i) {
                int type = stages[i];
                Machine m = {};
                m.init();
                addToSlot(m.slots,SLOT_IN,itemById(id),0,count);
                for (int j = 0; j < count; ++j) {
                    if (chemical(type))
                        routedIo(&api,&terrain,type,&m,m.slots,net,nullptr,m.up,PIPE_RF|PIPE_GAS|PIPE_WATER_SOURCE);
                    else {
                        field<int>(&m,BE_BURN) = OP_TICKS;
                        for (int k = 0; k < OP_TICKS; ++k) process(type,&m,m.slots,nullptr);
                    }
                }
                assert(!m.slots[SLOT_IN].item && m.slots[SLOT_OUT].count == yield);
                count = m.slots[SLOT_OUT].count;
                id = itemIdOf(m.slots[SLOT_OUT].item);
            }
            assert(id == ingots[metal]);
            if (yield == 5) assert(net.hydrogen == 720 && net.oxygen == 860 && net.energy == NET_CAPACITY-115000);
        }
    puts("PASS  3x, 4x and 5x processing for iron, gold and osmium through final ingots");
    stock.clear();
    terrain.clear();
    Machine m = {};
    m.init();
    NetEnergy net = {};
    net.energy = 15000;
    net.hydrogen = 80;
    net.oxygen = 40;
    auto tick = [&](int t, int mask) {
        routedIo(&api,&terrain,t,&m,m.slots,net,nullptr,m.up,mask);
        return m.up.status;
    };
    insert(nullptr,IRON_ORE,0,1);
    assert(tick(M_DISSOLVE,PIPE_ALL) == NEED_INPUT);
    addToSlot(m.slots,SLOT_SECOND,itemById(IRON_ORE),0,1);
    assert(tick(M_DISSOLVE,PIPE_RF) == NO_GAS);
    assert(tick(M_DISSOLVE,PIPE_RF|PIPE_GAS) == NO_ITEMS);
    addToSlot(m.slots,SLOT_IN,itemById(IRON_ORE),0,1);
    addToSlot(m.slots,SLOT_OUT,itemById(IRON_SLURRY),0,60);
    assert(tick(M_DISSOLVE,PIPE_RF|PIPE_GAS) == BLOCKED);
    assert(net.energy == 15000 && net.hydrogen == 80 && net.oxygen == 40);
    takeFromSlot(m.slots,SLOT_IN,1);
    takeFromSlot(m.slots,SLOT_OUT,60);
    assert(tick(M_DISSOLVE,PIPE_ALL) == RUNNING);
    assert(m.slots[SLOT_SECOND].count == 1 && !stock[Key(IRON_ORE,0)] && m.slots[SLOT_OUT].count == 5);
    assert(!net.energy && !net.hydrogen && !net.oxygen);
    assert(tick(M_WASH,PIPE_RF) == NEED_SOURCE);
    stock.clear();
    terrain.clear();
    puts("PASS  sample retention, blocked output, missing water, gas and item paths");
}
static void testAutomationSamples()
{
    for (int type : {M_PURIFY,M_INJECT,M_DISSOLVE,M_WASH,M_CRYSTAL,M_PRC}) {
        stock.clear();
        Machine m = {};
        NetEnergy net = {};
        net.energy = NET_CAPACITY;
        net.hydrogen = net.oxygen = 500;
        int id = type == M_PRC ? BIO_FUEL : type == M_WASH ? IRON_SLURRY :
                 type == M_CRYSTAL ? IRON_CLEAN_SLURRY : IRON_ORE;
        int count = type == M_PRC ? 2 : 1;
        insert(nullptr,id,0,count);
        Slot &sample = m.slots[SLOT_SECOND];
        sample = {itemById(id),0,1,true};
        if (type == M_PRC) addToSlot(m.slots,SLOT_IN,itemById(id),0,1);
        assert(gasTests::step(m,type,net) == BAD_INPUT);
        assert(stock[Key(id,0)] == count && m.slots[SLOT_IN].count == count-1);
        assert(sample.tagged && !m.slots[SLOT_OUT].item);
        assert(net.energy == NET_CAPACITY && net.hydrogen == 500 && net.oxygen == 500);
        addToSlot(m.slots,SLOT_IN,itemById(id),0,1);
        assert(gasTests::step(m,type,net) == RUNNING);
        assert(stock[Key(id,0)] == count && !m.slots[SLOT_IN].item && sample.tagged);
        sample.tagged = false;
        if (type == M_PRC) {
            sample.aux = 1;
            assert(gasTests::step(m,type,net) == BAD_INPUT && stock[Key(id,0)] == count);
            sample.aux = 0;
        }
        assert(gasTests::step(m,type,net) == RUNNING);
        assert(!stock[Key(id,0)] && !m.slots[SLOT_IN].item && sample.count == 1);
    }
    stock.clear();
    puts("PASS  six chemical and reaction samples reject tagged pulls and still allow manual batches");
}
static void testReaction()
{
    terrain.clear();
    stock.clear();
    Machine m = {};
    m.init();
    NetEnergy net = {};
    net.energy = 10000;
    net.water = 100;
    net.hydrogen = 80;
    auto run = [&](int t,int channels) {
        routedIo(&api,&terrain,t,&m,m.slots,net,&m.up.tank,m.up,channels);
    };
    addToSlot(m.slots,SLOT_SECOND,ourItem(BIO_FUEL),0,1);
    insert(nullptr,BIO_FUEL,0,2);
    run(M_PRC,PIPE_ALL|PIPE_NO_PULL);
    assert(!m.slots[SLOT_IN].item);
    run(M_PRC,PIPE_ALL);
    assert(net.energy == 10000 && net.water == 100 && m.slots[SLOT_IN].count == 2);
    run(M_GAS,PIPE_ALL);
    assert(net.hydrogen == 80);
    net.hydrogen += 20;
    run(M_PRC,PIPE_ALL|PIPE_NO_PUSH);
    assert(net.energy == 5000 && !net.water && !net.hydrogen && net.ethylene == 100);
    assert(m.slots[SLOT_OUT].item == ourItem(SUBSTRATE) && m.slots[SLOT_SECOND].count == 1);
    for (int i = 0; i < 3; ++i) run(M_GAS,PIPE_ALL);
    assert(net.energy == 65000 && net.ethylene == 40);
    for (int i = 0; i < 2; ++i) run(M_GAS,PIPE_ALL);
    assert(net.energy == 5000 + 100 * ETHYLENE_J && !net.ethylene);
    // As gas two Bio Fuel are worth more than burnt, even after the reaction and its hydrogen.
    assert(100 * ETHYLENE_J - 5000 - 50 * splitCost({}) > 2 * BIO_FUEL_TICKS * BIO_JOULES_PER_TICK);
    net.oxygen = 6000;
    for (int i = 0; i < 4; ++i) run(M_CHEM_TANK,PIPE_GAS);
    assert(net.oxygen == 4000 && m.up.reserve.oxygen == 2000);
    m.up.reserve.water = 1000;
    run(M_FLUID_TANK,PIPE_FLUID);
    assert(net.water == 334 && m.up.reserve.water == 666);
    m.up.sides[4] = FACE_OFF;
    auto saved = persistence::encodeMachine(&m.up);
    Upgrades loaded = {};
    persistence::decodeMachine(&loaded,saved.values,persistence::META);
    assert(loaded.sides[4] == FACE_OFF && loaded.reserve.water == 666 && loaded.reserve.oxygen == 2000);
    terrain.clear();
    stock.clear();
    puts("PASS  reaction inputs, hydrogen priority, ethylene burn, tank conservation and saved faces");
}
static void testBarrelSharing()
{
    using gasTests::step;
    // Eight waste from the Survival route. Two barrels take four minutes,
    // and a blocked output on either one leaves the other free to work.
    for (int blocked : {-1,0,1}) {
        Machine barrel[2] = {};
        NetEnergy net = {};
        stock.clear();
        insert(nullptr,NUCLEAR_WASTE,0,8);
        if (blocked >= 0) addToSlot(barrel[blocked].slots,SLOT_OUT,ourItem(DECAY_CORE),0,64);
        int cycles = blocked >= 0 ? 6 : 4;
        for (int i = 0; i < cycles * DECAY_CYCLES; ++i) {
            if (i == 4 * DECAY_CYCLES) {
                assert(!barrel[blocked].slots[SLOT_IN].item && !barrel[blocked].up.work);
                assert(stock[Key(NUCLEAR_WASTE,0)] == 4);
                takeFromSlot(barrel[blocked].slots,SLOT_OUT,64);
            }
            for (int k : {0,1}) {
                bool full = k == blocked && i < 4 * DECAY_CYCLES;
                int status = step(barrel[k],M_BARREL,net,full ? PIPE_ITEMS | PIPE_NO_PUSH : PIPE_ITEMS);
                assert(status == (full ? BLOCKED : RUNNING));
                assert(barrel[k].slots[SLOT_IN].count <= 1);
            }
        }
        int cores = stock[Key(DECAY_CORE,0)];
        for (Machine &m : barrel) {
            assert(!m.slots[SLOT_IN].item && !m.up.work);
            cores += m.slots[SLOT_OUT].count;
        }
        assert(cores == 8 && !stock[Key(NUCLEAR_WASTE,0)] && !net.energy);
    }
    Machine saved = {};
    NetEnergy net = {};
    addToSlot(saved.slots,SLOT_IN,ourItem(NUCLEAR_WASTE),0,3);
    insert(nullptr,NUCLEAR_WASTE,0,6);
    for (int i = 0; i < DECAY_CYCLES; ++i) step(saved,M_BARREL,net,PIPE_ITEMS);
    assert(saved.slots[SLOT_IN].count == 2 && saved.slots[SLOT_OUT].count == 1);
    assert(stock[Key(NUCLEAR_WASTE,0)] == 6);
    stock.clear();
    puts("PASS  eight waste through parallel barrels, blocked outputs, recovery and existing stacks");
}

static void testTankBuckets()
{
    terrain.clear();
    stock.clear();
    using gasTests::step;
    Machine tank = {};
    NetEnergy net = {};
    auto bucket = [&](int id) {
        tank.slots[SLOT_IN] = {itemById(id),0,1};
        tank.slots[SLOT_OUT] = {};
    };
    bucket(WATER_BUCKET);
    assert(step(tank,M_FLUID_TANK,net,PIPE_FLUID) == RUNNING);
    assert(tank.slots[SLOT_OUT].item==itemById(BUCKET) && tank.up.reserve.water==1000);
    for (int i=0; i<2; ++i) assert(step(tank,M_FLUID_TANK,net,PIPE_FLUID)==BUFFERING);
    assert(tank.up.reserve.water==666 && net.water==334);
    bucket(BUCKET);
    assert(step(tank,M_FLUID_TANK,net,0)==WATER_LOW && net.water==334);
    assert(step(tank,M_FLUID_TANK,net,PIPE_FLUID)==RUNNING && !net.water);
    assert(tank.slots[SLOT_OUT].item==itemById(WATER_BUCKET) && !tank.slots[SLOT_IN].item);
    for (int i=0; i<=WATER_CAPACITY; ++i) {
        tank.up.reserve.water=i;
        net.water=WATER_CAPACITY-i;
        bucket(BUCKET);
        assert(step(tank,M_FLUID_TANK,net,PIPE_FLUID)==RUNNING);
        assert(!net.water && !tank.up.reserve.water && !tank.slots[SLOT_IN].item);
        assert(tank.slots[SLOT_OUT].item==itemById(WATER_BUCKET));
        tank.up.reserve.water=RESERVE_CAP-i;
        net.water=GAS_CAPACITY-(WATER_CAPACITY-i);
        bucket(WATER_BUCKET);
        assert(step(tank,M_FLUID_TANK,net,PIPE_FLUID)==RUNNING);
        assert(net.water==GAS_CAPACITY && tank.up.reserve.water==RESERVE_CAP);
        assert(!tank.slots[SLOT_IN].item && tank.slots[SLOT_OUT].item==itemById(BUCKET));
    }
    bucket(WATER_BUCKET);
    assert(step(tank,M_FLUID_TANK,net,PIPE_FLUID)==CUBE_FULL && tank.slots[SLOT_IN].count==1);
    tank.up.reserve.water=900;
    net.water=99;
    bucket(BUCKET);
    assert(step(tank,M_FLUID_TANK,net,PIPE_FLUID)==WATER_LOW && tank.slots[SLOT_IN].count==1);
    assert(net.water+tank.up.reserve.water==999 && !tank.slots[SLOT_OUT].item);
    tank.slots[SLOT_OUT]={itemById(IRON_INGOT),0,1};
    assert(step(tank,M_FLUID_TANK,net,PIPE_FLUID)==BLOCKED && tank.slots[SLOT_IN].count==1);
    assert(net.water+tank.up.reserve.water==999);
    tank = {};
    net = {};
    assert(step(tank,M_FLUID_TANK,net,0)==LOCAL_TANK);
    for (int n=0; n<20; ++n) step(tank,M_FLUID_TANK,net,PIPE_WATER_SOURCE);
    assert(tank.up.reserve.water==RESERVE_CAP && !net.water && tank.up.status==CUBE_FULL);
    puts("PASS  2,002 full bucket transfers across tank and network, disconnected, short, blocked, full and Sink");
}

static void testIndustry()
{
    gardenTests::run();
    farmTests::run();
    gasTests::run();
    testBarrelSharing();
    infusionTests::run();
    Machine oven = {};
    oven.init();
    assert(ovenPrompt(oven.slots,NEED_INPUT)==BAKE_COAL);
    addToSlot(oven.slots,SLOT_IN,itemById(COAL),0,3);
    assert(ovenPrompt(oven.slots,RUNNING)==MAKING_COKE);
    for (int i=0; i<3*OVEN_STEPS; ++i) assert(ovenStep(oven.slots,oven.up)==RUNNING);
    assert(oven.slots[SLOT_OUT].item==ourItem(COAL_COKE) && oven.slots[SLOT_OUT].count==3);
    assert(ovenPrompt(oven.slots,RUNNING)==MOVE_COKE);
    addToSlot(oven.slots,SLOT_IN,itemById(IRON_INGOT),0,3);
    assert(ovenStep(oven.slots,oven.up)==NEED_INPUT);
    assert(ovenPrompt(oven.slots,NEED_INPUT)==MOVE_COKE);
    addToSlot(oven.slots,SLOT_SECOND,ourItem(COAL_COKE),0,3);
    assert(ovenStep(oven.slots,oven.up)==BLOCKED);
    assert(ovenPrompt(oven.slots,BLOCKED)==OVEN_BLOCKED);
    takeFromSlot(oven.slots,SLOT_OUT,3);
    assert(ovenPrompt(oven.slots,RUNNING)==MAKING_STEEL);
    for (int i=0; i<3*OVEN_STEPS; ++i) assert(ovenStep(oven.slots,oven.up)==RUNNING);
    assert(oven.slots[SLOT_OUT].item==ourItem(STEEL_INGOT) && oven.slots[SLOT_OUT].count==3);
    assert(ovenPrompt(oven.slots,RUNNING)==TAKE_STEEL);
    assert(!oven.slots[SLOT_SECOND].item && !oven.slots[SLOT_IN].item);
    // The big one works at its own pace, and what one has begun does not count for the other.
    Machine big = {};
    big.init();
    auto steps = [&](int most) { int n = 0; while (n < most && !big.slots[SLOT_OUT].item) { ++n; assert(ovenStep(big.slots,big.up,true)==RUNNING); } return n; };
    addToSlot(big.slots,SLOT_IN,itemById(COAL),0,4);
    assert(steps(9999) == SLOW_COKE_STEPS && SLOW_COKE_STEPS * IO_DELAY == 90 * 20);
    assert(big.slots[SLOT_OUT].count==3 && big.slots[SLOT_IN].count==1);
    takeFromSlot(big.slots,SLOT_OUT,3);
    assert(steps(SLOW_COKE_STEPS - 1) == SLOW_COKE_STEPS - 1);
    takeFromSlot(big.slots,SLOT_IN,1);
    addToSlot(big.slots,SLOT_IN,itemById(IRON_INGOT),0,1);
    addToSlot(big.slots,SLOT_SECOND,ourItem(COAL_COKE),0,1);
    assert(steps(9999) == SLOW_STEEL_STEPS && SLOW_STEEL_STEPS * IO_DELAY == 60 * 20 && big.slots[SLOT_OUT].item == ourItem(STEEL_INGOT));
    puts("PASS  unpowered oven, blocked output, three coal and iron to three starter steel");
    // All possible output headroom, both recipes, both sizes and mismatched input quantities.
    int trials = 0;
    for (bool slow : {false,true}) for (bool steel : {false,true})
        for (int input=1; input<=8; ++input) for (int fuel=0; fuel<=8; ++fuel) for (int held=0; held<=64; ++held) {
            Machine t = {};
            t.init();
            auto *out = ourItem(steel ? STEEL_INGOT : COAL_COKE);
            addToSlot(t.slots,SLOT_IN,itemById(steel ? IRON_INGOT : COAL),0,input);
            if (fuel) addToSlot(t.slots,SLOT_SECOND,ourItem(COAL_COKE),0,fuel);
            if (held) addToSlot(t.slots,SLOT_OUT,out,0,held);
            t.up.lane[0] = steel;
            t.up.work = ovenDuration(slow,steel) - 1;
            const int n = std::min({slow ? 3 : 1,input,steel ? fuel : input,64-held});
            assert(ovenLoad(t.slots,slow,steel) == n);
            int state = ovenStep(t.slots,t.up,slow);
            assert(state == (n ? RUNNING : steel && !fuel ? NEED_INPUT : BLOCKED));
            assert(t.slots[SLOT_IN].count == input-n && t.slots[SLOT_SECOND].count == fuel-(steel ? n : 0));
            assert(t.slots[SLOT_OUT].count == held+n);
            ++trials;
        }
    Machine start = {};
    start.init();
    auto *s = start.slots;
    addToSlot(s,SLOT_IN,itemById(COAL),0,3);
    int ticks = 0;
    for (int i=0; i<SLOW_COKE_STEPS; ++i) {
        assert(!s[SLOT_OUT].count && ovenStep(s,start.up,true)==RUNNING);
        ticks += IO_DELAY;
    }
    assert(s[SLOT_OUT].count == 3 && !s[SLOT_IN].count);
    assert(transferMachineStack(s,SLOT_OUT,s,SLOT_SECOND,64)==3);
    addToSlot(s,SLOT_IN,itemById(IRON_INGOT),0,3);
    for (int i=0; i<SLOW_STEEL_STEPS; ++i) {
        assert(!s[SLOT_OUT].count && ovenStep(s,start.up,true)==RUNNING);
        ticks += IO_DELAY;
    }
    assert(s[SLOT_OUT].count==3 && s[SLOT_OUT].item==ourItem(STEEL_INGOT) && !s[SLOT_IN].count && !s[SLOT_SECOND].count);
    assert(ticks==150*20 && ovenSeconds(180,1)==90 && ovenSeconds(180,2)==89);
    takeFromSlot(s,SLOT_OUT,3);
    addToSlot(s,SLOT_IN,itemById(COAL),0,3);
    start.up.lane[0]=0;
    start.up.work=SLOW_COKE_STEPS-1;
    rejectOutput=true;
    assert(ovenStep(s,start.up,true)==BLOCKED && !s[SLOT_OUT].count && s[SLOT_IN].count==3);
    rejectOutput=false;
    assert(ovenStep(s,start.up,true)==RUNNING && s[SLOT_OUT].count==3 && !s[SLOT_IN].count);
    printf("PASS  brick oven, 3 coal + 3 iron -> 3 steel in %d s, %d load checks and refused delivery retry\n",ticks/20,trials);
    assert(infuseSource(ourItem(COAL_COKE),0)->amount==40);
    for (int stored=0; stored<=RESERVE_CAP;stored+=16)
        for (int pool=0;pool<=GAS_CAPACITY;pool+=8) {
            int a=stored,b=pool;
            balanceReserve(a,b);
            assert(a>=0 && a<=RESERVE_CAP && b>=0 && b<=GAS_CAPACITY && a+b==stored+pool);
            int target = controllerShare(stored+pool);
            assert(std::abs(b-pool)<=500 && std::abs(b-target)<=std::abs(pool-target));
            assert(target>=std::min(100,stored+pool) && target<=GAS_CAPACITY);
        }
    for (int total=0; total<=GAS_CAPACITY+4*RESERVE_CAP; total+=13) {
        int pool = std::min(total,GAS_CAPACITY), left = total - pool;
        int tanks[4] = {};
        for (auto &t : tanks) { t=std::min(left,RESERVE_CAP); left-=t; }
        for (int i=0; i<128; ++i)
            for (auto &t : tanks) balanceReserve(t,pool);
        int before = pool, sum = pool;
        for (auto &t : tanks) {
            balanceReserve(t,pool);
            assert(before==pool && t>=0 && t<=RESERVE_CAP);
            sum+=t;
        }
        assert(sum==total);
    }
    puts("PASS  1002001 tank balance cases, 4 tanks settle without cycling, first bucket shared");
    testTankBuckets();
    testShapes();
    testAutomationSamples();
    testReaction();
    testChemistry();
    testPatterns();
    pipez::Routes routes;
    int ctrl[3] = {};
    auto read = [](int x, int y, int z) { return terrain[{x,y,z}]; };
    auto route = [&]() { return routes.find(read, 0,20,0,ctrl); };
    const int pipe = 254 << 4;
    terrain[{2,20,0}] = pipe + 8;
    for (int i : {0,2,3,4,5}) {
        terrain[{1,20,0}] = pipe + i;
        assert(route() == pipez::channels(i));
    }
    int8_t sides[6] = {};
    int expected[] = {PIPE_ALL,PIPE_ITEMS|PIPE_NO_PUSH,PIPE_ITEMS|PIPE_NO_PULL,PIPE_RF,PIPE_FLUID,PIPE_GAS,0};
    for (int mode = FACE_AUTO; mode <= FACE_OFF; ++mode) {
        sides[5] = mode;
        assert(routes.find(read,0,20,0,ctrl,sides) == expected[mode]);
    }
    terrain[{1,20,0}] = pipe + pipez::RF;
    terrain[{0,20,1}] = pipe + pipez::GAS;
    terrain[{1,20,1}] = pipe + pipez::UNIVERSAL;
    terrain[{2,20,1}] = pipe + pipez::GAS;
    assert(route() == (PIPE_RF | PIPE_GAS));
    terrain[{2,20,1}] = pipe + pipez::FLUID;
    assert(route() == PIPE_RF);
    terrain[{0,20,-1}] = pipe + pipez::FLUID;
    terrain[{0,20,-2}] = WATER << 4;
    assert(route() == (PIPE_RF | PIPE_WATER_SOURCE));
    terrain[{1,20,0}] = pipe + pipez::EXTRACT;
    assert(route() == PIPE_WATER_SOURCE);
    puts("PASS  isolated pipe types, merged routes, source water and disconnected lines");

    terrain.clear();
    stock.clear();
    Machine m = {};
    m.init();
    field<BlockPos>(&m, BE_POS) = {0,20,0};
    NetEnergy net = {};
    auto tick = [&](int type, int mask) {
        routedIo(&api, &terrain, type, &m, m.slots, net, &m.up.tank, m.up, mask);
    };
    insert(nullptr, FISSILE_FUEL,0,1);
    tick(M_REACTOR, PIPE_ALL);
    assert(m.up.status == NO_SHELL);
    for (int x = -1; x <= 1; ++x)
        for (int y = 19; y <= 22; ++y)
            for (int z = 0; z <= 2; ++z)
                if (x || z != 1 || y == 19 || y == 22)
                    terrain[{x,y,z}] = ORE_BLOCK_ID * 16 + V_CASING;
    terrain[{0,20,0}] = GAS_BLOCK_ID * 16 + 1;
    tick(M_REACTOR, PIPE_ALL);
    assert(m.up.status == NO_WATER && !net.energy);
    addToSlot(m.slots, SLOT_SECOND, itemById(WATER_BUCKET), 0, 1);
    tick(M_REACTOR, PIPE_RF);
    assert(m.up.status == NO_FUEL && !net.energy && m.slots[SLOT_SECOND].item == itemById(BUCKET));
    tick(M_REACTOR, PIPE_ALL);
    assert(net.energy == REACTOR_J * IO_DELAY && m.up.water == 950);
    terrain[{0,19,0}] = pipe + pipez::UNIVERSAL;
    bool source = false;
    assert(formed(&terrain, field<BlockPos>(&m, BE_POS), source));
    terrain[{1,20,2}] = 0;
    tick(M_REACTOR, PIPE_ALL);
    assert(m.up.status == NO_SHELL && m.up.work == REACTOR_CYCLES - 1);
    terrain[{1,20,2}] = ORE_BLOCK_ID * 16 + V_CASING;
    net.energy = NET_CAPACITY;
    tick(M_REACTOR, PIPE_ALL);
    assert(m.up.status == FULL_POWER && m.up.water == 950);
    for (int i = 1; i < REACTOR_CYCLES; ++i) {
        net.energy = 0;
        tick(M_REACTOR, PIPE_ALL);
        assert(net.energy == REACTOR_J * IO_DELAY);
    }
    const int wastes = REACTOR_CYCLES / REACTOR_WASTE;
    assert(m.up.water == 0 && !m.up.work && stock[Key(NUCLEAR_WASTE,0)] == wastes - 1 && m.slots[2].count == 1);
    tick(M_REACTOR, PIPE_ALL);
    assert(stock[Key(NUCLEAR_WASTE,0)] == wastes && !m.slots[2].item);
    stock[Key(NUCLEAR_WASTE,0)] = 1;
    for (int i = 0; i < DECAY_CYCLES; ++i)
        tick(M_BARREL, PIPE_ITEMS);
    assert(!m.slots[0].item && !stock[Key(NUCLEAR_WASTE,0)]);
    assert(m.slots[2].item==ourItem(DECAY_CORE) && m.slots[2].count==1);
    takeFromSlot(m.slots,SLOT_OUT,1);
    puts("PASS  reactor shell, coolant and fuel accounting, shutdown, waste transfer and decay");

    // Run a full-height mine with the real reactor, including simulated unloads.
    Machine quarry = {};
    quarry.init();
    field<BlockPos>(&quarry, BE_POS) = {40,255,0};
    const int blocks = quarryLimit(255);
    for (int y = 1; y <= 253; ++y)
        for (int x = 37; x <= 43; ++x)
            for (int z = -3; z <= 3; ++z)
                terrain[{x,y,z}] = IRON_ORE << 4;
    addToSlot(quarry.slots, SLOT_IN, itemById(QUARRY_CARD), 0, 1);
    net = {};
    stock.clear();
    insert(nullptr,FISSILE_FUEL,0,300);
    int pulses = 0;
    const int turns = (blocks + BUILDER_BLOCKS - 1) / BUILDER_BLOCKS;
    for (int i = 0; i <= turns; ++i) {
        tick(M_REACTOR, PIPE_ALL | PIPE_WATER_SOURCE);
        if (m.up.status == RUNNING) ++pulses;
        else assert(m.up.status == FULL_POWER);
        routedIo(&api, &terrain, M_BUILDER, &quarry, quarry.slots, net, &quarry.up.tank, quarry.up, PIPE_ALL);
        assert(quarry.up.status == (i == turns ? FINISHED : RUNNING));
        assert(quarry.up.work == std::min((i + 1) * BUILDER_BLOCKS, blocks));
        if (i % 97 == 0) {
            for (Machine *machine : {&quarry, &m}) {
                auto state = persistence::encodeMachine(&machine->up);
                machine->up = {};
                machine->init();
                persistence::decodeMachine(&machine->up, state.values, persistence::META);
            }
        }
    }
    assert(stock[Key(IRON_ORE,0)] == blocks);
    assert(net.energy == pulses * REACTOR_J * IO_DELAY - blocks * BUILDER_COST);
    assert(stock[Key(NUCLEAR_WASTE,0)] + m.slots[SLOT_OUT].count == pulses / REACTOR_WASTE);
    assert(300 - stock[Key(FISSILE_FUEL,0)] == (pulses + REACTOR_CYCLES - 1) / REACTOR_CYCLES);
    puts("PASS  full 12,397-block quarry, reactor fuel, energy and waste across 64 metadata reloads");

    terrain.clear();
    stock.clear();
    m = {};
    m.init();
    field<BlockPos>(&m, BE_POS) = {0,20,0};
    terrain[{-3,18,-3}] = CHEST << 4;
    terrain[{-2,18,-3}] = (ORE_BLOCK_ID << 4) | V_CASING;
    terrain[{-1,18,-3}] = IRON_ORE << 4;
    tick(M_BUILDER, PIPE_ALL);
    assert(m.up.status == NO_CARD && !m.up.work);
    m.slots[SLOT_IN] = {itemById(QUARRY_CARD),0,1,true};
    tick(M_BUILDER,PIPE_ALL);
    assert(m.up.status == BAD_INPUT && !m.up.work && m.slots[SLOT_IN].tagged);
    Slot returned = {};
    assert(transferMachineStack(m.slots,SLOT_IN,&returned,0,1,true) == 1);
    assert(returned.tagged && returned.item == itemById(QUARRY_CARD) && !m.slots[SLOT_IN].item);
    m.slots[SLOT_IN] = {itemById(QUARRY_CARD),1,1};
    tick(M_BUILDER,PIPE_ALL);
    assert(m.up.status == BAD_INPUT && !m.up.work);
    takeFromSlot(m.slots,SLOT_IN,1);
    addToSlot(m.slots, SLOT_IN, itemById(QUARRY_CARD), 0, 1);
    tick(M_BUILDER, PIPE_ITEMS);
    assert(m.up.status == NO_RF);
    net.energy = BUILDER_COST;
    locked = true;
    tick(M_BUILDER, PIPE_ALL);
    assert(m.up.status == BLOCKED && m.up.work == 2 && net.energy == BUILDER_COST);
    locked = false;
    terrain[{0,18,-3}] = DIAMOND_ORE << 4;      // another kind right behind it waits for the next exchange
    tick(M_BUILDER, PIPE_RF);
    assert(m.up.status == RUNNING && m.up.work == 3 && read(0,18,-3));
    assert(!read(-1,18,-3) && read(-2,18,-3) && read(-3,18,-3));
    assert(!net.energy && m.slots[2].item == itemById(IRON_ORE));
    tick(M_BUILDER, PIPE_RF);
    assert(m.up.status == BLOCKED && read(0,18,-3));
    tick(M_BUILDER, PIPE_ALL);
    assert(stock[Key(IRON_ORE,0)] == 1 && m.up.status == NO_POWER && read(0,18,-3));
    net.energy = 100000;
    tick(M_SEPARATOR, PIPE_RF);
    assert(!net.hydrogen && m.up.status == NO_GAS);
    tick(M_SEPARATOR, PIPE_GAS | PIPE_RF | PIPE_WATER_SOURCE);
    assert(net.hydrogen == 20);
    tick(M_GAS, PIPE_GAS);
    assert(net.hydrogen == 20);
    tick(M_GAS, PIPE_GAS | PIPE_RF);
    assert(!net.hydrogen);
    puts("PASS  quarry card, protected blocks, failed edits, backpressure, item export and gas routing");
}
