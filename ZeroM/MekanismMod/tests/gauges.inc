static void testGauges()
{
    using namespace gauges;
    Levels v = {};
    for (int cap : {WATER_CAPACITY, GAS_CAPACITY, RESERVE_CAP}) {
        int previous = -1;
        for (int n = -1; n <= cap+1; ++n) {
            int px = Reading{n,cap,NETWORK}.pixels();
            assert(px >= previous && px <= 100 && px >= 0);
            assert((px == 100) == (n >= cap) && (px == 0) == (n <= 0));
            if (n > 0 && n < cap) assert(px >= 3 && px <= 97);
            previous = px;
        }
    }
    for (char id : std::string("WHOECRDP")) assert(*name(id));
    int tips = 0;
    for (auto entry : {std::make_pair(M_INFUSE,"CRD"), {M_SEPARATOR,"WHO"}, {M_GAS,"EH"},
                       {M_REACTOR,"W"}, {M_PURIFY,"O"}, {M_INJECT,"H"}, {M_DISSOLVE,"HO"},
                       {M_WASH,"W"}, {M_PRC,"WHE"}, {M_FLUID_TANK,"W"}, {M_CHEM_TANK,"HOE"}, {M_CLOCHE,"W"},
                       {M_CUBE,"P"}, {M_ADV_CUBE,"P"}, {M_ELITE_CUBE,"P"}, {M_ULT_CUBE,"P"}}) {
        for (char id : std::string(entry.second)) {
            const char *tip = usage(entry.first,id);
            assert(tip && *tip && std::string(tip).size() <= 32);
            ++tips;
        }
    }
    assert(tips == 26 && !usage(M_OVEN,'W'));
    auto explains = [](int type, char id, int n) {
        return std::string(gauges::usage(type,id)).find(std::to_string(n) + " mB") != std::string::npos;
    };
    assert(explains(M_PURIFY,'O',gasCost[GAS_PURIFY].oxygen));
    assert(explains(M_INJECT,'H',gasCost[GAS_INJECT].hydrogen));
    assert(explains(M_DISSOLVE,'H',gasCost[GAS_DISSOLVE].hydrogen));
    assert(explains(M_DISSOLVE,'O',gasCost[GAS_DISSOLVE].oxygen));
    assert(explains(M_PRC,'H',gasCost[GAS_REACTION].hydrogen));
    assert(explains(M_CLOCHE,'W',CLOCHE_WATER));
    assert(REACTOR_CYCLES / REACTOR_SIP * REACTOR_WATER == WATER_CAPACITY);
    puts("PASS  26 gauge tips, water and gas costs, fuel cycle and native hover width");
    v.pipeWater = 4800;
    v.localWater = 750;
    v.hydrogen = 6100;
    v.oxygen = 400;
    v.ethylene = 8000;
    for (char k : std::string("HOE")) assert(v.read(M_PRC, k).supply == OFFLINE);
    assert(v.read(M_WASH, 'W').supply == OFFLINE);
    for (int t : {M_SEPARATOR, M_REACTOR}) {
        v.routes = PIPE_ALL;
        assert((v.read(t, 'W') == Reading{750,1000,LOCAL}));
        v.localWater = 0;
        assert((v.read(t, 'W') == Reading{4800,8000,NETWORK}));
        v.localWater = -1;
        assert(v.read(t, 'W').supply == SOURCE && v.read(t, 'W').pixels() == 100);
        v.localWater = 750;
    }
    assert((v.read(M_WASH,'W') == Reading{4800,8000,NETWORK}));
    assert((v.read(M_SEPARATOR,'H') == Reading{6100,8000,NETWORK}));
    assert((v.read(M_PURIFY,'O') == Reading{400,8000,NETWORK}));
    assert((v.read(M_GAS,'E') == Reading{8000,8000,NETWORK}));
    v.gasCapacity = 24000;
    v.waterCapacity = 40000;
    v.hydrogen = 2000;
    assert((v.read(M_SEPARATOR,'H') == Reading{2000,24000,NETWORK}));
    assert((v.read(M_WASH,'W') == Reading{4800,40000,NETWORK}));
    v.direct = PIPE_GAS | PIPE_FLUID;
    v.gasCapacity = v.waterCapacity = RESERVE_CAP;
    assert((v.read(M_SEPARATOR,'H') == Reading{2000,16000,DIRECT}));
    assert((v.read(M_WASH,'W') == Reading{4800,16000,DIRECT}));
    assert((v.read(M_CLOCHE,'W') == Reading{4800,16000,DIRECT}));
    v.routes |= PIPE_WATER_SOURCE;
    assert(v.read(M_CLOCHE,'W').supply == SOURCE);
    assert((Reading{48000000,64000000,NETWORK}.pixels()==75));
    puts("PASS  Direct tank 16,000 mB, controller + tank 24,000, two water tanks 40,000");
    v.localStore = 9600;
    v.tankH2 = 110;
    v.tankO2 = 0;
    v.tankEthylene = 15700;
    v.routes = 0;
    assert((v.read(M_FLUID_TANK,'W') == Reading{9600,16000,TANK}));
    assert((v.read(M_CHEM_TANK,'H') == Reading{110,16000,TANK}));
    assert((v.read(M_CHEM_TANK,'O') == Reading{0,16000,TANK}));
    assert((v.read(M_CHEM_TANK,'E') == Reading{15700,16000,TANK}));
    v.reserves[INF_CARBON] = 70;
    v.reserves[INF_REDSTONE] = 180;
    v.reserves[INF_DIAMOND] = 60;
    assert((v.read(M_INFUSE,'C') == Reading{70,1000,INFUSION}));
    assert((v.read(M_INFUSE,'R') == Reading{180,1000,INFUSION}));
    assert((v.read(M_INFUSE,'D') == Reading{60,1000,INFUSION}));
    puts("PASS  gauge pixels, water priority, disconnected lines, local tanks and material reserves");
    for (int t = M_CUBE; t <= M_ULT_CUBE; ++t) {
        int cap = cubeCapacity(t);
        for (int n : {0, 1, cap/2, cap-1, cap}) {
            v.localStore = n;
            auto charge = v.read(t,'P');
            assert((charge == Reading{n,cap,CUBE}) && std::string(charge.unit()) == "kFE");
            assert(charge.pixels() == (n == 0 ? 0 : n == 1 ? 3 : n == cap ? 100 : n == cap-1 ? 97 : 50));
        }
    }
    Upgrades up = {};
    for (int speed = 0; speed <= 8; ++speed) {
        up.n[UP_SPEED] = speed;
        int duration = opTicksOf(&up);
        int prev = 0;
        for (int t = 0; t <= duration + 1; ++t) {
            int px = lanePixels(t,duration);
            assert(prev <= px && px <= 20 && (px == 0) == !t && (px == 20) == (t >= duration));
            prev = px;
        }
    }
    assert(!lanePixels(-1,100) && !lanePixels(50,0) && lanePixels(50,100) == 10);
    puts("PASS  four cube reserves in kFE and factory arrow progress at all nine speed levels");
}
