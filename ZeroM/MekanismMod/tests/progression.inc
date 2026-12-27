// Survival runs with or without the quarry and the Mars expedition. The player collects ordinary resources, uses a
// furnace for smelting and moves stacks by hand. Charge for both storage
// chests, the Grid (including one crafting table) and the first pipe kit.
// Allow extra supplies for mining gear, longer wiring and furnace fuel.
#include "../src/workshop_recipe_data.h"
#include "../../BeyondMod/src/things.h"
#include "../../BeyondMod/src/warden.h"
namespace progression {
using Bag = std::map<Key,int>;
static Key machine(int type)
{
    if (type == M_OVEN) return {ORE_ITEM_ID,V_OVEN_BRICK};
    if (type == M_CLOCHE) return {WORKSHOP_ITEM_ID,V_CLOCHE};
    if (type == M_FARM) return {WORKSHOP_ITEM_ID,V_FARM};
    return type < M_GAS ? Key(MACHINE_ITEM_ID,type) : Key(GAS_ITEM_ID,type-M_GAS);
}

// The shaped-recipe recorder retains the actual ItemInstance arguments.
// Non-output arguments are single samples, including those for cube tiers.
static int yieldOf(Key key)
{
    int n = 0;
    for (Slot &slot : stacks)
        if (slot.item && stackKey(&slot) == key) n = std::max(n,slot.count);
    assert(n > 0);
    return n;
}

struct Run {
    bool quarry;
    Machine machines[NUM_MACHINES] = {};
    bool placed[NUM_MACHINES] = {};
    NetEnergy grid = {};
    Bag spent, crafted;
    int heat = 0, nuclear = 0, generatorCoal = 0, smelts = 0;
    int cost[NUM_MACHINES] = {}, operations[NUM_MACHINES] = {};
    int waiting = 0, starts = 0;
    int previous[6] = {}, prevCoal = 0, prevFuel = 0, prevHeat = 0, prevBurn = 0;

    explicit Run(bool buildQuarry) : quarry(buildQuarry)
    {
        terrain.clear();
        stock.clear();
        locked = false;
        testTime = 0;
        for (auto &m : machines) m.init();
    }

    // Balance in Joules, including the local buffers charged by networkIo.
    // Only the active workstation needs to be plugged in. The Separator
    // stays connected once installed, even when the player changes jobs.
    void tick(int type)
    {
        assert(placed[type]);
        Machine &m = machines[type];
        // The dummy world has no formed mouth at the fixture's coordinates.
        // Our route built 27 bricks, so use the real brick oven scheduler.
        if (type == M_OVEN) {
            m.up.status = ovenStep(m.slots,m.up,true);
            return;
        }
        bool processing = type == M_INFUSE || type == M_CRUSH || type == M_ENRICH;
        int before = grid.energy;
        int &buffer = field<int>(&m,BE_BURN);
        int saved = buffer;
        gasTests::step(m,type,grid,type == M_REACTOR ? PIPE_ALL : gasTests::WATER_NETWORK);
        if (processing)
            for (int t=0; t<IO_DELAY; ++t) process(type,&m,m.slots,&m.up.tank);
        if (type == M_GENERATOR) heat += grid.energy-before;
        else if (type == M_REACTOR) nuclear += grid.energy-before;
        else if (!isCube(type)) {
            int joules = before-grid.energy + (processing ? (saved-buffer)*J_PER_TICK : 0);
            assert(joules >= 0);
            cost[type] += joules;
        }
    }

    bool burning() const
    {
        return starts && (machines[M_REACTOR].up.work || stock[Key(FISSILE_FUEL,0)]);
    }

    void advance(int job = -1)
    {
        testTime += IO_DELAY;
        bool generating = burning();
        if (generating) {
            tick(M_REACTOR);
            if (quarry) tick(M_BUILDER);
        } else if (placed[M_GENERATOR] && job >= 0 && job != M_OVEN) {
            Machine &gen = machines[M_GENERATOR];
            if ((grid.energy < NET_CAPACITY/4 || isCube(job)) && !field<int>(&gen,BE_BURN)) {
                addToSlot(gen.slots,SLOT_SECOND,itemById(COAL),0,1);
                ++generatorCoal;
            }
            tick(M_GENERATOR);
        }
        // A completed burn exports its waste on the next exchange.
        if (starts) {
            if (!generating && machines[M_REACTOR].slots[SLOT_OUT].item) tick(M_REACTOR);
            tick(M_BARREL);
        }
        if (placed[M_SEPARATOR]) tick(M_SEPARATOR);
        if (job >= 0) tick(job);
    }

    void take(Key key, int count=1)
    {
        int &have = stock[key];
        while (have < count) {
            int before = have;
            make(key);
            assert(have > before);
        }
        have -= count;
        spent[key] += count;
    }
    void use(int id, int count=1) { take({id,0},count); }
    void install(int type)
    {
        assert(!placed[type]);
        take(machine(type),type == M_OVEN ? 27 : 1);
        placed[type] = true;
    }

    // Feed a real machine until its output appears. Unused left-slot
    // material goes back to the player, including a sample used only to
    // select a previously parked Infuser balance.
    Slot work(int type, Key input, int count=1, int reagent=0, int quantity=0)
    {
        assert(placed[type]);
        take(input,count);
        if (quantity) use(reagent,quantity);
        Machine &m = machines[type];
        addToSlot(m.slots,SLOT_IN,itemById(input.first),input.second,count);
        if (quantity) addToSlot(m.slots,SLOT_SECOND,itemById(reagent),0,quantity);
        int cycles = 0;
        while (!m.slots[SLOT_OUT].item) {
            advance(type);
            assert(++cycles < 1000);
        }
        ++operations[type];
        Slot out = m.slots[SLOT_OUT], left = m.slots[SLOT_SECOND];
        assert(!m.slots[SLOT_IN].item);
        if (left.item) {
            assert(left.item == itemById(reagent) && left.count <= quantity);
            spent[Key(reagent,0)] -= left.count;
            stock[Key(reagent,0)] += left.count;
        }
        stock[stackKey(&out)] += out.count;
        m.slots[SLOT_OUT] = m.slots[SLOT_SECOND] = {};
        return out;
    }
    void infuse(const MRecipe &r)
    {
        Key input(r.inId,r.inAux);
        if (!stock[input]) make(input);
        Tank &tank = machines[M_INFUSE].up.tank;
        const int basic[] = {0,COAL,REDSTONE,DIAMOND};
        const int rich[] = {0,ENRICHED_CARBON,ENRICHED_REDSTONE,ENRICHED_DIAMOND};
        int missing = r.infAmount - tank.amountOf(r.inf);
        int id = placed[M_ENRICH] && missing > 0 ? rich[r.inf] : basic[r.inf];
        int unit = infuseSource(itemById(id),0)->amount;
        int n = missing > 0 ? (missing+unit-1)/unit : r.inId == IRON_INGOT && tank.type != r.inf;
        Slot out = work(M_INFUSE,input,1,id,n);
        assert(itemIdOf(out.item) == r.outId && out.count == r.outCount);
    }

    void smelt(Key input)
    {
        take(input);
        Key out = input == Key(IRON_ORE,0) ? Key(IRON_INGOT,0) : smelting.at(input);
        ++stock[out];
        ++smelts;
    }

    // Keep one raw ore for each upgrade demonstration. During fission the
    // non-quarry player puts unused power into the unlocked 5x line.
    void ore(Key raw, int first, int last)
    {
        Key input = raw;
        int count = 1;
        bool active = false;
        for (int type : {M_DISSOLVE,M_WASH,M_CRYSTAL,M_INJECT,M_PURIFY,M_CRUSH,M_ENRICH}) {
            active |= type == first;
            if (!active) continue;
            int next = 0;
            Slot out = {};
            for (int i=0; i<count; ++i) {
                out = work(type,input);
                next += out.count;
            }
            if (type == last) return;
            input = stackKey(&out);
            count = next;
        }
        assert(last == M_SMELT);
        for (int i=0; i<count; ++i) smelt(input);
    }

    void make(Key key)
    {
        int id = key.first;
        if (id == IRON_INGOT || id == OSMIUM_INGOT) {
            Key raw = id == IRON_INGOT ? Key(IRON_ORE,0) : Key(ORE_ITEM_ID,V_ORE);
            if (!placed[M_ENRICH]) smelt(raw);
            else ore(raw,starts && !quarry ? M_DISSOLVE : M_ENRICH,M_SMELT);
            return;
        }
        if (id == STEEL_INGOT) {
            if (placed[M_ENRICH]) smelt({STEEL_DUST,0});
            else work(M_OVEN,{IRON_INGOT,0},1,COAL_COKE,1);
            return;
        }
        if (id == COAL_COKE) { work(M_OVEN,{COAL,0}); return; }
        if (id == SUBSTRATE) { work(M_PRC,{BIO_FUEL,0},2); return; }
        if (id == DECAY_CORE) {
            assert(starts);
            int cycles = 0;
            const int before = stock[key];
            while (stock[key] == before) {
                advance();
                waiting += IO_DELAY;
                assert(++cycles < 2*DECAY_CYCLES);
            }
            return;
        }
        // Ordinary terrain drops. Uranium is mined on this route.
        if (key == Key(ORE_ITEM_ID,V_ORE) || key == Key(ORE_ITEM_ID,V_URANIUM)) {
            ++stock[key];
            return;
        }
        if (recipeCost.count(key)) {
            for (const auto &part : recipeCost.at(key)) take(part.first,part.second);
            stock[key] += yieldOf(key);
            ++crafted[key];
            return;
        }
        if (const auto *p = pipez::pattern(id,key.second)) {
            for (const auto &part : p->inputs)
                if (part.count) take({part.id,part.aux},part.count);
            stock[key] += p->result.count;
            return;
        }
        for (const auto &r : RECIPES) {
            if (key != Key(r.outId,r.outAux)) continue;
            if (r.type == M_INFUSE) { infuse(r); return; }
            if ((r.type == M_ENRICH && (id == ENRICHED_CARBON || id == ENRICHED_REDSTONE || id == ENRICHED_DIAMOND))
                || (r.type == M_CRUSH && r.inId == 296)) {
                work(r.type,{r.inId,r.inAux});
                return;
            }
        }
        // Only the vanilla recipes absent from the host recipe recorder.
        switch (id) {
            case BUCKET: use(IRON_INGOT,3); break;
            case PISTON: use(5,3); use(COBBLESTONE,4); use(IRON_INGOT); use(REDSTONE); break;
            case 310: case 311: case 312: case 313: {
                const int diamonds[] = {5,8,7,4};
                use(DIAMOND,diamonds[id-310]);
                break;
            }
            case 278: use(DIAMOND,3); use(280,2); break;
            case 276: use(DIAMOND,2); use(280); break;
            case IRON_ORE: case DIAMOND: case GOLD_INGOT: case REDSTONE: case COAL: case COBBLESTONE:
            case GLASS: case 5: case 280: case 288: case 296: case 336: case 368: break;
            default: fprintf(stderr,"Missing survival source for %d:%d\n",id,key.second); std::abort();
        }
        ++stock[key];
    }

    void reactor()
    {
        install(M_REACTOR);
        install(M_BARREL);
        take({ZM_BLOCK_PIPEZ,pipez::UNIVERSAL});
        for (int x=-1; x<=1; ++x)
            for (int y=19; y<=22; ++y)
                for (int z=0; z<=2; ++z) {
                    if (!x && !z && (y == 19 || y == 20)) continue;
                    if (!x && z == 1 && (y == 20 || y == 21)) {
                        terrain[{x,y,z}] = WATER << 4;
                        continue;
                    }
                    take({ORE_ITEM_ID,V_CASING});
                    terrain[{x,y,z}] = ORE_BLOCK_ID*16 + V_CASING;
                }
        terrain[{0,20,0}] = GAS_BLOCK_ID*16 + M_REACTOR-M_GAS;
        terrain[{0,19,0}] = ZM_BLOCK_PIPEZ*16 + pipez::UNIVERSAL;
        field<BlockPos>(&machines[M_REACTOR],BE_POS) = {0,20,0};
        assert(crafted[Key(ORE_ITEM_ID,V_CASING)] == 6 && stock[Key(ORE_ITEM_ID,V_CASING)] == 4);
        work(M_ENRICH,{ORE_ITEM_ID,V_URANIUM});     // one ore: two fuel, twelve waste
        assert(stock[Key(FISSILE_FUEL,0)] == 2);
        if (quarry) {
            Machine &m = machines[M_BUILDER];
            field<BlockPos>(&m,BE_POS) = {20,64,20};           // on the ground: a whole shaft takes the power of eight cores
            use(QUARRY_CARD);
            addToSlot(m.slots,SLOT_IN,itemById(QUARRY_CARD),0,1);
            for (int x=17;x<=23;++x) for (int z=17;z<=23;++z)
                for (int y=1;y<=62;++y) terrain[{x,y,z}] = STONE*16;
        }
        starts = testTime;
        if (!quarry) {
            // No load. The controller cannot hold even the first full burn.
            for (int n=0; n<=REACTOR_CYCLES; ++n) advance();
            assert(machines[M_REACTOR].up.status == FULL_POWER);
            assert(nuclear < REACTOR_CYCLES*REACTOR_J*IO_DELAY && !machines[M_BARREL].up.work);
        }
    }

    // Pin each step independently of the recipe recorder. Guide estimates
    // round redstone up per chapter. Reusing a balance saves one dust on
    // the reactor with the Builder, or on the flight unit without it.
    // The expedition adds 40 redstone points, covered by the Builder's
    // existing 60. The other route needs one more enriched redstone.
    void budget(const char *chapter, const int (&expected)[6])
    {
        printf("      %-9s",chapter);
        int k = 0;
        for (int id : {int(IRON_INGOT),int(OSMIUM_INGOT),int(REDSTONE),int(GLASS),int(DIAMOND),int(STEEL_INGOT)}) {
            int n = spent[Key(id,0)];
            if (id == STEEL_INGOT) n += stock[Key(id,0)];
            printf(" %3d",n-previous[k]);
            if (n-previous[k] != expected[k]) {
                fprintf(stderr,"Unexpected %s bill for item %d. Used %d, expected %d\n",
                        chapter,id,n-previous[k],expected[k]);
                std::abort();
            }
            previous[k++] = n;
        }
        int coal = spent[Key(COAL,0)];
        printf("  %3d %3d %7d %7d %7d %5us\n",coal-prevCoal,generatorCoal-prevFuel,
               (heat-prevHeat)*2/5,(nuclear-prevBurn)*2/5,grid.energy*2/5,testTime/20);
        prevCoal = coal;
        prevFuel = generatorCoal;
        prevHeat = heat;
        prevBurn = nuclear;
    }

    // Each run either has a Star Core from an earlier expedition or earns
    // it via the guaranteed path. Use the actual journal grids for Beyond
    // (registered outside Mekanism), the real machine jobs for materials
    // and Beyond's travel costs. Harvesting and winning the fight are player
    // actions. No time, weapon durability or luck is assumed for them.
    void makeSpaceItem(int item)
    {
        for (const auto &card : workshop_recipes::data::recipes) {
            const auto *items = workshop_recipes::data::items;
            if (items[card.output].id != item) continue;
            const auto inputs = recipeList(&card);
            for (int j=0; j<inputs.size; ++j) {
                const auto &part = items[inputs.item[j]];
                take({part.id,workshopAux(&part)},inputs.count[j]);
            }
            stock[{item,0}] += card.amount;
            return;
        }
        assert(false && "missing space recipe");
    }

    void expedition()
    {
        makeSpaceItem(beyond::ROCKET);
        use(beyond::ROCKET);
        work(M_OVEN,{COAL,0},3);
        for (int i=0; i<3; ++i) makeSpaceItem(beyond::ROCKET_FUEL);
        auto travel = [&](int place) {
            beyond::Price bill[beyond::PRICES] = {};
            int n = beyond::priceOf(place,false,bill);
            for (int j=0; j<n; ++j) {
                assert(stock[Key(bill[j].item,0)] >= bill[j].count);
                use(bill[j].item,bill[j].count);
            }
        };
        auto mine = [&](int ore, int blocks) {
            auto drop = beyond::lootOf(ore,0,0); // minimum, no Fortune
            stock[{drop.item,0}] += drop.count*blocks;
        };
        travel(beyond::MOON);
        mine(beyond::CHEESE,2);
        mine(beyond::TITANIUM_ORE,8);
        travel(beyond::MARS);
        mine(beyond::EMBER_ORE,4);
        use(beyond::EMBER,beyond::WARDEN_PRICE);
        ++stock[Key(beyond::STAR_CORE,0)]; // Warden loot, as in warden.inc
        travel(beyond::NOWHERE);
        assert(spent[Key(beyond::ROCKET_FUEL,0)] == 3 && spent[Key(beyond::CHEESE_SLICE,0)] == 4);
        assert(spent[Key(beyond::TITANIUM,0)] == 8 && spent[Key(beyond::EMBER,0)] == 4);
    }

    void equipment(int first, int last)
    {
        // Work on the whole batch while the barrel runs. Preparing just
        // the helmet and waiting for its core can fill the controller.
        for (int id=first; id<=last; ++id)
            for (const auto &part : recipeCost.at({id,0}))
                if (part.first.first != DECAY_CORE) take(part.first,part.second);
        for (int id=first; id<=last; ++id) {
            use(DECAY_CORE,recipeCost.at({id,0}).at({DECAY_CORE,0}));
            stock[Key(id,0)] += yieldOf({id,0});
        }
    }

    void wireless(int &charge, flight::State &pilot, int priorWork, int buffers, bool mars)
    {
        // The first flight has used the entire unit. Land, then recover
        // the empty Basic Cube. The shaped recipes take it through all tiers.
        assert(!charge && !pilot.prepaid && placed[M_CUBE] && !machines[M_CUBE].up.work);
        assert(flight::step(pilot,false,true,true,true,false,true,charge).action == flight::REVOKE);
        Bag before = spent;
        const int yield = quarry ? 2 : 5;
        int rawIron = (32 - stock[{IRON_INGOT,0}] + yield - 1) / yield;
        int rawOsmium = (12 - stock[{OSMIUM_INGOT,0}] + yield - 1) / yield;
        auto added = [&](int id) { return spent[Key(id,0)] - before[Key(id,0)]; };
        int basic = crafted[machine(M_CUBE)], fuel = generatorCoal, smelted = smelts;
        int infused = operations[M_INFUSE], generated = heat;
        uint32_t start = testTime;
        const Tank &tank = machines[M_INFUSE].up.tank;
        auto checkReserves = [&]() {
            assert(tank.amountOf(INF_CARBON) == (mars ? 0 : 20) && tank.amountOf(INF_DIAMOND) == 40);
            assert(tank.amountOf(INF_REDSTONE) == ((quarry ? 60 : 0) + (mars ? 40 : 0)) % 80);
        };
        checkReserves();
        placed[M_CUBE] = false;
        ++stock[machine(M_CUBE)];
        install(M_ULT_CUBE);
        checkReserves();
        assert(crafted[machine(M_CUBE)] == basic);
        for (int t=M_CUBE; t<=M_ULT_CUBE; ++t) {
            Key key = machine(t);
            assert(spent[key]-before[key] == 1 && !stock[key]);
        }
        assert(added(ADVANCED_CIRCUIT) == 12 && added(BASIC_CIRCUIT) == 12);
        assert(added(INFUSED_ALLOY) == 32 && added(REINFORCED_ALLOY) == 4);
        assert(added(ENRICHED_DIAMOND) == 5 && added(ENRICHED_REDSTONE) == 7);
        assert(added(IRON_INGOT) == 32 && added(OSMIUM_INGOT) == 12 && added(REDSTONE) == 7 && added(DIAMOND) == 5);
        assert(!added(STEEL_INGOT) && !added(GLASS) && !added(DECAY_CORE) && !added(COAL));
        Key rawOs(ORE_ITEM_ID,V_ORE);
        int osmium = spent[rawOs] - before[rawOs];
        assert(added(IRON_ORE) == rawIron && osmium == rawOsmium);
        assert(operations[M_INFUSE]-infused == 48 && smelts-smelted == yield*(rawIron+rawOsmium));
        int buildFuel = generatorCoal - fuel;
        assert(buildFuel == (quarry ? 1 : mars ? 5 : 4));

        // Leave the suit off while the linked cube banks one unit's worth
        // of power. This reserve comes from the same controller and fuel.
        Machine &cube = machines[M_ULT_CUBE];
        const BlockPos pos = {8,64,-18};
        field<BlockPos>(&cube,BE_POS) = pos;
        persistence::World world = {};
        flight::Wireless &link = world.wireless;
        assert(link.pair(0,pos,cube.up.work) && !link.stored);
        selectedRadio = &link;
        selectedDim = 0;
        uint32_t charging = testTime;
        while (link.stored < flight::CAPACITY) {
            advance(M_ULT_CUBE);
            assert(testTime - charging <= 1000 * IO_DELAY);
        }
        selectedRadio = nullptr;
        // The fifth coal is only partly consumed.
        assert(link.stored == flight::CAPACITY && !cube.up.work && generatorCoal-fuel-buildFuel == 5);
        int work = 0, buffered = 0;
        for (int joules : cost) work += joules;
        for (int t : {M_INFUSE,M_CRUSH,M_ENRICH}) buffered += J_PER_TICK * field<int>(&machines[t],BE_BURN);
        // The remaining ingots after the expedition can save a whole ore run.
        const int expectedWork = 120000 + (rawIron + rawOsmium) * (quarry ? 2000 : 71600);
        assert(buffered == buffers && (work-priorWork)*2/5 == expectedWork);
        assert(work + buffered + grid.energy + (flight::CAPACITY + link.stored)*PACKET_J == heat + nuclear);
        assert(nuclear <= 2*REACTOR_CYCLES*REACTOR_J*IO_DELAY);
        Machine &gen = machines[M_GENERATOR];
        int burned = (generatorCoal-gen.slots[SLOT_SECOND].count)*fuelTicks({itemById(COAL),0,1}) - field<int>(&gen,BE_BURN);
        assert(heat == burned * GEN_JOULES_PER_TICK);

        // Equip the suit away from the cube. Apply the server's ten-tick
        // refill cadence, including the first grant while still grounded.
        int first = link.available(charge);
        assert(flight::step(pilot,false,true,true,false,false,true,charge+first).action == flight::GRANT);
        assert(first == flight::Wireless::RATE && flight::Wireless::settle(charge,0,&link,first,false));
        int paid = 0, ticks = 0;
        while (link.stored || charge || pilot.prepaid) {
            flight::Wireless *source = (ticks+1) % flight::TICKS_PER_PACKET ? nullptr : &link;
            int old = charge, incoming = source ? source->available(old) : 0;
            auto d = flight::step(pilot,false,true,false,true,true,true,old+incoming);
            assert(d.powered && d.action == flight::KEEP);
            assert(flight::Wireless::settle(charge,old,source,incoming,d.debit));
            paid += d.debit;
            assert(charge + link.stored + paid == flight::CAPACITY && ++ticks <= 6400);
        }
        assert(ticks == 6400 && paid == flight::CAPACITY);
        assert(flight::step(pilot,false,true,true,true,false,true,charge).action == flight::REVOKE);
        printf("      Optional wireless adds %d iron, %d osmium, %d redstone, %d diamonds. %d iron ore, %d osmium ore\n",
               added(IRON_INGOT),added(OSMIUM_INGOT),added(REDSTONE),added(DIAMOND),added(IRON_ORE),osmium);
        printf("      %d infusions, %d metal smelts. Reserves before and after %d carbon, %d redstone, %d diamond\n",
               operations[M_INFUSE]-infused,smelts-smelted,tank.amountOf(INF_CARBON),
               tank.amountOf(INF_REDSTONE),tank.amountOf(INF_DIAMOND));
        printf("      Upgrade %.1fs and %d coal, charge %.1fs and %d coal. Added heat %d FE, work %d FE, flight %d FE for %d s\n",
               (charging-start)/20.0,buildFuel,(testTime-charging)/20.0,generatorCoal-fuel-buildFuel,
               (heat-generated)*2/5,(work-priorWork)*2/5,paid*1000,ticks/20);
    }

    void play(bool mars = false)
    {
        printf("      %s, FE generated per stage and controller balance\n",quarry ? "Builder + 2x" : "5x after fission");
        puts("      Stage      Fe  Os   R   G   D   S  coal gen    heat fission    grid   time");
        install(M_OVEN);
        auto fire = [&](int n) {
            Slot coke = work(M_OVEN,{COAL,0},n);
            Slot steel = work(M_OVEN,{IRON_INGOT,0},n,COAL_COKE,n);
            assert(coke.count == n && steel.count == n);
        };
        fire(3);
        assert(testTime == 150*20);
        budget("oven",   {3,0,0,0,0,3});
        install(M_GENERATOR);
        budget("heat",   {4,2,1,0,0,0});
        take({ZM_BLOCK_PIPEZ,8});  // Controller
        take({ZM_BLOCK_PIPEZ,9});  // Cable
        take({ZM_BLOCK_PIPEZ,10}); // Grid
        use(54,2);
        budget("storage",{7,0,7,5,0,0});
        assert(spent[Key(GOLD_INGOT,0)] == 1);
        install(M_INFUSE);
        budget("power",  {2,1,2,0,0,0});
        fire(3);  // the fourth casing ingot is made on demand
        install(M_ENRICH);
        assert(operations[M_OVEN] == 6);
        ore({IRON_ORE,0},M_ENRICH,M_SMELT);
        assert(stock[Key(IRON_INGOT,0)] == 2);
        budget("double", {6,3,8,4,0,4});
        take({ZM_BLOCK_PIPEZ,pipez::ITEM});
        use(CONFIGURATOR);
        make({ZM_BLOCK_PIPEZ,pipez::UNIVERSAL});
        budget("pipes",  {7,0,1,2,1,0});
        for (int t : {M_CRUSH,M_SEPARATOR,M_PRC}) install(t);
        for (int i=0;i<4;++i) make({SUBSTRATE,0});
        budget("split",  {24,9,10,18,0,12});
        if (quarry) {
            install(M_BUILDER);
            make({QUARRY_CARD,0});
            for (int i=0;i<4;++i) make({SUBSTRATE,0});
            budget("builder",{10,4,6,10,0,4});
        }
        install(M_PURIFY);
        ore({ORE_ITEM_ID,V_ORE},M_PURIFY,M_PURIFY);
        assert(stock[Key(OSMIUM_CLUMP,0)] == 3);
        budget("triple", {12,3,1,6,0,8});
        install(M_INJECT);
        ore({ORE_ITEM_ID,V_ORE},M_INJECT,M_INJECT);
        assert(stock[Key(OSMIUM_SHARD,0)] == 4);
        budget("quad",   {8,3,1,4,0,4});
        for (int t : {M_DISSOLVE,M_WASH,M_CRYSTAL}) install(t);
        ore({ORE_ITEM_ID,V_ORE},M_DISSOLVE,M_CRYSTAL);
        assert(stock[Key(OSMIUM_CRYSTAL,0)] == 5);
        budget("quint",  {42,9,3,12,2,24});
        reactor();
        budget("reactor",{49,4,quarry ? 1 : 2,28,1,35});
        equipment(MEKA_HELM,MEKA_BLADE);
        budget("gear",   {84,30,36,24,32,36});
        if (mars) {
            expedition();
            budget("space", {31,3,1,9,0,29});
        } else ++stock[Key(STAR_CORE_ITEM,0)];
        equipment(GRAVITY_UNIT,GRAVITY_UNIT);
        install(M_CUBE);
        budget("flight", {38,14,quarry && !mars ? 15 : 14,8,2,12});
        assert(spent[Key(COAL,0)] == (quarry ? 44 : 43) + (mars ? 10 : 0));
        assert(spent[Key(296,0)] == (quarry ? 6 : 4) + (mars ? 6 : 0));
        assert(spent[Key(COBBLESTONE,0)] == (quarry ? 60 : 52) + (mars ? 8 : 0));
        assert(spent[Key(5,0)] == (quarry ? 38 : 32));
        assert(spent[Key(STAR_CORE_ITEM,0)] == 1 && !spent[Key(368,0)] && spent[Key(288,0)] == 2 && spent[Key(280,0)] == 3);
        assert(spent[Key(ORE_ITEM_ID,V_URANIUM)] == 1 && spent[Key(ORE_ITEM_ID,V_CASING)] == 32);
        assert(bool(cost[M_BUILDER]) == quarry);
        const int pulse = REACTOR_J*IO_DELAY;                    // eight waste out of two fuel, the rest may still burn
        assert(nuclear >= 8*REACTOR_WASTE*pulse && nuclear <= 2*REACTOR_CYCLES*pulse && nuclear % pulse == 0);
        printf("      Fission %d FE, %d of 12 waste, waited %d s for cores\n",nuclear*2/5,nuclear/pulse/REACTOR_WASTE,waiting/20);
        assert(spent[Key(DECAY_CORE,0)] == 8);
        for (int id=MEKA_HELM; id<=GRAVITY_UNIT; ++id) assert(stock[Key(id,0)] == 1);
        int charge = 0, transfers = 0, beforeCharge = testTime;
        int &stored = machines[M_CUBE].up.work;
        while (charge < flight::CAPACITY) {
            int n=0;
            while (stored < cubeCapacity(M_CUBE)) {
                advance(M_CUBE);
                assert(++n < 1000);
            }
            int moved = flight::transfer(stored,cubeCapacity(M_CUBE),charge,stock[Key(GRAVITY_UNIT,0)]);
            assert(moved > 0);
            ++transfers;
        }
        assert(transfers == 4 && charge == 640);
        budget("charge", {0,0,0,0,0,0});
        int buffers = 0, consumed = 0;
        for (int t : {M_INFUSE,M_CRUSH,M_ENRICH}) buffers += J_PER_TICK*field<int>(&machines[t],BE_BURN);
        for (int c : cost) consumed += c;
        assert(consumed + buffers + grid.energy + (stored+charge)*PACKET_J == heat+nuclear);
        Machine &gen = machines[M_GENERATOR];
        int burned = (generatorCoal - gen.slots[SLOT_SECOND].count) * fuelTicks({itemById(COAL),0,1})
                     - field<int>(&gen,BE_BURN);
        assert(heat == burned * GEN_JOULES_PER_TICK);
        flight::State state = {};
        auto grant = flight::step(state,false,true,true,false,false,true,charge);
        assert(grant.action == flight::GRANT);
        int ticks = 0;
        while (charge || state.prepaid) {
            auto d = flight::step(state,false,true,false,true,true,true,charge);
            assert(d.powered);
            if (d.debit) --charge;
            ++ticks;
        }
        assert(ticks == 6400);
        printf("      Total    ");
        for (int n : previous) printf(" %3d",n);
        printf("  %us including %us charging, %d s waiting on cores, %d metal smelts\n",
               testTime/20,(testTime-beforeCharge)/20,waiting/20,smelts);
        printf("      Ore %d iron, %d osmium, 1 uranium. %d infusion jobs, %d coal for steel\n",
               spent[Key(IRON_ORE,0)],spent[Key(ORE_ITEM_ID,V_ORE)],operations[M_INFUSE],spent[Key(COAL,0)]);
        printf("      Heat %d FE (%d coal), reactor %d FE, quarry %d blocks, charge %d FE, flight %d s\n",
               heat*2/5,generatorCoal,nuclear*2/5,cost[M_BUILDER]/BUILDER_COST,flight::CAPACITY*1000,ticks/20);
        printf("      Work %d FE, left %d FE on controller, %d FE in machines, %d mB ethylene\n",
               consumed*2/5,grid.energy*2/5,buffers*2/5,grid.ethylene);
        wireless(charge,state,consumed,buffers,mars);
    }
};

static void run()
{
    Run(false).play();
    Run(true).play();
    Run(false).play(true);
    Run(true).play(true);
    puts("PASS  rocket, three fuel, Moon and first Mars fare, Warden offering and one Star Core with and without a quarry");
    stock.clear();
    terrain.clear();
    testTime = 0;
    puts("PASS  four Survival routes through eight cores, the complete Meka kit and a full flight charge");
    puts("PASS  all routes reuse the empty charger for an Ultimate Cube and 6,400 paid wireless flight ticks");
}
} // namespace progression
