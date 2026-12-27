namespace gasFairness {
using gasTests::step;

static int serve(Machine &m, int type, NetEnergy &net)
{
    if (!m.slots[SLOT_IN].item)
        addToSlot(m.slots, SLOT_IN, itemById(type == M_PRC ? BIO_FUEL : IRON_ORE), 0, 64);
    return step(m, type, net) == RUNNING;
}
static int batches(int type, int exchanges)
{
    // A stock Separator makes 20 H2 and 10 O2 per exchange.
    return exchanges / (type == M_PRC ? 5 : type == M_DISSOLVE ? 4 : 2);
}
static void parallel()
{
    for (int type : {M_PURIFY, M_INJECT, M_DISSOLVE, M_PRC})
        for (int count : {2,3,4,8,24}) {
            Machine consumers[24] = {}, sep = {};
            NetEnergy grid = {};
            int jobs[24] = {}, total = 0;
            for (int i = 0; i < 1200; ++i) {
                testTime += IO_DELAY;
                grid.energy = NET_CAPACITY;
                grid.ethylene = 0; // continuously emptied into downstream storage
                step(sep,M_SEPARATOR,grid);
                for (int j = 0; j < count; ++j)
                    jobs[j] += serve(consumers[j],type,grid);
            }
            for (int j = 0; j < count; ++j)
                total += jobs[j];
            assert(total == batches(type,1200));
            assert(*std::max_element(jobs,jobs+count) - *std::min_element(jobs,jobs+count) <= 1);
        }
    puts("PASS  2 to 24 parallel gas machines share every available batch within one operation");
}

static void staggered()
{
    // Alternate the order against a competing Gas-Burning Generator.
    for (int type : {M_PURIFY, M_INJECT, M_DISSOLVE, M_PRC})
        for (int split = 0; split < IO_DELAY; ++split)
            for (int phase = 0; phase < IO_DELAY; ++phase) {
                Machine a = {}, b = {}, sep = {}, gen = {};
                NetEnergy grid = {};
                int first = 0, second = 0;
                for (int tick = 0; tick < 200 * IO_DELAY; ++tick) {
                    testTime = uint32_t(tick) - 100;
                    int p = tick % IO_DELAY;
                    if (!p) {
                        grid.energy = NET_CAPACITY / 2;
                        grid.ethylene = 0;
                    }
                    if (p == split) step(sep,M_SEPARATOR,grid);
                    if (p == phase) first += serve(a,type,grid);
                    if (p == 7) second += serve(b,type,grid);
                    if (p == 2) step(gen,M_GAS,grid);
                }
                assert(std::abs(first - second) <= 1);
                assert(first + second >= batches(type,200) - 1);
            }
    puts("PASS  400 same-type update orders with competing generator and tick rollover");
}

static void interruptions()
{
    using namespace persistence;
    World live = {};
    NetEnergy &grid = live.pools[0];
    grid.used = true;
    grid.energy = NET_CAPACITY;
    grid.hydrogen = 20;
    Machine owner = {}, peer = {};
    testTime = 0u - 2 * IO_DELAY;
    assert(!serve(owner,M_INJECT,grid) && !serve(peer,M_INJECT,grid));
    assert(grid.demand.owner[GAS_INJECT] && grid.demand.waiting[GAS_INJECT]);
    int data[1 + MAX_NETS * WIDTH];
    unsigned length = encodeWorld(&live,data);
    World restored = live;
    decodeWorld(&restored,data,length);
    GasDemand &clean = restored.pools[0].demand;
    assert(!clean.pending && !clean.waitingSeen && !clean.next);
    for (int i = 0; i < GAS_JOBS; ++i)
        assert(!clean.owner[i] && !clean.waiting[i] && !clean.until[i]);

    // An inactive owner's peer must never extend the old reservation.
    grid.hydrogen = 40;
    testTime += IO_DELAY;
    assert(!serve(peer,M_INJECT,grid) && grid.hydrogen == 40);
    testTime += IO_DELAY;
    assert(serve(peer,M_INJECT,grid) && !grid.hydrogen && !grid.demand.pending);
    assert(!grid.demand.owner[GAS_INJECT] && !grid.demand.waiting[GAS_INJECT] && !grid.demand.waitingSeen);

    // A queued machine that stopped requesting cannot block a third one.
    Machine third = {};
    testTime += IO_DELAY;
    assert(!serve(owner,M_INJECT,grid) && !serve(peer,M_INJECT,grid));
    for (int i = 0; i < 2; ++i) {
        testTime += IO_DELAY;
        assert(!serve(owner,M_INJECT,grid));
    }
    assert(!grid.demand.waiting[GAS_INJECT]);
    assert(!serve(third,M_INJECT,grid));
    grid.hydrogen = 80;
    testTime += IO_DELAY;
    assert(serve(third,M_INJECT,grid) && grid.hydrogen == 40);
    assert(serve(owner,M_INJECT,grid) && !grid.hydrogen && !grid.demand.pending);

    // Eight peers repeatedly leave and rejoin around a continuous consumer.
    for (int type : {M_PURIFY,M_INJECT,M_DISSOLVE,M_PRC}) {
        uint32_t rng = 56;
        Machine machines[9] = {}, sep = {};
        NetEnergy net = {};
        int gap = 0;
        for (int t = 0; t < 12000; ++t) {
            testTime = uint32_t(t * IO_DELAY) - 700;
            net.energy = NET_CAPACITY / 2;
            net.ethylene = 0;
            step(sep,M_SEPARATOR,net);
            ++gap;
            for (int j = 0; j < 9; ++j) {
                rng = 1103515245u * rng + 12345u;
                if (j && (rng & 0x10000u)) continue;
                if (serve(machines[j],type,net) && !j) gap = 0;
            }
            assert(gap < 50); // nine full PRC batches plus an expired request
        }
    }
    puts("PASS  gas ownership expiry, reload, surplus and 48,000 exchanges with intermittent peers");
}
static void run()
{
    terrain.clear();
    stock.clear();
    parallel();
    staggered();
    interruptions();
    stock.clear();
    testTime = 0;
}
}
