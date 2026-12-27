// Actual machine exchanges with the host container and Pipez callbacks.
namespace machineIoTests {
static void itemLookups()
{
    zitems::ItemIdIndex ids = {};
    std::vector<void *> registry(65538);
    assert(!zitems::itemBucket(nullptr));
    assert(ids.find(nullptr,registry.data(),registry.data()+registry.size()) == -1);
    assert(ids.find(items,nullptr,nullptr) == -1);
    int collisions = 0;
    void *a = items+1;
    registry[1102] = a;
    for (int i = 2; i < 2255; ++i) {
        void *b = items+i;
        if (zitems::itemBucket(a) != zitems::itemBucket(b)) continue;
        ++collisions;
        registry[90] = b;
        for (int j = 0; j < 64; ++j) {
            assert(ids.find(a,registry.data(),registry.data()+1200) == 1102);
            assert(ids.find(b,registry.data(),registry.data()+1200) == 90);
        }
    }
    assert(collisions > 0);
    assert(ids.find(a,registry.data(),registry.data()+1200) == 1102);
    assert(ids.find(a,registry.data(),registry.data()+10) < 0);
    registry[1102] = nullptr;
    registry[65537] = a;
    assert(ids.find(a,registry.data(),registry.data()+registry.size()) == 65537);
    registry[65537] = nullptr;
    registry[8] = a;
    std::vector<void *> copy = registry;
    assert(ids.find(a,copy.data(),copy.data()+copy.size()) == 8);
    copy[8] = nullptr;
    assert(ids.find(a,copy.data(),copy.data()+copy.size()) < 0);

    // Compare with the unindexed search for every recipe, including
    // wrong machines, wildcard subtypes, missing results and material ties.
    unsigned cases = 0, oldChecks = 0, newChecks = 0;
    for (int trial = 0; trial < 2; ++trial) {
        resolveRecipes();
        if (trial) recOut[0] = nullptr;
        for (int type = 0; type < NUM_MACHINES; ++type)
            for (const auto &r : RECIPES)
                for (int aux : {0,1,2,15})
                    for (int inf = INF_NONE; inf < NUM_INF; ++inf) {
                        ++cases;
                        Slot in = {itemById(r.inId),aux,1};
                        int expected = -1;
                        for (int i = 0; i < NUM_RECIPES; ++i) {
                            ++oldChecks;
                            const auto &entry = RECIPES[i];
                            if (entry.type == type && recipeUsable(i) && recIn[i] == in.item &&
                                (entry.inAux < 0 || entry.inAux == aux) && (!inf || entry.inf == inf)) {
                                expected = i;
                                break;
                            }
                        }
                        assert(recipeFor(type,in,inf) == expected);
                        for (int i = recipeHead[recipeBucket(type,in.item)]-1; i >= 0; i = recipeNext[i]-1) {
                            ++newChecks;
                            if (i == expected) break;
                        }
                    }
    }
    resolveRecipes();
    assert(newChecks < oldChecks/10);
    printf("PASS  item ID hint collisions, moves and shrink, %u recipe queries, %u -> %u candidate checks\n",
           cases,oldChecks,newChecks);
}

// Simulate the game's in-list movement and call our hook at each boundary.
// Every visible slot must have a route both to and from the hotbar.
static void navigation()
{
    using namespace machineNav;
    using machineNav::Cell;
    int tested = 0;
    for (int type = -1; type < NUM_MACHINES; ++type) for (int bars = 0; bars < 8; ++bars) {      // with and without the power bar, none to three tank bars
        const bool recovery = type < 0;
        auto roles = recovery ? feedback::Captions{} : feedback::captions(type);
        const bool farm = type == M_FARM;
        bool lists = !recovery && extraSlotsOf(type) && !farm;
        Layout m{recovery || roles.second, recovery || roles.input, recovery || roles.output,
                 !recovery && isFactory(type) ? lanesOf(type) : 0,
                 recovery ? 0 : upgradeSlotsOf(type), lists, farm ? MAX_LANES : 0, farm, bool(bars & 1), bars >> 1};
        if (recovery && bars) continue;
        int w[] = {0,0,0,0,9,9,m.input,m.second,m.output,m.meter,!!m.upgrades,m.filter ? 4 : m.aim,m.lanes,m.lanes + m.drops,!!m.gauges};
        int h[] = {0,0,0,0,1,3,1,1,1,1,m.upgrades,m.aim ? 1 : 2,1,1,m.gauges};
        auto valid = [&](Cell c) {
            return c.section >= HOTBAR && c.section <= GAUGES && c.x >= 0 && c.y >= 0 &&
                   c.x < w[c.section] && c.y < h[c.section];
        };
        auto move = [&](Cell c, int tap) {
            Cell next{c.section,c.x+(tap == RIGHT)-(tap == LEFT),c.y+(tap == DOWN)-(tap == UP)};
            if (!valid(next) && !m.cross(c.section,tap,next.x,next.y,next)) {
                assert(c.section == HOTBAR || c.section == BAG);
                if (tap == UP) next = {BAG,c.x,2};
                if (tap == DOWN) next = {HOTBAR,c.x,0};
                if (tap == LEFT || tap == RIGHT) next.x = (next.x+9)%9;
            }
            assert(valid(next));
            return next;
        };
        Cell skip = {};
        assert(!m.cross(HOTBAR,5,0,1,skip) && !m.cross(METER,5,0,-1,skip));
        const bool slots = m.input || m.second || m.output || m.lanes || m.drops;
        const Cell up = move({BAG,1,0},UP), down = move({HOTBAR,1,0},DOWN);
        if (slots) assert(up.section != METER && up.section != GAUGES && down.section != METER && down.section != GAUGES);     // the bars never stand in the way
        else if (m.meter) assert(down.section == METER);
        if (m.meter && slots) {            // one press left of the first slot, and back
            const Cell from = m.lanes ? Cell{INPUTS,0,0} : m.second ? Cell{SECOND,0,0} : m.input ? Cell{INPUT,0,0} : Cell{OUTPUT,0,0};
            assert(move(from,LEFT).section == METER && move({METER,0,0},RIGHT).section == from.section);
        }
        for (int g = 0; g < m.gauges; ++g) assert(move({GAUGES,0,g},DOWN).section == (g + 1 < m.gauges ? GAUGES : BAG));
        if (recovery || type == M_OVEN) {
            Cell fuel = move({HOTBAR,1,0},DOWN);
            assert(fuel.section == SECOND && move({HOTBAR,3,0},DOWN).section == INPUT);
            Cell mid = move(fuel,RIGHT), out = move(mid,RIGHT), top = move(out,UP);
            assert(mid.section == INPUT && out.section == OUTPUT && top.section == HOTBAR && top.x == 7);
        }
        int total = 0;
        for (int s = HOTBAR; s <= GAUGES; ++s) total += w[s]*h[s];
        for (int s = HOTBAR; s <= GAUGES; ++s)
            for (int y = 0; y < h[s]; ++y)
                for (int x = 0; x < w[s]; ++x) {
                    bool seen[GAUGES+1][3][9] = {};
                    std::vector<Cell> q{{s,x,y}};
                    seen[s][y][x] = true;
                    for (size_t k = 0; k < q.size(); ++k)
                        for (int d = UP; d <= RIGHT; ++d) {
                            Cell c = move(q[k],d);
                            if (!seen[c.section][c.y][c.x]) {
                                seen[c.section][c.y][c.x] = true;
                                q.push_back(c);
                            }
                        }
                    assert(int(q.size()) == total);
                    ++tested;
                }
    }
    printf("PASS  D-pad paths from all %d visible cells and bars across %d machines and the recovery menu\n",tested,NUM_MACHINES);
}

static void menuFeedback()
{
    using namespace feedback;
    for (int type = 0; type < NUM_MACHINES; ++type) {
        Slot c[3] = {};
        Captions labels = captions(type);
        assert(!needsRecovery(type,c));
        for (int i = 0; i < 3; ++i) {
            c[i] = {ourItem(MEKA_PICK),0,1,true};
            assert(needsRecovery(type,c) == bool(labels.hidden() & (1u << i)));
            assert(c[i].item == ourItem(MEKA_PICK) && c[i].tagged && c[i].count == 1);
            c[i] = {};
        }
        if (isFactory(type) || isCube(type) || type == M_CHEM_TANK || type == M_GAS)
            assert(labels.hidden() == 7);
        else if (type == M_GENERATOR || type == M_BIO)
            assert(labels.hidden() == 5);
        else if (type == M_FARM)
            assert(labels.hidden() == 4);
        else if (type == M_SEPARATOR || type == M_FLUID_TANK || type == M_BUILDER || type == M_BARREL || type == M_CLOCHE)
            assert(labels.hidden() == 2);
        else
            assert(!labels.hidden());
    }
    assert(std::string(powerHint(0)) == "Connect RF");
    assert(std::string(powerHint(PIPE_ITEMS)) == "Connect RF");
    assert(!powerHint(PIPE_RF) && !powerHint(PIPE_ALL));
    for (int routes=0; routes<32; ++routes) {
        const auto hint = gasLink(routes);
        if ((routes & (PIPE_RF|PIPE_GAS)) == (PIPE_RF|PIPE_GAS)) {
            assert(!hint.action && !hint.detail);
        } else {
            assert(hint.action && hint.detail);
            assert(std::string(hint.action).size() <= 24 && std::string(hint.detail).size() <= 16);
            if (routes & PIPE_RF) assert(std::string(hint.detail) == "RF connected");
            if (routes & PIPE_GAS) assert(std::string(hint.detail) == "Gas connected");
        }
    }
    assert(moveTip(M_OVEN,SLOT_IN) == INGREDIENT && moveTip(M_OVEN,SLOT_SECOND) == QUICK);
    assert(moveTip(M_ENRICH,SLOT_IN) == INGREDIENT && moveTip(M_CRUSH,SLOT_SECOND) == FUEL);
    assert(moveTip(M_INFUSE,SLOT_SECOND) == QUICK && moveTip(M_GENERATOR,SLOT_SECOND) == FUEL);
    assert(moveTip(M_FACTORY,MENU_EXTRA_FIRST+LANE_IN) == INGREDIENT);
    assert(moveTip(M_FACTORY,MENU_EXTRA_FIRST) == QUICK && moveTip(M_FACTORY,-1) == NONE);
    Slot coal = {itemById(COAL),0,2}, bio = {ourItem(BIO_FUEL),0,4};
    assert(std::string(fuelHint(M_GENERATOR,coal,false)) == "Fuel ready");
    assert(std::string(fuelHint(M_BIO,bio,false)) == "Fuel ready");
    assert(std::string(fuelHint(M_BIO,coal,false)) == "Check fuel");
    assert(std::string(fuelHint(M_GENERATOR,{},true)) == "Lava heat");
    assert(std::string(fuelHint(M_GENERATOR,{},false)) == "Add fuel or lava");
    assert(std::string(fuelHint(M_BIO,{},false)) == "Add Bio Fuel");
    coal.tagged = true;
    assert(std::string(fuelHint(M_GENERATOR,coal,false)) == "Check fuel");
    puts("PASS  idle, loaded, rejected and passive generator fuel prompts");
    {
        // Ghost items: whatever a machine suggests, it accepts, and the output belongs to the input.
        using namespace ghosts;
        auto slot = [](const ghosts::Item &i) { return i.id ? Slot{anyItem(i.id),i.aux,i.count} : Slot{}; };
        auto no = [] { return false; };
        int shown = 0;
        for (int type = 0; type < NUM_MACHINES; ++type) for (unsigned beat = 0; beat < 60; ++beat) {
            Set s = example(type,{},{},beat);
            if (s.in.id) assert(menuInputs::ingredient(type,slot(s.in),no) || type == M_REACTOR || type == M_BARREL);
            if (s.second.id && !isFactory(type)) assert(menuInputs::second(type,slot(s.second)));
            assert(!s.in.id || s.out.id || type == M_FARM);
            if (s.in.id) {
                Set put = example(type,slot(s.in),slot(s.second),beat);          // both in place: the same result comes out
                int r = recipeFor(baseOf(type),slot(s.in),type == M_INFUSE ? infuseSource(slot(s.second).item,0)->type : INF_NONE);
                if (r >= 0) assert(put.out.id == RECIPES[r].outId && put.out.count == RECIPES[r].outCount);
                else assert(put.out.id == s.out.id);
                ++shown;
            }
            for (int k = 0; k < upgradeSlotsOf(type); ++k) assert(hint(type,MENU_EXTRA_FIRST + k,{},{},beat).id == UP_ITEM[k]);
            for (int f = FILTER_FIRST; f < LANE_IN; ++f) assert(!hint(type,MENU_EXTRA_FIRST + f,{},{},beat).id);
            assert(!hint(type,20,{},{},beat).id);
        }
        for (unsigned beat = 0; beat != 60; ++beat) {
            assert(hint(M_OVEN,SLOT_IN,{},{},beat,BAKE_COAL).id == COAL);
            assert(!hint(M_OVEN,SLOT_SECOND,{},{},beat,MAKING_COKE).id);
            assert(hint(M_OVEN,SLOT_SECOND,{},{},beat,MOVE_COKE).id == COAL_COKE);
            assert(hint(M_OVEN,SLOT_IN,{},{},beat,ADD_IRON).id == IRON_INGOT);
            assert(hint(M_OVEN,SLOT_OUT,{},{},beat,MAKING_STEEL).id == STEEL_INGOT);
            assert(!hint(M_OVEN,SLOT_IN,{},{},beat,TAKE_STEEL).id);
        }
        printf("PASS  oven pictures follow the prompts through both jobs on all 60 animation beats\n");
        Slot ore = {itemById(IRON_ORE),0,5}, odd = {itemById(IRON_ORE),0,5};
        odd.item = itemById(BLAZE_ROD);
        assert(example(M_ENRICH,ore,{},7).out.id == IRON_DUST && example(M_ENRICH,ore,{},7).out.count == 2);
        assert(!example(M_ENRICH,odd,{},7).out.id && !example(M_FACTORY,{},{},0).second.id);
        printf("PASS  %d ghost suggestions, every one accepted by its machine\n",shown);
    }
    Slot c[3] = {};
    Tank tank = {};
    assert(!infusionTip(c,tank,false));
    c[SLOT_SECOND] = {itemById(REDSTONE),0,2};
    assert(std::string(infusionTip(c,tank,true)) == "Add osmium/iron");
    c[SLOT_IN] = {ourItem(OSMIUM_INGOT),0,1};
    assert(std::string(infusionTip(c,tank,false)) == "Needs power");
    assert(!infusionTip(c,tank,true));
    assert(c[SLOT_SECOND].count == 2 && !tank.amount);
    c[SLOT_SECOND] = {itemById(COAL),0,1};
    assert(std::string(infusionTip(c,tank,true)) == "Check pairing");
    c[SLOT_IN] = {};
    assert(std::string(infusionTip(c,tank,true)) == "Add iron");
    c[SLOT_SECOND] = {itemById(DIAMOND),0,1};
    assert(std::string(infusionTip(c,tank,true)) == "Add alloy");
    c[SLOT_SECOND].tagged = true;
    assert(std::string(infusionTip(c,tank,true)) == "Check input");
    printf("PASS  all %d native slot positions, hidden item recovery, RF routes and Infuser prompts\n",NUM_MACHINES*3);
}

static void menuPlacement()
{
    using namespace menuInputs;
    auto never = []() -> bool { assert(false); return false; };
    for (int type = 0; type < NUM_MACHINES; ++type) {
        // Every directly routed item must be accepted at exactly that destination.
        const int sample[] = {MEKA_PICK,MEKA_BLADE,IRON_ORE,IRON_DUST,COAL,COAL_COKE,IRON_INGOT,
                              ENERGY_UPGRADE,SPEED_UPGRADE,MUFFLING_UPGRADE,BUCKET,WATER_BUCKET,
                              QUARRY_CARD,FISSILE_FUEL,NUCLEAR_WASTE,BIO_FUEL,WHEAT_SEEDS,WHEAT,WOOL,MOB_CARD};
        assert(inputLimit(type) == (type == M_CLOCHE || type == M_FARM ? 1 : 64));
        for (int id : sample) {
            Slot s = {itemById(id),0,1};
            int calls = 0;
            auto native = [&]() {
                assert(baseOf(type) == M_SMELT && recipeFor(M_SMELT,s) < 0);
                ++calls;
                Op result;
                return furnaceResult(&s,result);
            };
            int dest = destination(type,s,native);
            assert(calls <= 1);
            for (int k = 0; k <= SLOT_OUT; ++k) {
                bool accepted = automated(type,k,s,native);
                assert(!accepted || !(feedback::captions(type).hidden() & (1u << k)));
                assert(!accepted || k != SLOT_OUT);
                if (k == SLOT_SECOND && (chemical(type) || type == M_PRC)) assert(!accepted);
                Slot tagged = s;
                tagged.tagged = true;
                assert(!automated(type,k,tagged,never));
            }
            if (id == MEKA_PICK || id == MEKA_BLADE) assert(dest < 0);
            if (dest == SLOT_IN) assert(!isFactory(type) && ingredient(type,s,native));
            else if (dest == SLOT_SECOND) assert(second(type,s));
            else if (dest >= 0) assert(extra(type,dest-MENU_EXTRA_FIRST,s,native));
            if (isFactory(type)) {
                int base = baseOf(type);
                bool allowed = recipeFor(base,s) >= 0 || (base == M_SMELT && id == IRON_ORE);
                assert((dest == MENU_EXTRA_FIRST + LANE_IN) == allowed);
                for (int k = 0; k < MAX_LANES; ++k) {
                    assert(extra(type,LANE_IN+k,s,native) == (allowed && k < lanesOf(type)));
                    assert(!extra(type,LANE_OUT+k,s,never));
                }
                for (int k = 0; k < NUM_UP; ++k)
                    assert((dest == MENU_EXTRA_FIRST+k) == (id == UP_ITEM[k]));
            }
            s.tagged = true;
            assert(destination(type,s,never) < 0 && !extra(type,FILTER_FIRST,s,never));
        }
        assert(destination(type,Slot{},never) < 0);
        assert(!extra(type,-1,Slot{itemById(MEKA_PICK),0,1},never));
    }
    {
        Slot coal = {itemById(COAL),0,4}, charcoal = {itemById(COAL),1,4}, iron = {itemById(IRON_ORE),0,3};
        assert(orFuel(M_ENRICH,destination(M_ENRICH,coal,never),coal,{}) == SLOT_IN);
        assert(orFuel(M_ENRICH,destination(M_ENRICH,coal,never),coal,coal) == SLOT_IN);
        assert(orFuel(M_ENRICH,destination(M_ENRICH,coal,never),coal,iron) == SLOT_SECOND);
        assert(orFuel(M_ENRICH,destination(M_ENRICH,charcoal,never),charcoal,coal) == SLOT_SECOND);
        assert(orFuel(M_ENRICH,destination(M_ENRICH,iron,never),iron,coal) == SLOT_IN);
        assert(orFuel(M_OVEN,destination(M_OVEN,coal,never),coal,{itemById(IRON_INGOT),0,1}) == SLOT_IN);
    }
    assert(destination(M_OVEN,{itemById(COAL),1,1},never) < 0);
    assert(destination(M_OVEN,{ourItem(COAL_COKE),0,1},never) == SLOT_SECOND);
    assert(destination(M_CLOCHE,{itemById(WHEAT_SEEDS),0,1},never) == SLOT_IN);
    assert(destination(M_CLOCHE,{itemById(WHEAT_SEEDS),1,1},never) < 0);
    assert(destination(M_CLOCHE,{itemById(WHEAT_SEEDS),0,1,true},never) < 0);
    assert(destination(M_CLOCHE,{itemById(WHEAT),0,1},never) < 0);
    assert(!automated(M_CLOCHE,SLOT_IN,{itemById(WHEAT_SEEDS),0,1},never));
    Slot bag = {itemById(WHEAT_SEEDS),0,64}, plant = {};
    assert(transferMachineStack(&bag,0,&plant,0,inputLimit(M_CLOCHE)) == 1);
    assert(transferMachineStack(&bag,0,&plant,0,inputLimit(M_CLOCHE)) == 0);
    assert(plant.count == 1 && bag.count == 63);
    assert(transferMachineStack(&plant,0,&bag,0,64,true) == 1 && bag.count == 64 && !plant.item);
    puts("PASS  Garden Cloche plants one seed, 63 stay in inventory, Triangle returns it intact");
    assert(destination(M_REACTOR,{itemById(WATER_BUCKET),0,1},never) == SLOT_SECOND);
    assert(destination(M_SEPARATOR,{itemById(WATER_BUCKET),0,1},never) == SLOT_IN);
    assert(destination(M_BIO,{itemById(COAL),0,1},never) < 0);
    assert(destination(M_GENERATOR,{ourItem(BIO_FUEL),0,1},never) < 0);
    assert(destination(M_ENRICH,{itemById(COAL),0,1},never) == SLOT_IN);
    assert(destination(M_CRUSH,{itemById(COAL),0,1},never) == SLOT_SECOND);
    assert(destination(M_CRUSH,{itemById(WOOL),14,1},never) == SLOT_IN);
    assert(automated(M_OVEN,SLOT_IN,{itemById(COAL),0,3},never));
    assert(automated(M_OVEN,SLOT_SECOND,{ourItem(COAL_COKE),0,3},never));
    assert(automated(M_GENERATOR,SLOT_SECOND,{itemById(COAL),0,1},never));
    assert(!automated(M_GENERATOR,SLOT_IN,{itemById(IRON_ORE),0,1},never));
    printf("PASS  hoppers reject hidden slots, outputs, planting stock, filter samples and tagged stacks on all %d machines\n",NUM_MACHINES);
    printf("PASS  all %d machine menus and 9 factories reject tools, preserve smelting, samples, fuels and upgrades\n",NUM_MACHINES);
}

static void offlineFuel()
{
    for (int type : {M_ENRICH, M_CRUSH, M_SMELT})
        for (const Fuel &fuel : FUELS)
            for (int speed = 0; speed <= 8; ++speed)
                for (int energy = 0; energy <= 8; ++energy) {
                    Machine m = {};
                    m.init();
                    m.up.n[UP_SPEED] = speed;
                    m.up.n[UP_ENERGY] = energy;
                    int input = type == M_ENRICH ? IRON_ORE : type == M_SMELT ? IRON_DUST : IRON_INGOT;
                    addToSlot(m.slots, SLOT_IN, itemById(input), 0, 32);
                    addToSlot(m.slots, SLOT_SECOND, itemById(fuel.id), fuel.aux, 32);
                    int ticks = opTicksOf(&m.up) * 32;
                    for (int tick = 0; tick < ticks; ++tick)
                        process(type, &m, m.slots, nullptr);
                    assert(!m.slots[SLOT_IN].item && m.slots[SLOT_OUT].count == (type == M_ENRICH ? 64 : 32));
                    int consumed = (32 - m.slots[SLOT_SECOND].count) * fuel.ticks - field<int>(&m, BE_BURN);
                    float error = consumed + m.up.debt - ticks * usageOf(&m.up);
                    assert(error > -0.025f && error < 0.025f);
                }
    Machine m = {};
    m.init();
    m.up.n[UP_SPEED] = 3;
    assert(process(M_ENRICH,&m,m.slots,nullptr) == NEED_INPUT);
    addToSlot(m.slots,SLOT_IN,itemById(DIAMOND_ORE),0,1);
    m.slots[SLOT_IN].tagged = true;
    assert(process(M_ENRICH,&m,m.slots,nullptr) == BAD_INPUT);
    m.slots[SLOT_IN] = {};
    field<int>(&m, BE_BURN) = 3;
    field<int>(&m, BE_COOK) = 5;
    addToSlot(m.slots, SLOT_IN, itemById(IRON_ORE), 0, 1);
    assert(process(M_ENRICH,&m,m.slots,nullptr) == NO_POWER);
    assert(field<int>(&m, BE_BURN) == 3 && field<int>(&m, BE_COOK) == 5);
    addToSlot(m.slots, SLOT_SECOND, itemById(COAL), 0, 1);
    assert(process(M_ENRICH,&m,m.slots,nullptr) == RUNNING);
    assert(field<int>(&m, BE_BURN) == 3 + 1600 - 5 && field<int>(&m, BE_COOK) == 6);
    addToSlot(m.slots,SLOT_OUT,itemById(IRON_DUST),0,63);
    assert(process(M_ENRICH,&m,m.slots,nullptr) == BLOCKED);
    assert(field<int>(&m,BE_BURN) == 3 + 1600 - 5 && m.slots[SLOT_IN].count == 1);
    puts("PASS  processor status tracks empty, invalid, paused, running and blocked jobs");
    puts("PASS  972 offline fuel and upgrade combinations, partial buffer wait and refill");
}

static int probes;
static int countedExtract(void *level, int id, int aux, int count)
{
    ++probes;
    return extract(level, id, aux, count);
}
static int exchangeFactory(Machine &m, int type)
{
    PipezStorageApi service = api;
    service.extract = countedExtract;
    NetEnergy grid = {};
    probes = 0;
    networkIo(&service, nullptr, type, &m, m.slots, grid, nullptr);
    return probes;
}
static void factoryPulls()
{
    const int elite = M_FACTORY + 2;
    struct Example { int stock, requests; };
    for (Example ex : {Example{0,8}, {1,9}, {64,12}, {112,14}, {200,14}}) {
        Machine m = {};
        m.init();
        stock.clear();
        insert(nullptr, QUARTZ_ORE, 0, ex.stock);
        int slot = FILTER_FIRST;
        for (int id : {IRON_ORE,GOLD_ORE,COAL_ORE,DIAMOND_ORE,REDSTONE_ORE,LAPIS_ORE,EMERALD_ORE,QUARTZ_ORE})
            addToSlot(m.extra, slot++, itemById(id), 0, 1);
        assert(exchangeFactory(m, elite) == ex.requests);
        int left = ex.stock;
        for (int lane = 0; lane < MAX_LANES; ++lane) {
            Slot in = m.extra[LANE_IN + lane];
            assert(in.count == std::min(PULL, left) && (!in.item || in.item == itemById(QUARTZ_ORE)));
            left -= in.count;
        }
        assert(stock[Key(QUARTZ_ORE,0)] == left);
    }
    Machine m = {};
    m.init();
    stock.clear();
    for (int k = 0; k < NUM_FILTERS; ++k)
        addToSlot(m.extra, FILTER_FIRST + k, itemById(COAL), k % 2, 1);
    assert(exchangeFactory(m, elite) == 2); // coal and charcoal
    for (int i = 0; i < MAX_LANES; ++i)
        addToSlot(m.extra, LANE_IN + i, itemById(COAL), 1, 1);
    assert(exchangeFactory(m, elite) == 1);
    insert(nullptr, COAL, 1, 6);
    assert(exchangeFactory(m, elite) == 2 && m.extra[LANE_IN].count == 7);

    // A Crusher can produce cobble and grind it again in the same exchange.
    Machine crusher = {};
    crusher.init();
    addToSlot(crusher.extra, FILTER_FIRST, itemById(COBBLESTONE), 0, 1);
    addToSlot(crusher.extra, LANE_OUT + 1, itemById(COBBLESTONE), 0, 6);
    assert(exchangeFactory(crusher, M_FACTORY + 5) == 3);
    assert(!crusher.extra[LANE_IN].item && !crusher.extra[LANE_OUT + 1].item);
    assert(crusher.extra[LANE_IN + 1].count == 6 && !stock[Key(COBBLESTONE,0)]);
    puts("PASS  Elite factory misses 56 to 8, duplicate and aux filters, export and next-exchange retries");
}

static void taggedTransfers()
{
    for (int id : {1020,1030,int(MEKA_PICK),IRON_ORE}) {
        Slot source = {itemById(id), 2, 1, true}, destination = {};
        assert(!transferMachineStack(&source,0,&destination,0,64));
        rejectTaggedCopy = true;
        assert(!transferMachineStack(&source,0,&destination,0,64,true));
        rejectTaggedCopy = false;
        assert(source.tagged && !destination.item);
        destination = {itemById(id), 2, 1};
        assert(!transferMachineStack(&source,0,&destination,0,64,true));
        assert(!transferMachineStack(&destination,0,&source,0,64,true));
        assert(source.tagged && source.count == 1 && !destination.tagged && destination.count == 1);
        destination = {};
        assert(transferMachineStack(&source,0,&destination,0,64,true) == 1);
        assert(!source.item && destination.tagged && destination.item == itemById(id) && destination.aux == 2);
    }
    Slot source = {itemById(COAL),1,8}, destination = {itemById(COAL),1,60};
    assert(transferMachineStack(&source,0,&destination,0,64) == 4);
    assert(source.count == 4 && destination.count == 64 && destination.aux == 1);
    source.tagged = true;
    destination = {};
    assert(!transferMachineStack(&source,0,&destination,0,2,true));
    assert(source.count == 4 && !destination.item);

    stock.clear();
    Machine factory = {};
    factory.init();
    factory.extra[LANE_IN] = {itemById(IRON_ORE),0,12,true};
    factory.extra[LANE_IN + 1] = {itemById(IRON_ORE),0,8};
    factory.extra[LANE_OUT + 1] = {itemById(IRON_DUST),0,1,true};
    factory.extra[FILTER_FIRST] = {itemById(IRON_ORE),0,1,true};
    spreadLanes(factory.extra, 3);
    assert(factory.extra[LANE_IN].count == 12 && factory.extra[LANE_IN].tagged);
    assert(factory.extra[LANE_IN + 1].count == 4 && factory.extra[LANE_IN + 2].count == 4);
    assert(!exchangeFactory(factory,M_FACTORY));
    assert(!stock[Key(IRON_DUST,0)] && factory.extra[LANE_OUT + 1].tagged);
    field<int>(&factory, BE_BURN) = 100;
    processFactory(M_FACTORY,&factory);
    assert(!factory.up.lane[0] && !factory.up.lane[1] && factory.up.lane[2] == 1);

    Machine enrich = {};
    enrich.init();
    NetEnergy grid = {};
    insert(nullptr, IRON_ORE, 0, 40);
    addToSlot(enrich.extra, FILTER_FIRST, itemById(IRON_ORE), 0, 1);
    enrich.slots[SLOT_IN] = {itemById(IRON_ORE),0,1,true};
    field<int>(&enrich,BE_BURN) = 100;
    exchange(enrich, M_ENRICH, grid);
    process(M_ENRICH, &enrich, enrich.slots, nullptr);
    assert(stock[Key(IRON_ORE,0)] == 40 && field<int>(&enrich, BE_BURN) == 100);
    enrich.slots[SLOT_IN].tagged = false;
    enrich.slots[SLOT_OUT] = {itemById(IRON_DUST),0,6,true};
    exchange(enrich, M_ENRICH, grid);
    process(M_ENRICH, &enrich, enrich.slots, nullptr);
    assert(!stock[Key(IRON_DUST,0)] && enrich.slots[SLOT_OUT].count == 6 && field<int>(&enrich, BE_BURN) == 100);
    for (int type : {M_GENERATOR,M_BIO}) {
        Machine gen = {};
        gen.init();
        int id = type == M_GENERATOR ? COAL : BIO_FUEL;
        gen.slots[SLOT_SECOND] = {itemById(id),0,1,true};
        addToSlot(gen.extra, FILTER_FIRST, itemById(id), 0, 1);
        insert(nullptr,id,0,12);
        exchange(gen,type,grid);
        assert(!grid.energy && gen.slots[SLOT_SECOND].count == 1 && stock[Key(id,0)] == 12);
    }
    for (int type : {M_OVEN,M_REACTOR,M_FLUID_TANK,M_SEPARATOR}) {
        Machine m = {};
        m.init();
        int slot = type == M_OVEN || type == M_REACTOR ? SLOT_SECOND : SLOT_IN;
        m.slots[slot] = {itemById(type == M_OVEN ? int(COAL_COKE) : WATER_BUCKET),0,1,true};
        if (type == M_OVEN) addToSlot(m.slots,SLOT_IN,itemById(IRON_INGOT),0,1);
        grid.energy = NET_CAPACITY;
        assert(gasTests::step(m,type,grid,PIPE_ALL) == BAD_INPUT);
        assert(m.slots[slot].tagged && m.slots[slot].count == 1 && !m.slots[SLOT_OUT].item);
        assert(!m.up.water && !m.up.work && grid.energy == NET_CAPACITY);
    }
    stock.clear();
    puts("PASS  tagged Triangle transfers, failed copy, lane sorting, recipes, automatic export and fuel");
}
static void laneBalance()
{
    unsigned seed = 42;
    auto random = [&]() { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
    int cases = 0;
    for (int lanes : {3,5,7}) {
        for (int iteration=0; iteration<10000; ++iteration) {
            Slot old[MAX_EXTRA] = {}, current[MAX_EXTRA] = {};
            for (int i = 0; i < lanes; ++i) {
                unsigned value = random();
                if (value % 3)
                    old[LANE_IN+i] = current[LANE_IN+i] = {itemById(i+1), i, int(random()%64)+1, random()%7 == 1};
            }
            // Original live re-scan after each transfer, including tie order.
            for (int i = 0; i < lanes; i++) {
                if (old[LANE_IN+i].item) continue;
                int most = 1, from = -1;
                for (int j = 0; j < lanes; ++j) {
                    Slot s = old[LANE_IN+j];
                    if (s.item && !s.tagged && s.count > most)
                        from = j, most = s.count;
                }
                if (from < 0) break;
                transferMachineStack(old, LANE_IN+from, old, LANE_IN+i, most/2);
            }
            extraReads = 0;
            spreadLanes(current,lanes);
            assert(extraReads == lanes);
            for (int k=0; k<MAX_EXTRA; ++k) {
                Slot a = old[k], b = current[k];
                assert(a.item == b.item && a.count == b.count && a.aux == b.aux && a.tagged == b.tagged);
            }
            ++cases;
        }
    }
    std::printf("PASS  %d lane sorts match live rescans, one donor scan per sort\n",cases);
}
static void idleScans()
{
    static_assert(__builtin_offsetof(Upgrades,tank) == 4, "factory flag must fit before the existing tank");
    openBe = nullptr;
    int reads = 0, baseline = 0;
    const int elite = M_FACTORY + 2;
    // The first scan clears stale progress. Subsequent closed ticks skip
    // all lane reads except exchange ticks, including any coincident sort.
    for (int phase = 0; phase < IO_DELAY; ++phase) {
        Machine m = {};
        m.init();
        m.up.lane[6] = 41;
        m.up.working = 1;
        addToSlot(m.extra,LANE_OUT+6,itemById(IRON_DUST),0,2);
        tickFactory(elite,&m,m.up,false);
        assert(m.up.idleFactory && !m.up.lane[6] && !m.up.working && m.up.status == NEED_INPUT);
        for (int tick = 1; tick <= 400; ++tick) {
            bool exchange = (tick+phase) % IO_DELAY == 0;
            int count = MAX_LANES * (1 + ((tick+1) % 8 == 0));
            extraReads = 0;
            tickFactory(elite,&m,m.up,exchange);
            assert(extraReads == (exchange ? count : 0) && m.up.idleFactory);
            assert(m.up.sortTick == (tick+1) % 8 && m.extra[LANE_OUT+6].count == 2);
            reads += extraReads;
            baseline += count;
        }
    }
    assert(10 * reads == baseline);
    std::printf("PASS  idle Elite factory processing across all tick phases, %d lane reads down to %d\n",baseline,reads);

    // Fallback for writes without a notification. A newly opened menu
    // and a regular exchange both see the input on that very tick.
    for (bool opened : {false,true}) {
        Machine m = {};
        m.init();
        field<int>(&m,BE_BURN) = 100;
        tickFactory(elite,&m,m.up,false);
        addToSlot(m.extra,LANE_IN+6,itemById(IRON_ORE),0,1);
        if (opened) openBe = &m;
        tickFactory(elite,&m,m.up,!opened);
        openBe = nullptr;
        assert(!m.up.idleFactory && m.up.lane[6] == 1 && field<int>(&m,BE_BURN) == 99);
        assert(m.up.status == RUNNING);
    }
    Machine m = {};
    m.init();
    stock.clear();
    addToSlot(m.extra,FILTER_FIRST,itemById(IRON_ORE),0,1);
    tickFactory(elite,&m,m.up,false);
    assert(m.up.idleFactory);
    insert(nullptr,IRON_ORE,0,1);
    NetEnergy grid = {};
    grid.energy = NET_CAPACITY;
    exchange(m,elite,grid);
    tickFactory(elite,&m,m.up,true);
    assert(!m.up.idleFactory && m.up.lane[0] == 1 && !stock[Key(IRON_ORE,0)]);
    stock.clear();

    for (int pause = 0; pause < 4; ++pause) {
        Machine paused = {};
        paused.init();
        field<int>(&paused,BE_BURN) = pause == 0 ? 0 : 100;
        paused.extra[LANE_IN+6] = {itemById(pause == 1 ? BUCKET : IRON_ORE),0,1,pause == 2};
        if (pause == 3) addToSlot(paused.extra,LANE_OUT+6,itemById(IRON_DUST),0,64);
        tickFactory(elite,&paused,paused.up,false);
        assert(!paused.up.idleFactory && !paused.up.working);
        assert(paused.up.status == (pause == 0 ? NO_POWER : pause == 3 ? BLOCKED : BAD_INPUT));
        field<int>(&paused,BE_BURN) = 100;
        paused.extra[LANE_IN+6] = {itemById(IRON_ORE),0,1};
        paused.extra[LANE_OUT+6] = {};
        tickFactory(elite,&paused,paused.up,false);
        assert(paused.up.working == 1 && paused.up.lane[6] == 1);
    }
    puts("PASS  open, offline and filtered wakeups, blocked, unpowered, invalid and tagged lanes stay awake");
}

static void factoryNotifications()
{
    using namespace persistence;
    Records store = {};
    records = &store;
    // Compare each wake phase with the original always-scanning loop.
    for (int type = M_FACTORY; type < M_BIO; ++type)
        for (int delay = 1; delay <= 8; ++delay) {
            Machine m = {}, reference = {};
            m.init();
            reference.init();
            int lanes = lanesOf(type);
            int id = baseOf(type) == M_CRUSH ? 296 : baseOf(type) == M_SMELT ? IRON_DUST : IRON_ORE;
            for (int i = 0; i < delay; ++i) {
                tickFactory(type,&m,m.up,false);
                processFactory(type,&reference);
            }
            assert(m.up.idleFactory);
            for (Machine *x : {&m,&reference}) {
                field<int>(x,BE_BURN) = 2 * lanes * OP_TICKS;
                addToSlot(x->extra,LANE_IN+lanes-1,itemById(id),0,2*lanes);
            }
            // The host keeps Upgrades inline. Use the real record lookup
            // during the notification, then hand the state back to the tick.
            Upgrades *owner = store.machines.get(&m,true);
            *owner = m.up;
            wakeFactory(&m,reference.extra);
            assert(owner->idleFactory);
            wakeFactory(&m,m.extra);
            assert(!owner->idleFactory);
            m.up = *owner;
            owner->extra = nullptr;
            forget(&m);
            wakeFactory(&m,m.extra);
            assert(!store.machines.get(&m,false));

            for (int i = 0; i < 6 * OP_TICKS; ++i) {
                tickFactory(type,&m,m.up,false);
                processFactory(type,&reference);
                if (!i) assert(m.up.working == (delay == 7 ? lanes : 1));
                assert(m.up.sortTick == reference.up.sortTick && m.up.working == reference.up.working);
                assert(field<int>(&m,BE_BURN) == field<int>(&reference,BE_BURN));
                assert(field<int>(&m,BE_COOK) == field<int>(&reference,BE_COOK));
                for (int k = 0; k < lanes; ++k) {
                    assert(m.up.lane[k] == reference.up.lane[k]);
                    assert(m.extra[LANE_IN+k].count == reference.extra[LANE_IN+k].count);
                    assert(m.extra[LANE_OUT+k].count == reference.extra[LANE_OUT+k].count);
                }
            }
            assert(m.up.idleFactory && !m.up.working && !field<int>(&m,BE_BURN));
        }
    int live, copy;
    Tag snapshot;
    Upgrades *original = store.machines.get(&live,true);
    allocateSlots(original);
    original->idleFactory = true;
    SharedPtr clone = {&copy};
    cloneHook(&clone,&live);
    assert(!store.machines.get(&copy,false)->idleFactory && original->idleFactory);
    saveHook(&live,&snapshot);
    loadHook(&live,&snapshot);
    assert(!store.machines.get(&live,false)->idleFactory);
    forget(&live);
    forget(&copy);
    records = nullptr;
    puts("PASS  72 factory wake phases match active production, stale owners ignored and sleep resets on clone/load");
}
static void run()
{
    itemLookups();
    navigation();
    menuFeedback();
    menuPlacement();
    laneBalance();
    idleScans();
    factoryNotifications();
    offlineFuel();
    factoryPulls();
    taggedTransfers();
}
}
