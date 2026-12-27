// Real server-side link, cube, flight and save logic. No world or live
// block lookup is available while the test pilot is in other dimensions.
static void testWireless()
{
    using namespace flight;
    assert(Wireless::LIMIT == cubeCapacity(M_ULT_CUBE));
    const BlockPos p{-210,149,197}, elsewhere{-209,149,197};
    Wireless w = {};
    int local = Wireless::LIMIT, other = 400;
    assert(!w.pair(2,p,local) && !w.pair(0,{0,256,0},local));
    assert(w.reserve() == -1 && !w.available(0));
    assert(w.pair(-1,p,local) && !local && w.stored == Wireless::LIMIT);
    assert(!w.pair(1,p,other) && !w.unpair(-1,elsewhere,other) && other == 400);
    assert(!w.unpair(0,p,other) && other == 400);
    int module = 7;
    assert(!Wireless::settle(module,6,&w,4,false));
    assert(!Wireless::settle(module,7,&w,8,false));
    assert(!Wireless::settle(module,7,nullptr,4,false));
    assert(module == 7 && w.stored == Wireless::LIMIT);
    module = 0;
    assert(!Wireless::settle(module,0,nullptr,0,true));
    for (int i=0; i<160; ++i) {
        int old = module, offered = w.available(old);
        assert(offered == 4 && Wireless::settle(module,old,&w,offered,false));
        assert(w.stored + module == Wireless::LIMIT);
    }
    assert(!w.available(module) && module == CAPACITY);
    assert(w.unpair(-1,p,local) && local == Wireless::LIMIT - CAPACITY);
    assert(!w.paired && w.reserve() == -1 && !w.available(0));

    // A paired cube uses the exact same grid midpoint, capacity and rates.
    Machine m = {};
    m.init();
    field<BlockPos>(&m,BE_POS) = p;
    selectedRadio = &w;
    selectedDim = 0;
    assert(w.pair(0,p,m.up.work));
    NetEnergy net = {};
    net.energy = NET_CAPACITY;
    for (int i=0; i<10; ++i)
        routedIo(nullptr,nullptr,M_ULT_CUBE,&m,m.slots,net,nullptr,m.up,PIPE_RF);
    assert(!m.up.work && w.stored == 80 && net.energy == NET_CAPACITY/2);
    assert(field<int>(&m,BE_COOK) == 80);
    selectedDim = -1;
    net.energy = 0;
    routedIo(nullptr,nullptr,M_ULT_CUBE,&m,m.slots,net,nullptr,m.up,PIPE_RF);
    assert(!net.energy && !m.up.work && w.stored == 80);
    selectedDim = 0;
    routedIo(nullptr,nullptr,M_ULT_CUBE,&m,m.slots,net,nullptr,m.up,PIPE_RF);
    assert(!m.up.work && w.stored == 48 && net.energy == 32*PACKET_J);
    selectedRadio = nullptr;

    // Compare every paid flight tick with a separate ledger across all nine
    // source and player dimension pairs, including many save boundaries.
    int sessions = 0;
    auto fly = [&](int transmitter, int player, bool loaded) {
        persistence::World world = {}, unrelated = {};
        local = Wireless::LIMIT;
        assert(world.wireless.pair(transmitter,p,local));
        Machine cube = {}, sep = {}, gen = {};
        NetEnergy grid = {};
        if (loaded) {
            selectedDim = transmitter;
            selectedRadio = &world.wireless;
            field<BlockPos>(&cube,BE_POS) = p;
            grid.energy = NET_CAPACITY/2;
        }
        int q=1, paid=0;
        State pilot = {};
        assert(step(pilot,false,true,true,false,false,true,q).action == GRANT);
        for (int t=0; t<(Wireless::LIMIT+1)*10; ++t) {
            auto &link = world.wireless;
            assert(link.at(transmitter,p) && (link.at(player,p) == (transmitter==player)));
            if (loaded && t % IO_DELAY == 0) {
                testTime = t;
                gasTests::step(gen,M_GAS,grid);
                gasTests::step(sep,M_SEPARATOR,grid);
                gasTests::step(cube,M_ULT_CUBE,grid,PIPE_RF);
                assert(grid.energy == NET_CAPACITY/2 && !grid.hydrogen && !grid.oxygen);
            }
            if (t%113 == 0) {
                int payload[Wireless::SAVE_WIDTH];
                link.save(payload);
                link.load(payload,Wireless::SAVE_WIDTH);
                ++sessions;
            }
            int before=q, incoming=t%10 ? 0 : link.available(q);
            auto decision = step(pilot,false,true,false,true,true,true,q+incoming);
            assert(decision.powered && decision.action == KEEP);
            assert(Wireless::settle(q,before,&link,incoming,decision.debit));
            paid += decision.debit;
            assert(q+link.stored+paid == Wireless::LIMIT+1 && !unrelated.wireless.available(0));
        }
        assert(!q && !world.wireless.stored && !pilot.prepaid);
        assert(step(pilot,false,true,false,true,true,true,0).action == REVOKE);
        selectedRadio = nullptr;
    };
    for (int transmitter=-1; transmitter<=1; ++transmitter)
        for (int player=-1; player<=1; ++player)
            fly(transmitter,player,false);
    int values[] = {1,0,3,70,1,500};
    for (int n=0; n<10; ++n) {
        w.load(values,n);
        assert(w.paired == (n==6));
    }
    for (int k : {0,1,3,5}) {
        int save = values[k];
        for (int bad : {-19,30000}) {
            values[k]=bad;
            w.load(values,6);
            assert(w.reserve()==-1);
        }
        values[k] = save;
    }
    std::printf("PASS  wireless cube, 9 dimension pairs, %d save cycles, 921690 paid flight ticks, no stale slot debits\n",sessions);
    fly(0,-1,true);
    testTime = 0;
    puts("PASS  102,410 powered flight ticks with a loaded wireless cube and idle gas machines");
}

static void testControllerLifetime()
{
    persistence::World w = {};
    for (int i=0; i<MAX_NETS; ++i)
        w.controller(0,i,63,0,true)->energy=i+1;
    assert(!w.controller(-1,0,63,0,true));
    w.removeController(-1,0,63,0);
    assert(w.controller(0,0,63,0,false)->energy==1);
    for (int i=0; i<1024; ++i) {
        w.removeController(0,i,63,0);
        auto *fresh = w.controller(0,i+MAX_NETS,63,0,true);
        assert(fresh && !fresh->energy);
        fresh->energy = i+1;
    }
    auto &n=w.pools[3];
    n.energy=0;
    n.demand.pending=1;
    assert(!w.controller(0,-9,63,0,true));
    n.demand.pending=0;
    for (int *fluid : {&n.hydrogen,&n.oxygen,&n.water,&n.ethylene}) {
        *fluid=1;
        assert(!w.controller(0,-9,63,0,true));
        *fluid=0;
    }
    assert(w.controller(0,-9,63,0,true)==&n);
    puts("PASS  1024 controller replacements, active requests and reserves retained");
}
