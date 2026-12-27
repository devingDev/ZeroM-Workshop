// Exercise the real network exchange and the saved work counter. The only
// stand-ins are the level, item registry and storage callbacks from machines.cpp.
namespace gardenTests {
static int counts, growing = WHEAT;
static int count(void *, int id, int aux)
{
    assert((id == WHEAT || id == growing || id == BIO_FUEL) && !aux);
    ++counts;
    return stock[{id,aux}];
}

static void harvest()
{
    terrain.clear();
    stock.clear();
    Machine m = {};
    NetEnergy net = {};
    net.energy = 12000;
    net.water = 100;
    Slot &seed = m.slots[SLOT_IN], &out = m.slots[SLOT_OUT];
    auto run = [&](int routes) {
        routedIo(&api,&terrain,M_CLOCHE,&m,m.slots,net,nullptr,m.up,routes);
        assert(m.up.rate == (m.up.status == RUNNING ? 20 : 0));
        assert(field<int>(&m,BE_COOK) == m.up.work && field<int>(&m,BE_COOK_MAX) == 60);
        assert(field<int>(&m,BE_BURN) == (routes & PIPE_RF ? net.energyGauge() : 0));
        return m.up.status;
    };
    const int both = PIPE_RF | PIPE_FLUID;
    stateReads = 0;
    assert(run(both) == NEED_SEED && !stateReads);
    seed = {itemById(WHEAT_SEEDS),0,1};
    assert(run(PIPE_FLUID) == NO_RF && run(PIPE_RF) == NEED_WATER);
    stateReads = 0;
    for (int i=1;i<60;++i) {
        assert(run(both) == RUNNING && m.up.work == i);
        assert(net.energy == 12000-200*i && net.water == 100 && !out.item);
        auto saved = persistence::encodeMachine(&m.up);
        m.up = {};
        persistence::decodeMachine(&m.up,saved.values,persistence::META);
        assert(m.up.work == i);
    }
    assert(!stateReads); // tank available, no neighbouring block probes during growth
    seed = {};
    assert(run(both) == NEED_SEED);
    for (Slot bad : {Slot{itemById(WHEAT),0,1}, Slot{itemById(WHEAT_SEEDS),1,1},
                     Slot{itemById(WHEAT_SEEDS),0,1,true}, Slot{itemById(WHEAT_SEEDS),0,0},
                     Slot{itemById(WHEAT_SEEDS),0,2}}) {
        seed = bad;
        assert(run(both) == BAD_INPUT && !out.item);
        assert(seed.item == bad.item && seed.count == bad.count && seed.tagged == bad.tagged);
    }
    seed = {itemById(WHEAT_SEEDS),0,1};
    assert(run(PIPE_RF) == NEED_WATER && run(PIPE_FLUID) == NO_RF);
    net.energy = 199;
    assert(run(both) == NO_POWER && net.energy == 199);
    net.energy = 200;
    net.water = 99;
    assert(run(both) == NEED_WATER && net.water == 99);
    net.water = 100;
    for (Slot blocked : {Slot{itemById(WHEAT),0,64}, Slot{itemById(WHEAT),0,1,true},
                         Slot{itemById(WHEAT),1,1}, Slot{itemById(WHEAT_SEEDS),0,1}}) {
        out = blocked;
        assert(run(both) == BLOCKED && out.item == blocked.item && out.count == blocked.count);
    }
    assert(net.energy == 200 && net.water == 100 && m.up.work == 59);
    out = {};
    rejectOutput = true;
    assert(run(both) == BLOCKED && !out.item && net.energy == 200 && net.water == 100 && m.up.work == 59);
    rejectOutput = false;
    out = {itemById(WHEAT),0,63};
    assert(run(both) == RUNNING && out.count == 64 && !net.energy && !net.water && !m.up.work);
    assert(seed.item == itemById(WHEAT_SEEDS) && seed.count == 1);
    assert(run(PIPE_ITEMS) == NO_RF && !out.item && stock[Key(WHEAT,0)] == 64);
    puts("PASS  Garden Cloche one wheat in 600 ticks for 4,800 FE + 100 mB, 59 reloads, blocked slots and seed swaps");
}

static void backpressure()
{
    stock.clear();
    Machine m = {};
    NetEnergy net = {};
    net.energy = NET_CAPACITY;
    PipezStorageApi store = api;
    store.count = count;
    const int exportOnly = PIPE_ITEMS | PIPE_NO_PULL;
    auto run = [&](int items) {
        routedIo(&store,&terrain,M_CLOCHE,&m,m.slots,net,nullptr,m.up,items|PIPE_RF|PIPE_WATER_SOURCE);
        return m.up.status;
    };
    addToSlot(m.slots,SLOT_IN,itemById(WHEAT_SEEDS),0,1);
    counts = 0;
    stock[{WHEAT,0}] = 64;
    for (int i=0;i<20;++i) assert(run(exportOnly) == CROP_STOCKED && counts == 1);
    stock[{WHEAT,0}] = 63;
    stock[{BIO_FUEL,0}] = 64;
    for (int i=0;i<20;++i) assert(run(PIPE_ITEMS) == BIO_STOCKED && counts == 3);
    assert(net.energy == NET_CAPACITY && !m.up.work && !m.slots[SLOT_OUT].item);
    stock[{BIO_FUEL,0}] = 63;
    for (int i=0;i<60;++i) assert(run(exportOnly) == RUNNING && counts == 5);
    assert(run(exportOnly) == CROP_STOCKED && counts == 6 && stock[Key(WHEAT,0)] == 64);
    for (int i=0;i<60;++i) assert(run(PIPE_ITEMS|PIPE_NO_PUSH) == RUNNING && counts == 6);
    assert(m.slots[SLOT_OUT].count == 1 && stock[Key(WHEAT,0)] == 64);
    // A disconnected or entirely full disk must never void a harvest.
    store.insert = noTransfer;
    stock.clear();
    m.slots[SLOT_OUT].count = 64;
    int before = net.energy;
    assert(run(exportOnly) == BLOCKED && run(0) == BLOCKED);
    assert(m.slots[SLOT_OUT].count == 64 && before == net.energy && counts == 6);
    puts("PASS  Garden Cloche pauses at 64 wheat or Bio Fuel, 10 s retries, six stock reads in 161 exchanges");
}

static void renewablePower()
{
    // One hour on a single initial charge. Stagger the IO polls as on the
    // console and power an external 50 FE/t load once the first crop burns.
    Machine cloche = {}, crusher = {}, bio = {};
    crusher.init();
    bio.init();
    addToSlot(cloche.slots,SLOT_IN,itemById(WHEAT_SEEDS),0,1);
    addToSlot(crusher.extra,FILTER_FIRST,itemById(WHEAT),0,1);
    addToSlot(bio.extra,FILTER_FIRST,itemById(BIO_FUEL),0,1);
    stock.clear();
    stock[{WHEAT_SEEDS,0}] = 42;
    PipezStorageApi store = api;
    store.count = count;
    counts = 0;
    NetEnergy net = {};
    const int start = 50000;
    net.energy = start;
    int harvested = 0, paused = 0, drawn = 0, peak = 0;
    for (int tick=1;tick<=72000;++tick) {
        if (tick%IO_DELAY == 0) {
            routedIo(&store,&terrain,M_CLOCHE,&cloche,cloche.slots,net,nullptr,cloche.up,
                     PIPE_RF|PIPE_ITEMS|PIPE_WATER_SOURCE|PIPE_NO_PULL);
            assert(cloche.up.status == RUNNING || cloche.up.status == BIO_STOCKED);
            if (cloche.up.status == BIO_STOCKED) ++paused;
            else if (!cloche.up.work) ++harvested;
        }
        if (tick%IO_DELAY == 3)
            routedIo(&store,&terrain,M_CRUSH,&crusher,crusher.slots,net,nullptr,crusher.up,PIPE_RF|PIPE_ITEMS);
        if (tick%IO_DELAY == 7)
            routedIo(&store,&terrain,M_BIO,&bio,bio.slots,net,nullptr,bio.up,PIPE_RF|PIPE_ITEMS|PIPE_NO_PUSH);
        process(M_CRUSH,&crusher,crusher.slots,nullptr);
        if (tick > 1000) {
            assert(net.energy >= 125);
            net.energy -= 125;
            drawn += 125;
        }
        peak = std::max(peak,stock[Key(BIO_FUEL,0)]);
    }
    int uncrushed = stock[Key(WHEAT,0)] + cloche.slots[SLOT_OUT].count + crusher.slots[SLOT_IN].count;
    int crushed = harvested - uncrushed;
    int fuel = stock[Key(BIO_FUEL,0)] + bio.slots[SLOT_SECOND].count + crusher.slots[SLOT_OUT].count;
    int burnTicks = (4*crushed-fuel)*BIO_FUEL_TICKS - field<int>(&bio,BE_BURN);
    int grownJ = (harvested*60 + cloche.up.work)*200;
    int crushedJ = (crushed*OP_TICKS + field<int>(&crusher,BE_COOK) + field<int>(&crusher,BE_BURN))*J_PER_TICK;
    assert(start + burnTicks*BIO_JOULES_PER_TICK == net.energy + drawn + grownJ + crushedJ);
    assert(cloche.slots[SLOT_IN].count == 1 && stock[Key(WHEAT_SEEDS,0)] == 42);
    assert(crusher.extra[FILTER_FIRST].count == 1 && bio.extra[FILTER_FIRST].count == 1);
    assert(paused && peak >= 64 && peak <= 71 && harvested >= 70 && counts <= 2*(harvested+paused/20+2));
    printf("PASS  1 h Garden Cloche -> Crusher -> Bio-Generator, %d wheat, %d Bio Fuel, %d FE delivered, %d FE left, peak %d stored, %d counts\n",
           harvested,crushed*4,drawn*2/5,net.energy*2/5,peak,counts);
    stock.clear();
}

static int fuelOf(int id)
{
    for (const MRecipe &r : RECIPES)
        if (r.type == M_CRUSH && r.inId == id && r.outId == BIO_FUEL) return r.outCount;
    return 0;
}

// Each crop: the same price, its own product, nothing lost when plants or outputs change.
static void everyCrop()
{
    terrain.clear();
    PipezStorageApi store = api;
    store.count = count;
    std::set<int> plants;
    for (const Crop &crop : CROPS) {
        assert(plants.insert(crop.plant).second && crop.yield * fuelOf(crop.product) == (crop.fuel ? 4 : 0));
        growing = crop.product;
        stock.clear();
        Machine m = {};
        NetEnergy net = {};
        net.energy = 24000;
        net.water = 200;
        Slot &plant = m.slots[SLOT_IN], &out = m.slots[SLOT_OUT];
        auto run = [&](int routes) {
            routedIo(&store,&terrain,M_CLOCHE,&m,m.slots,net,nullptr,m.up,routes);
            return m.up.status;
        };
        Slot one = {itemById(crop.plant),0,1};
        assert(cropOf(one) == &crop && menuInputs::ingredient(M_CLOCHE,one,[]{ return false; }));
        assert(!cropOf({itemById(crop.plant),1,1}) && !cropOf({itemById(crop.plant),0,1,true}));
        plant = one;
        for (int i=0;i<60;++i) assert(run(PIPE_RF|PIPE_FLUID) == RUNNING);
        assert(out.item == itemById(crop.product) && out.count == crop.yield && !out.aux);
        assert(plant.item == one.item && plant.count == 1 && net.energy == 12000 && net.water == 100);
        // Not enough room for the whole harvest: wait without paying.
        out.count = 64 - crop.yield + 1;
        assert(run(PIPE_RF|PIPE_FLUID) == BLOCKED && net.energy == 12000);
        // Another plant's crop in the output is never replaced.
        out = {itemById(crop.product == CACTUS ? WHEAT : CACTUS),0,3};
        assert(run(PIPE_RF|PIPE_FLUID) == BLOCKED && out.count == 3 && net.energy == 12000);
        out = {};
        stock[{crop.product,0}] = 64;
        assert(run(PIPE_RF|PIPE_FLUID|PIPE_ITEMS|PIPE_NO_PULL) == CROP_STOCKED);
        stock.clear();
        stock[{BIO_FUEL,0}] = 64;
        m.up.cropRetry = 0;
        assert(run(PIPE_RF|PIPE_FLUID|PIPE_ITEMS|PIPE_NO_PULL) == (crop.fuel ? BIO_STOCKED : RUNNING));
    }
    for (int id : {WHEAT,BEETROOT,PUMPKIN,MELON_SLICE,int(BIO_FUEL),6,18,260}) assert(!cropOf({itemById(id),0,1}));
    // A stem grows the plain pumpkin. The carved one is a different item, and the Crusher takes both.
    assert(PUMPKIN == 1025 && fuelOf(PUMPKIN) == 4 && fuelOf(CARVED_PUMPKIN) == 4);
    for (const Crop &crop : CROPS) assert(crop.product != CARVED_PUMPKIN);
    growing = WHEAT;
    stock.clear();
    printf("PASS  %d Cloche crops, equal cost, 4 Bio Fuel per harvest, full and foreign outputs, stock limits\n",(int)plants.size());
}

static void run()
{
    harvest();
    everyCrop();
    backpressure();
    renewablePower();
}
}
