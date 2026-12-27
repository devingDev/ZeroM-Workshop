namespace infusionTests {
static void work(Machine &m, int ticks = OP_TICKS)
{
    for (int i=0; i<ticks; ++i)
        process(M_INFUSE,&m,m.slots,&m.up.tank);
}

static void testSwitch()
{
    for (int previous : {INF_CARBON,INF_REDSTONE}) {
        int next = previous == INF_CARBON ? INF_REDSTONE : INF_CARBON;
        int ingredient = next == INF_REDSTONE ? REDSTONE : COAL;
        int product = next == INF_REDSTONE ? INFUSED_ALLOY : ENRICHED_IRON;
        Machine m = {};
        m.init();
        Tank &tank = m.up.tank;
        tank = {previous,20,{}};
        field<int>(&m,BE_BURN) = 3*OP_TICKS;
        addToSlot(m.slots,SLOT_IN,itemById(IRON_INGOT),0,1);
        work(m,OP_TICKS-1);
        assert(!m.slots[SLOT_OUT].item && tank.amount == 20);
        addToSlot(m.slots,SLOT_SECOND,itemById(ingredient),0,1);
        for (int i=0; i<5; ++i) {
            Op op;
            assert(opFor(M_INFUSE,m.slots,m.slots[SLOT_IN],&tank,op) && op.inf == next);
            assert(tank.type == previous && tank.amount == 20 && m.slots[SLOT_SECOND].count == 1);
        }
        work(m,1);
        assert(field<int>(&m,BE_COOK) == 1 && !m.slots[SLOT_OUT].item);
        work(m,OP_TICKS-1);
        assert(m.slots[SLOT_OUT].item == ourItem(product) && m.slots[SLOT_OUT].count == 1);
        assert(!m.slots[SLOT_IN].item && !m.slots[SLOT_SECOND].item);
        assert(tank.amountOf(previous) == 20 && !tank.amountOf(next));

        // More iron cannot accidentally consume the parked balance.
        takeFromSlot(m.slots,SLOT_OUT,1);
        addToSlot(m.slots,SLOT_IN,itemById(IRON_INGOT),0,1);
        work(m);
        assert(m.slots[SLOT_IN].count == 1 && tank.amountOf(previous) == 20);
        int oldIngredient = previous == INF_CARBON ? COAL : REDSTONE;
        addToSlot(m.slots,SLOT_SECOND,itemById(oldIngredient),0,1);
        work(m);
        assert(tank.type == previous && tank.amount == 10);
        assert(m.slots[SLOT_SECOND].count == 1 && !m.slots[SLOT_IN].item);
    }
    puts("PASS  Infuser previews, both mid-job iron switches, old supply retained and reused");
}

static void testBlocked()
{
    Machine m = {};
    Tank &tank = m.up.tank;
    tank = {INF_REDSTONE,20,{}};
    addToSlot(m.slots,SLOT_SECOND,itemById(DIAMOND),0,64);
    work(m,5);
    assert(m.slots[SLOT_SECOND].count == 64);
    addToSlot(m.slots,SLOT_IN,itemById(IRON_INGOT),0,1);
    field<int>(&m,BE_BURN) = OP_TICKS;
    work(m);
    assert(m.slots[SLOT_IN].count == 1 && m.slots[SLOT_SECOND].count == 64);
    assert(field<int>(&m,BE_BURN) == OP_TICKS && tank.amountOf(INF_REDSTONE) == 20);
    takeFromSlot(m.slots,SLOT_IN,1);
    addToSlot(m.slots,SLOT_IN,ourItem(INFUSED_ALLOY),0,1);
    addToSlot(m.slots,SLOT_OUT,itemById(COAL),0,1);
    work(m,5);
    assert(m.slots[SLOT_SECOND].count == 64);
    takeFromSlot(m.slots,SLOT_OUT,1);
    field<int>(&m,BE_BURN) = 0;
    work(m,5);
    assert(m.slots[SLOT_SECOND].count == 64);
    field<int>(&m,BE_BURN) = OP_TICKS;
    work(m,OP_TICKS+10);
    assert(m.slots[SLOT_OUT].item == ourItem(REINFORCED_ALLOY) && m.slots[SLOT_SECOND].count == 62);
    assert(!tank.amountOf(INF_DIAMOND) && tank.amountOf(INF_REDSTONE) == 20);
    puts("PASS  idle, incompatible, blocked and unpowered Infuser jobs preserve materials");
}

static void testFilters()
{
    Machine m = {};
    m.init();
    stock.clear();
    Tank &tank = m.up.tank;
    tank = {INF_CARBON,80,{}};
    addToSlot(m.extra,FILTER_FIRST,itemById(IRON_INGOT),0,1);
    addToSlot(m.extra,FILTER_FIRST+3,itemById(REDSTONE),0,1);
    addToSlot(m.extra,FILTER_FIRST+5,ourItem(ENRICHED_REDSTONE),0,1);
    addToSlot(m.extra,FILTER_FIRST+6,itemById(COAL),0,1);
    insert(nullptr,IRON_INGOT,0,2);
    insert(nullptr,COAL,0,8);
    NetEnergy net = {};
    net.energy = NET_CAPACITY;
    auto io = [&]() { routedIo(&api,nullptr,M_INFUSE,&m,m.slots,net,&tank,m.up,PIPE_ALL); };
    for (int i=0; i<15; ++i) {
        io();
        work(m,IO_DELAY);
    }
    assert(m.slots[SLOT_IN].count == 2 && !m.slots[SLOT_OUT].item && !m.slots[SLOT_SECOND].item);
    assert(stock[Key(COAL,0)] == 8 && tank.amountOf(INF_CARBON) == 80);
    insert(nullptr,REDSTONE,0,12);
    insert(nullptr,ENRICHED_REDSTONE,0,8);
    for (int i=0; i<22; ++i) {
        io();
        work(m,IO_DELAY);
    }
    assert(stock[Key(INFUSED_ALLOY,0)] == 2 && !stock[Key(ENRICHED_IRON,0)]);
    assert(stock[Key(ENRICHED_REDSTONE,0)] == 7 && stock[Key(REDSTONE,0)] == 12);
    assert(tank.amountOf(INF_REDSTONE) == 60 && tank.amountOf(INF_CARBON) == 80);
    // A manual input overrides the automatic recipe and uses parked material.
    addToSlot(m.slots,SLOT_SECOND,itemById(COAL),0,1);
    insert(nullptr,IRON_INGOT,0,1);
    for (int i=0; i<12; ++i) {
        io();
        work(m,IO_DELAY);
    }
    assert(stock[Key(ENRICHED_IRON,0)] == 1 && m.slots[SLOT_SECOND].count == 1);
    assert(tank.amountOf(INF_REDSTONE) == 60 && tank.amountOf(INF_CARBON) == 70);
    stock.clear();
    puts("PASS  filtered infusion respects sample order, exact pull size, enriched priority and manual override");
}

static void testSave()
{
    using namespace persistence;
    Upgrades u = {};
    u.tank = {INF_CARBON,60,{}};
    u.tank.select(INF_DIAMOND);
    u.tank.amount = 10;
    u.tank.select(INF_REDSTONE);
    u.tank.amount = 80;
    u.reserve.water = 11000;
    u.reserve.ethylene = 200;
    u.work = 34;
    auto snapshot = encodeMachine(&u);
    for (int i=0; i<600; ++i) {
        Upgrades restored = {};
        decodeMachine(&restored,snapshot.values,META);
        assert(restored.tank.amountOf(INF_CARBON) == 60);
        assert(restored.tank.amountOf(INF_DIAMOND) == 10);
        assert(restored.tank.amountOf(INF_REDSTONE) == 80);
        assert(!restored.tank.parked[restored.tank.type-1]);
        assert(restored.reserve.water == 11000 && restored.reserve.ethylene == 200 && restored.work == 34);
        restored.tank.select(1 + i%3);
        snapshot = encodeMachine(&restored);
    }
    snapshot = encodeMachine(&u);
    snapshot.values[0] = 3;
    Upgrades old = {};
    decodeMachine(&old,snapshot.values,V3_META);
    assert(old.tank.amount == 80 && old.tank.type == INF_REDSTONE && !old.tank.amountOf(INF_CARBON));
    assert(old.reserve.water == 11000 && old.reserve.ethylene == 200 && old.work == 34);
    snapshot.values[0] = MACHINE_VERSION;
    snapshot.values[V3_META+INF_CARBON-1] = -1;
    snapshot.values[V3_META+INF_DIAMOND-1] = INFUSE_MAX+1;
    snapshot.values[V3_META+INF_REDSTONE-1] = 1000;  // duplicated active amount
    decodeMachine(&old,snapshot.values,META);
    assert(old.tank.amount == 80);
    for (int n : old.tank.parked) assert(n == 0);
    puts("PASS  600 Infuser save/switch cycles, v3 migration and malformed reserve rejection");
}

static void testUses()
{
    Machine m = {};
    m.init();
    for (int n=0; n<=INFUSE_MAX; ++n) {
        Tank t = {INF_DIAMOND,n,{}};
        assert(infusionUses(m.slots,t) == n/20);
        t.type = INF_CARBON;
        assert(infusionUses(m.slots,t) == n/10);
        t.type = INF_REDSTONE;
        assert(infusionUses(m.slots,t) == (n ? -1 : 0));
        addToSlot(m.slots,SLOT_IN,itemById(IRON_INGOT),0,1);
        assert(infusionUses(m.slots,t) == n/10);
        takeFromSlot(m.slots,SLOT_IN,1);
        addToSlot(m.slots,SLOT_IN,itemById(OSMIUM_INGOT),0,1);
        assert(infusionUses(m.slots,t) == n/20);
        takeFromSlot(m.slots,SLOT_IN,1);
        assert(t.amount == n);
    }
    puts("PASS  5,005 Infuser readouts including 60 diamond = 3 alloys and variable redstone costs");
}

static void run()
{
    testUses();
    testSwitch();
    testBlocked();
    testFilters();
    testSave();
}
} // namespace infusionTests
