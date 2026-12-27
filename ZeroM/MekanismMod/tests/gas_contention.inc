// Live machine exchanges, same recipes, costs and lane ticks as the Vita.
// The host harness supplies an unbounded store, a clock and a block map.
namespace gasTests {
static const int WATER_NETWORK = PIPE_ALL | PIPE_WATER_SOURCE;
static int step(Machine &m, int type, NetEnergy &net, int channels = WATER_NETWORK)
{
    routedIo(&api,&terrain,type,&m,m.slots,net,&m.up.tank,m.up,channels);
    assert(net.energy >= 0 && net.energy <= NET_CAPACITY);
    for (int n : {net.hydrogen,net.oxygen,net.ethylene,net.water})
        assert(n >= 0 && n <= GAS_CAPACITY);
    return m.up.status;
}

static void testSeparatorStartup()
{
    terrain.clear();
    stock.clear();
    for (int speed = 1; speed <= 8; ++speed)
        for (int energy = 0; energy <= 8; ++energy) {
            // A separate fast machine at each phase of the same grid.
            // Even the last one to load must wait for the burner's poll.
            for (int phase = 0; phase < IO_DELAY; ++phase) {
                Machine sep[IO_DELAY] = {}, gen = {};
                NetEnergy net = {};
                net.energy = NET_CAPACITY/2;
                for (int t = 0; t < 4 * IO_DELAY; ++t) {
                    testTime = uint32_t(t) - 17;
                    Machine &m = sep[t % IO_DELAY];
                    m.up.n[UP_SPEED] = speed;
                    m.up.n[UP_ENERGY] = energy;
                    step(m,M_SEPARATOR,net);
                    if (t % IO_DELAY == phase) step(gen,M_GAS,net);
                    assert(net.energy == NET_CAPACITY/2 && !net.hydrogen && !net.oxygen);
                }
            }
            // Without a burner, passive production starts on the second
            // exchange. An actual request can run on the very first one.
            Machine sep = {}, fresh = {}, injector = {};
            sep.up.n[UP_SPEED] = speed;
            sep.up.n[UP_ENERGY] = energy;
            fresh.up = sep.up;
            NetEnergy net = {};
            net.energy = NET_CAPACITY;
            step(sep,M_SEPARATOR,net);
            assert(net.energy == NET_CAPACITY && !net.hydrogen);
            testTime += IO_DELAY;
            step(sep,M_SEPARATOR,net);
            assert(net.energy < NET_CAPACITY && net.hydrogen);
            net = {};
            net.energy = NET_CAPACITY;
            net.hydrogen = 39;
            addToSlot(injector.slots,SLOT_IN,itemById(IRON_ORE),0,1);
            assert(step(injector,M_INJECT,net) == NEED_H2);
            step(fresh,M_SEPARATOR,net);
            assert(net.hydrogen == 41 && net.oxygen == 1 && net.energy == NET_CAPACITY-splitCost(fresh.up));
        }
    Machine standard = {};
    NetEnergy net = {};
    net.energy = NET_CAPACITY;
    step(standard,M_SEPARATOR,net);
    assert(net.hydrogen == 20 && net.oxygen == 10 && net.energy == NET_CAPACITY-1000);
    puts("PASS  720 starts with ten fast Separators, immediate gas requests and normal stock startup");
}

static void testSeparateLines()
{
    terrain.clear();
    stock.clear();
    Machine sep = {}, gen = {};
    field<BlockPos>(&sep,BE_POS) = {0,20,0};
    NetEnergy net = {};
    net.energy = 399000;   // 159,600 FE
    net.hydrogen = 80;
    stateReads = bucketLookups = 0;
    for (int n=0; n<1000; ++n) {
        assert(step(sep,M_SEPARATOR,net,PIPE_RF) == NO_GAS);
        assert(step(gen,M_GAS,net,PIPE_RF) == NO_GAS);
    }
    assert(!stateReads && !bucketLookups && !net.demand.burnerTick);
    assert(field<int>(&sep,BE_BURN)==997 && field<int>(&sep,BE_BURN_MAX)==1000);
    assert(field<int>(&gen,BE_COOK)==997 && field<int>(&gen,BE_COOK_MAX)==1000);
    assert(!field<int>(&sep,BE_COOK) && !field<int>(&gen,BE_BURN));
    openBe = &sep;
    assert(step(sep,M_SEPARATOR,net,PIPE_RF|PIPE_WATER_SOURCE) == NO_GAS);
    assert(sep.up.source && !stateReads && !bucketLookups);
    terrain[{0,19,0}] = ZM_BLOCK_PIPEZ*16 + pipez::SINK;
    assert(step(sep,M_SEPARATOR,net,PIPE_GAS) == NO_RF && sep.up.source);
    assert(!field<int>(&sep,BE_BURN) && field<int>(&sep,BE_COOK) == 80);
    assert(net.energy == 399000 && net.hydrogen == 80 && !net.oxygen);
    sep.up.sides[0] = FACE_OFF;
    assert(step(sep,M_SEPARATOR,net,PIPE_GAS | PIPE_RF) == NEED_WATER && !sep.up.source);
    sep.up.sides[0] = FACE_FLUID;
    assert(step(sep,M_SEPARATOR,net,PIPE_GAS | PIPE_RF) == RUNNING && sep.up.source);
    assert(net.energy == 398000 && net.hydrogen == 100 && net.oxygen == 10);
    assert(field<int>(&sep,BE_BURN)==995 && field<int>(&sep,BE_COOK)==100);
    sep.slots[SLOT_IN] = {itemById(WATER_BUCKET),0,1,true};
    net.energy = NET_CAPACITY;
    assert(step(sep,M_SEPARATOR,net,PIPE_GAS | PIPE_RF) == BAD_INPUT);
    assert(field<int>(&sep,BE_BURN)==1000 && sep.slots[SLOT_IN].tagged);
    assert(net.energy == NET_CAPACITY && net.hydrogen == 100 && net.oxygen == 10);
    assert(step(sep,M_SEPARATOR,net,0) == NO_RF && sep.up.source);
    assert(!field<int>(&sep,BE_BURN) && !field<int>(&sep,BE_COOK));
    openBe = nullptr;
    terrain.clear();
    puts("PASS  Independent RF, water and gas meters, 1,000 paused polls with no scans, Sink and blocked face");
}

static void testIdleSource()
{
    terrain.clear();
    Machine sep = {};
    field<BlockPos>(&sep,BE_POS) = {0,20,0};
    NetEnergy net = {};
    net.energy = NET_CAPACITY;
    net.hydrogen = GAS_CAPACITY;
    stateReads = bucketLookups = 0;
    for (int i = 0; i < 1000; ++i)
        step(sep,M_SEPARATOR,net,PIPE_ALL);
    assert(!stateReads && !bucketLookups && !sep.up.rate && sep.up.status == H2_FULL);
    terrain[{0,19,0}] = WATER << 4;
    step(sep,M_SEPARATOR,net,PIPE_ALL);
    assert(!stateReads);
    openBe = &sep;
    step(sep,M_SEPARATOR,net,PIPE_ALL);
    assert(sep.up.source && stateReads == 1);
    openBe = nullptr;
    terrain.clear();
    step(sep,M_SEPARATOR,net,PIPE_ALL);
    assert(stateReads == 1);
    openBe = &sep;
    step(sep,M_SEPARATOR,net,PIPE_ALL);
    assert(!sep.up.source && stateReads == 7);
    step(sep,M_SEPARATOR,net);
    assert(sep.up.source && stateReads == 7 && !bucketLookups);
    openBe = nullptr;
    net.hydrogen = 0;
    net.energy = 0;
    step(sep,M_SEPARATOR,net,PIPE_ALL);
    assert(stateReads == 7 && !bucketLookups && sep.up.status == NO_POWER);
    net.energy = NET_CAPACITY;
    step(sep,M_SEPARATOR,net,PIPE_ALL);
    assert(!sep.up.source && stateReads == 13 && bucketLookups == 2 && !net.hydrogen);
    assert(sep.up.status == NEED_WATER);
    Machine gen = {};
    step(gen,M_GAS,net);
    step(sep,M_SEPARATOR,net);
    assert(sep.up.status == WAIT_GAS_JOB && !sep.up.rate && !net.hydrogen);
    net.demand = {};
    step(sep,M_SEPARATOR,net);
    assert(sep.up.status == RUNNING && sep.up.rate && net.hydrogen);
    puts("PASS  1,000 full idle polls without water scans or bucket lookups, source display on reopening");
    puts("PASS  Separator reports full, low power, missing water, pending demand and working");
}

static void testBurnerIdle()
{
    terrain.clear();
    stock.clear();
    // Fresh network, renewable water, 30 minutes idle in every tick order.
    // At most one exchange can run before a new burner first announces itself.
    const int types[] = {M_GENERATOR,M_SEPARATOR,M_GAS};
    int order[] = {0,1,2};
    do {
        Machine m[3] = {};
        NetEnergy net = {};
        net.energy = NET_CAPACITY;
        Slot coal = {itemById(COAL),0,8};
        m[0].slots[SLOT_SECOND] = coal;
        for (int i = 0; i < 3600; ++i) {
            testTime = uint32_t(i * IO_DELAY) - 97;
            for (int k : order) step(m[k],types[k],net);
        }
        int used = (coal.count - m[0].slots[SLOT_SECOND].count) * fuelTicks(coal) - field<int>(&m[0],BE_BURN);
        assert(used >= 0 && used <= 5 && net.energy == NET_CAPACITY);
        assert(net.hydrogen <= 20 && net.oxygen <= 10);
    } while (std::next_permutation(order,order+3));

    // After one 2,000 FE job the generator should spend exactly 250 mB.
    // Previously the pair could then drain all the gas and the controller.
    for (int s = 0; s < IO_DELAY; ++s)
        for (int g = 0; g < IO_DELAY; ++g) {
            Machine sep = {}, gen = {};
            NetEnergy net = {};
            net.energy = NET_CAPACITY - 5000;
            net.hydrogen = net.oxygen = GAS_CAPACITY;
            for (int t = 0; t < 10000; ++t) {
                testTime = uint32_t(t) - 81;
                if (t % IO_DELAY == s) step(sep,M_SEPARATOR,net);
                if (t % IO_DELAY == g) step(gen,M_GAS,net);
            }
            assert(net.energy == NET_CAPACITY && net.hydrogen == GAS_CAPACITY-250 && net.oxygen == GAS_CAPACITY);
        }
    puts("PASS  idle Heat, Separator and Burner in six orders, exact 250 mB backup across 100 phases");
}

static void testBurnerDemand()
{
    for (int speed = 0; speed <= 8; ++speed)
        for (int energy = 0; energy <= 8; ++energy) {
            stock.clear();
            Machine sep = {}, gen = {}, injector = {};
            sep.up.n[UP_SPEED] = speed;
            sep.up.n[UP_ENERGY] = energy;
            NetEnergy net = {};
            net.energy = NET_CAPACITY;
            net.hydrogen = 39;
            addToSlot(sep.slots,SLOT_IN,itemById(WATER_BUCKET),0,1);
            for (int t = 0; t < 300; ++t) {
                testTime = uint32_t((t-300) * IO_DELAY);
                step(gen,M_GAS,net);
                step(sep,M_SEPARATOR,net,PIPE_ALL);
            }
            assert(net.energy == NET_CAPACITY && net.hydrogen == 39 && !net.oxygen);
            assert(sep.slots[SLOT_IN].count == 1 && !sep.up.water);
            // One missing mB. Round up, burn the one spare mB and keep
            // the rest for the Injector, even at maximum separator speed.
            addToSlot(injector.slots,SLOT_IN,itemById(IRON_ORE),0,1);
            testTime += IO_DELAY;
            assert(step(injector,M_INJECT,net) == NEED_H2);
            step(sep,M_SEPARATOR,net,PIPE_ALL);
            step(gen,M_GAS,net);
            assert(net.hydrogen == 40 && net.oxygen == 1 && sep.up.water == WATER_CAPACITY-1);
            testTime += IO_DELAY;
            assert(step(injector,M_INJECT,net) == RUNNING && injector.slots[SLOT_OUT].count == 4);
            assert(!net.hydrogen && net.energy == NET_CAPACITY - splitCost(sep.up) + 20 - 7500);
            step(gen,M_GAS,net,PIPE_RF); // lost its gas line
            step(sep,M_SEPARATOR,net,PIPE_ALL);
            assert(!net.hydrogen && stock[Key(BUCKET,0)] == 1);
            testTime += IO_DELAY;
            step(sep,M_SEPARATOR,net,PIPE_ALL);
            assert(net.hydrogen && !net.demand.burnerTick);
        }
    puts("PASS  81 Separator upgrades, idle bucket retention, odd demand and burner disconnect across tick zero");
}

static void testColdStarts()
{
    // Different coordinates stagger network IO. Exhaust every ordering of
    // splitter, chemical machine and generator, with and without a second
    // competing hydrogen consumer. Also cross the 32-bit tick rollover.
    terrain.clear();
    for (int type : {M_INJECT,M_DISSOLVE})
        for (bool reaction : {false,true})
            for (int s=0; s<IO_DELAY; ++s)
                for (int c=0; c<IO_DELAY; ++c)
                    for (int g=0; g<IO_DELAY; ++g) {
                        stock.clear();
                        Machine heat = {}, sep = {}, chem = {}, gas = {}, prc = {};
                        NetEnergy net = {};
                        addToSlot(heat.slots,SLOT_SECOND,itemById(COAL),0,1);
                        addToSlot(chem.slots,SLOT_IN,itemById(ORE_ITEM_ID),V_ORE,1);
                        if (reaction) addToSlot(prc.slots,SLOT_IN,itemById(BIO_FUEL),0,8);
                        int tick = 0;
                        for (; tick<(reaction ? 400 : 200); ++tick) {
                            testTime = (uint32_t)tick - 80;
                            int phase = tick % IO_DELAY;
                            if (!phase) step(heat,M_GENERATOR,net);
                            if (phase == s) step(sep,M_SEPARATOR,net);
                            if (phase == c) step(chem,type,net);
                            if (reaction && phase == 4) step(prc,M_PRC,net);
                            if (phase == g) step(gas,M_GAS,net);
                            if (!chem.slots[SLOT_IN].item) break;
                        }
                        int id = type == M_INJECT ? OSMIUM_SHARD : OSMIUM_SLURRY;
                        assert(chem.slots[SLOT_OUT].item == ourItem(id));
                        assert(chem.slots[SLOT_OUT].count == (type == M_INJECT ? 4 : 5));
                    }
    puts("PASS  4,000 cold starts across all gas exchange phases, PRC contention and tick rollover");
}

static void testOxygen()
{
    terrain.clear();
    for (int source = 0; source < 3; ++source)
        for (int speed=0; speed<=8; ++speed)
            for (int energy=0; energy<=8; ++energy) {
                stock.clear();
                Machine sep = {}, purify = {};
                sep.up.n[UP_SPEED] = speed;
                sep.up.n[UP_ENERGY] = energy;
                NetEnergy net = {};
                net.energy = NET_CAPACITY;
                net.hydrogen = GAS_CAPACITY;
                if (!source) addToSlot(sep.slots,SLOT_IN,itemById(WATER_BUCKET),0,1);
                if (source == 1) net.water = 1000;
                int mask = source == 2 ? WATER_NETWORK : PIPE_ALL;
                testTime = 15;
                step(sep,M_SEPARATOR,net,mask);
                assert(net.energy == NET_CAPACITY && !net.oxygen && !sep.up.water);
                addToSlot(purify.slots,SLOT_IN,itemById(IRON_ORE),0,1);
                for (int i=0; i<10; ++i, testTime+=IO_DELAY) {
                    step(purify,M_PURIFY,net);
                    step(sep,M_SEPARATOR,net,mask);
                }
                assert(stock[Key(IRON_CLUMP,0)] == 3 && !purify.slots[SLOT_IN].item);
                assert(net.hydrogen == GAS_CAPACITY && !net.oxygen && !net.demand.pending);
                assert(net.energy == NET_CAPACITY - 5000 - 20 * splitCost(sep.up));
                if (!source) assert(sep.up.water == 980 && stock[Key(BUCKET,0)] == 1);
                if (source == 1) assert(net.water == 980);
                if (source == 2) assert(!net.water && !sep.up.water);
                int left = net.energy;
                for (int i=0; i<30; ++i,testTime+=IO_DELAY) step(sep,M_SEPARATOR,net,mask);
                assert(net.energy == left && !net.oxygen);
            }
    puts("PASS  oxygen on demand with full H2, 243 source/bucket/pipe upgrade combinations and no idle drain");
}

static void testExpiry()
{
    // A lost connection or an unloaded consumer cannot leave an immortal
    // reservation or affect a second controller. Stale timers never persist.
    using namespace persistence;
    terrain.clear();
    stock.clear();
    World world = {}, restored = {};
    NetEnergy &net = world.pools[0], &other = world.pools[1];
    net.used = true;
    net.energy = 30000;
    net.hydrogen = 20;
    other = net;
    other.x = 1;
    Machine consumer = {}, gen = {};
    addToSlot(consumer.slots,SLOT_IN,itemById(IRON_ORE),0,1);
    testTime = 0u - 2 * IO_DELAY;  // request expires at exactly tick zero
    assert(step(consumer,M_INJECT,net) == NEED_H2);
    assert(net.demand.pending && !other.demand.pending);
    step(gen,M_GAS,other);
    assert(!other.hydrogen && other.energy == 30400);
    assert(other.demand.burnerTick && !net.demand.burnerTick);
    int snapshot[1+MAX_NETS*WIDTH];
    unsigned len = encodeWorld(&world,snapshot);
    decodeWorld(&restored,snapshot,len);
    assert(!restored.pools[0].demand.pending && restored.pools[0].hydrogen == 20);
    assert(restored.pools[1].energy == 30400 && !restored.pools[1].demand.burnerTick);
    testTime += IO_DELAY;
    step(gen,M_GAS,net);
    assert(net.hydrogen == 20 && net.energy == 30000);
    testTime += IO_DELAY;
    step(gen,M_GAS,net);
    assert(!net.demand.pending && !net.hydrogen && net.energy == 30400);

    addToSlot(consumer.slots,SLOT_OUT,itemById(COAL),0,1);
    assert(step(consumer,M_INJECT,net,PIPE_RF | PIPE_GAS) == BLOCKED);
    assert(!net.demand.pending && consumer.slots[SLOT_IN].count == 1);
    takeFromSlot(consumer.slots,SLOT_OUT,1);
    net.energy = 0;
    assert(step(consumer,M_INJECT,net) == NO_POWER && !net.demand.pending);
    net.energy = 30000;
    assert(step(consumer,M_INJECT,net) == NEED_H2);
    net.hydrogen = 60;
    step(gen,M_GAS,net);
    assert(net.hydrogen == 40 && net.energy == 30400); // only surplus can burn
    assert(step(consumer,M_INJECT,net) == RUNNING && !net.demand.pending);
    assert(net.energy == 22900 && !net.hydrogen);
    assert(consumer.slots[SLOT_OUT].count == 4 && !consumer.slots[SLOT_IN].item);
    puts("PASS  gas isolation, save/expiry, blocked output, loss of power and exact surplus burn");
}

static void testCompetingDemand()
{
    // All four consumers have continuous work. The smallest input must not
    // spend every new batch of H2 ahead of the larger jobs.
    int order[] = {M_PURIFY,M_INJECT,M_DISSOLVE,M_PRC};
    terrain.clear();
    do {
        stock.clear();
        Machine jobs[4] = {}, sep = {}, gen = {};
        NetEnergy net = {};
        for (int i=0; i<4; ++i) {
            int id = order[i] == M_PRC ? BIO_FUEL : IRON_ORE;
            addToSlot(jobs[i].slots,SLOT_SECOND,itemById(id),0,1);
            insert(nullptr,id,0,1000);
        }
        for (int tick=0; tick<240; ++tick) {
            testTime = (uint32_t)tick * IO_DELAY;
            net.energy = NET_CAPACITY / 2;  // continuous supply and demand
            step(sep,M_SEPARATOR,net);
            for (int i=0; i<4; ++i) step(jobs[i],order[i],net);
            step(gen,M_GAS,net);
        }
        assert(stock[Key(IRON_CLUMP,0)] >= 30 && stock[Key(IRON_SHARD,0)] >= 40);
        assert(stock[Key(IRON_SLURRY,0)] >= 50 && stock[Key(SUBSTRATE,0)] >= 10);
    } while (std::next_permutation(order,order+4));
    puts("PASS  all four gas consumers complete work in every one of 24 competing update orders");
}

static void testLongRuns()
{
    // Full filtered line and three Basic factories. Keep the reactor's
    // coolant, input and waste path available for the entire batch.
    terrain.clear();
    for (int x=-1; x<=1; ++x)
        for (int y=19; y<=22; ++y)
            for (int z=0; z<=2; ++z)
                if (x || z!=1 || y==19 || y==22)
                    terrain[{x,y,z}] = ORE_BLOCK_ID * 16 + V_CASING;
    terrain[{0,20,0}] = GAS_BLOCK_ID * 16 + M_REACTOR - M_GAS;
    terrain[{0,19,0}] = ZM_BLOCK_PIPEZ * 16 + pipez::UNIVERSAL;
    terrain[{0,20,1}] = WATER << 4;
    for (int yield=3; yield<=5; ++yield)
        for (bool burn : {false,true}) {
            stock.clear();
            int start = yield == 5 ? 0 : yield == 4 ? 3 : 4;
            int types[] = {M_DISSOLVE,M_WASH,M_CRYSTAL,M_INJECT,M_PURIFY,
                           M_FACTORY+3*M_CRUSH,M_FACTORY+3*M_ENRICH,M_FACTORY+3*M_SMELT};
            int sample[] = {IRON_ORE,IRON_SLURRY,IRON_CLEAN_SLURRY,IRON_CRYSTAL,
                            IRON_SHARD,IRON_CLUMP,IRON_DIRTY_DUST,IRON_DUST};
            sample[start] = IRON_ORE;
            Machine line[8] = {}, reactor = {}, sep = {}, gen = {};
            NetEnergy net = {};
            field<BlockPos>(&reactor,BE_POS) = {0,20,0};
            for (int i=start; i<8; ++i) {
                line[i].init();
                if (i<5) addToSlot(line[i].slots,SLOT_SECOND,itemById(sample[i]),0,1);
                else addToSlot(line[i].extra,FILTER_FIRST,itemById(sample[i]),0,1);
            }
            insert(nullptr,IRON_ORE,0,256);
            insert(nullptr,FISSILE_FUEL,0,1000);
            for (int tick=0; tick<5000*20; ++tick) {
                testTime = tick;
                int phase = tick % IO_DELAY;
                if (phase==1) step(reactor,M_REACTOR,net);
                if (phase==3) step(sep,M_SEPARATOR,net);
                if (phase==8 && burn) step(gen,M_GAS,net);
                for (int i=start; i<8; ++i) {
                    if (phase==3*(i+1)%IO_DELAY) step(line[i],types[i],net);
                    if (i>=5) processFactory(types[i],&line[i]);
                }
                if (stock[Key(IRON_INGOT,0)] == 256*yield) break;
            }
            assert(stock[Key(IRON_INGOT,0)] == 256*yield && !stock[Key(IRON_ORE,0)]);
            for (int i=start; i<8; ++i) {
                assert(!stock[Key(sample[i],0)]);
                assert(!line[i].slots[SLOT_IN].item && !line[i].slots[SLOT_OUT].item);
                if (i>=5)
                    for (int k=0; k<3; ++k)
                        assert(!line[i].extra[LANE_IN+k].item && !line[i].extra[LANE_OUT+k].item);
            }
        }
    puts("PASS  256 ore per run at 3x/4x/5x, gas generator on and off, 6,144 total ingots");
}

static void run()
{
    testSeparatorStartup();
    testSeparateLines();
    testIdleSource();
    testBurnerIdle();
    testBurnerDemand();
    testColdStarts();
    testOxygen();
    testExpiry();
    testCompetingDemand();
    testLongRuns();
    terrain.clear();
    stock.clear();
    testTime = 0;
}
} // namespace gasTests
