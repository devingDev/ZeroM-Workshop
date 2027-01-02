// Server-side, once per IO_DELAY ticks. The machine's native output slot is
// the transfer buffer. Only remove the number of items accepted by storage.
static int blockCode(void *level, int x, int y, int z)
{
    void *state = stateAt(level, x,y,z);
    return state ? wsids::localState(field<int>(state, 8)) : -1;
}

// The reactor block at the centre of any side, one block above the floor. The two
// centre cells may be air or coolant. Checked before every burn.
static bool formed(void *level, const BlockPos &p, bool &wet)
{
    return fission::whole([&](int x, int y, int z) { return blockCode(level,x,y,z); },p.x,p.y,p.z,&wet) != 0;
}
static void pullOne(const PipezStorageApi *api, void *level, void *c, int id)
{
    if (!readSlot(c, SLOT_IN).item && ourItem(id) && api->extract(level, id, 0, 1) == 1)
        addToSlot(c, SLOT_IN, ourItem(id), 0, 1);
}
static int reactorStep(const PipezStorageApi *api, void *level, void *be, void *c, Upgrades &u, NetEnergy &net)
{
    bool wet = false;
    if (!formed(level, field<BlockPos>(be, BE_POS), wet))
        return NO_SHELL;
    if (!(u.channels & PIPE_RF))
        return NO_RF;
    u.source = wet || (u.channels & PIPE_WATER_SOURCE) || touchesSource(level, be, u);
    // The core drinks every third turn, first of all when a fuel goes in.
    const bool sip = u.work <= 0 || u.work > REACTOR_CYCLES || u.work % REACTOR_SIP == 0;
    bool draw = !u.source && !u.water && hasWater(net,u,REACTOR_WATER);
    if (!u.source && !draw && !u.water) {
        Slot bucket = readSlot(c, SLOT_SECOND);
        if (bucket.item && bucket.item == itemById(WATER_BUCKET)) {
            takeFromSlot(c, SLOT_SECOND, 1);
            addToSlot(c, SLOT_SECOND, itemById(BUCKET), 0, 1);
            u.water = WATER_CAPACITY;
        }
    }
    if (sip && !u.source && !draw && u.water < REACTOR_WATER)
        return NO_WATER;
    if (net.energy > net.maxEnergy() - REACTOR_J * IO_DELAY)
        return FULL_POWER;
    if (!roomFor(readSlot(c, SLOT_OUT), ourItem(NUCLEAR_WASTE), 0, 1))
        return BLOCKED;
    if (u.work > REACTOR_CYCLES)
        u.work = 0;
    if (!u.work) {
        pullOne(api, level, c, FISSILE_FUEL);
        Slot fuel = readSlot(c, SLOT_IN);
        if (!fuel.item || fuel.item != ourItem(FISSILE_FUEL))
            return fuel.item ? BAD_INPUT : NO_FUEL;
        takeFromSlot(c, SLOT_IN, 1);
        u.work = REACTOR_CYCLES;
    }
    if (sip && draw) net.water -= REACTOR_WATER;
    else if (sip && !u.source) u.water -= REACTOR_WATER;
    net.energy += REACTOR_J * IO_DELAY;
    u.rate = REACTOR_J;
    if (--u.work % REACTOR_WASTE == 0)
        addToSlot(c, SLOT_OUT, ourItem(NUCLEAR_WASTE), 0, 1);
    return RUNNING;
}

static int barrelStep(const PipezStorageApi *api, void *level, void *c, Upgrades &u)
{
    void *waste = ourItem(NUCLEAR_WASTE);
    Slot s = readSlot(c, SLOT_IN);
    if (s.item && s.item != waste)
        return BAD_INPUT;
    if (!ourItem(DECAY_CORE) || !roomFor(readSlot(c,SLOT_OUT),ourItem(DECAY_CORE),0,1))
        return BLOCKED;
    // Leave the next batch in storage for another barrel. Manual stacks
    // and stacks already held by older saves still decay one at a time.
    if (!s.item) pullOne(api,level,c,NUCLEAR_WASTE);
    if (!readSlot(c, SLOT_IN).item) {
        u.work = 0;
        return NO_WASTE;
    }
    if (++u.work >= DECAY_CYCLES) {
        addToSlot(c,SLOT_OUT,ourItem(DECAY_CORE),0,1);
        takeFromSlot(c, SLOT_IN, 1);
        u.work = 0;
    }
    return RUNNING;
}

// Natural blocks only. No container, machine, liquid, bedrock or unknown
// state can be selected. Ores are returned intact for the processing line.
static int quarryDrop(int code, int &aux)
{
    aux = code & 15;
    switch (code >> 4) {
    case STONE:
        if (aux > 6) return 0;
        return aux ? STONE : COBBLESTONE;
    case 2: aux = 0; return 3; // grass -> dirt
    case 3: return aux <= 2 ? 3 : 0;
    case SAND: return aux <= 1 ? SAND : 0;
    case GRAVEL: case GOLD_ORE: case IRON_ORE: case COAL_ORE: case LAPIS_ORE:
    case DIAMOND_ORE: case REDSTONE_ORE: case EMERALD_ORE: case QUARTZ_ORE:
    case 87: case 88: case 121: case ANCIENT_DEBRIS:
        return aux ? 0 : code >> 4;
    case 74: aux = 0; return REDSTONE_ORE;
    case ORE_BLOCK_ID: return aux == V_ORE || aux == V_URANIUM ? ORE_ITEM_ID : 0;
    default: return 0;
    }
}
static int quarryLimit(int y) { return y > 2 ? (y - 2) * QUARRY_LAYER : 0; }
static int builderStep(void *level, void *be, void *c, Upgrades &u, NetEnergy &net)
{
    Slot card = readSlot(c, SLOT_IN);
    if (!card.item || card.item != ourItem(QUARRY_CARD))
        return card.item ? BAD_INPUT : NO_CARD;
    if (!(u.channels & PIPE_RF))
        return NO_RF;
    const BlockPos p = field<BlockPos>(be, BE_POS);
    const int limit = quarryLimit(p.y);
    int mined = 0;
    // Bounded CPU and block updates, even in an empty sky or a finished quarry.
    for (int i = 0; i < 12 && u.work < limit; ++i) {
        int x = p.x + u.work % QUARRY_SIDE - QUARRY_SIDE / 2;
        int z = p.z + (u.work / QUARRY_SIDE) % QUARRY_SIDE - QUARRY_SIDE / 2;
        int y = p.y - 2 - u.work / QUARRY_LAYER;
        int code = blockCode(level, x,y,z), aux;
        if (code < 0)
            return mined ? RUNNING : IDLE;
        int id = quarryDrop(code, aux);
        if (!id) {
            ++u.work;
            continue;
        }
        void *item = anyItem(id);
        // One kind fits in the slot. Another one waits for the next exchange, which empties it.
        if (!item || !roomFor(readSlot(c, SLOT_OUT), item, aux, 1))
            return mined ? RUNNING : BLOCKED;
        if (net.energy < BUILDER_COST)
            return mined ? RUNNING : NO_POWER;
        if (!mineBlock(level, x,y,z,code))
            return mined ? RUNNING : BLOCKED;
        addToSlot(c, SLOT_OUT, item, aux, 1);
        net.energy -= BUILDER_COST;
        u.rate += BUILDER_COST / IO_DELAY;
        ++u.work;
        if (++mined == BUILDER_BLOCKS) return RUNNING;
    }
    if (mined) return RUNNING;
    return u.work >= limit ? FINISHED : SCANNING;
}
// Each layer of the brick oven holds a charge. Its first load can make
// the three steel for the generator and Infuser. Compact stays faster.
static const int OVEN_STEPS = 16, SLOW_COKE_STEPS = 180, SLOW_STEEL_STEPS = 120, OVEN_BATCH = 3;
static int ovenSeconds(int total, int done)
{
    return done >= total ? 0 : ((total - done) * IO_DELAY + 19) / 20;
}

// Display and final payment both use the stacks that are there now.
// A partly filled output must never cost a whole load of materials.
static int ovenLoad(Slot in, Slot coke, Slot out, bool big, bool steel)
{
    int amount = big ? OVEN_BATCH : 1;
    if (in.count < amount) amount = in.count;
    if (steel && coke.count < amount) amount = coke.count;
    if (out.item) {
        const int room = maxStackOf(out.item) - out.count;
        if (room < amount) amount = room;
    }
    return amount > 0 ? amount : 0;
}
static int ovenLoad(void *c, bool big, bool steel)
{
    return ovenLoad(readSlot(c,SLOT_IN),readSlot(c,SLOT_SECOND),readSlot(c,SLOT_OUT),big,steel);
}
static int ovenDuration(bool slow, bool steel)
{
    return !slow ? OVEN_STEPS : steel ? SLOW_STEEL_STEPS : SLOW_COKE_STEPS;
}
static int ovenSteps(void *c, bool slow)
{
    return ovenDuration(slow,slow && readSlot(c,SLOT_IN).item == itemById(IRON_INGOT));
}
static bool slowOven(void *level, void *be)
{
    const BlockPos &p = field<BlockPos>(be,BE_POS);
    void *state = stateAt(level,p.x,p.y,p.z);
    return state && coke::facing(wsids::localState(field<int>(state,8)));
}
enum OvenStep { BAKE_COAL, MAKING_COKE, MOVE_COKE, ADD_COKE, ADD_IRON, MAKING_STEEL, TAKE_STEEL,
                OVEN_BLOCKED, OVEN_WRONG };

// Read-only help for the early game. Give the next useful action even
// after a job completes, while its last server status is still RUNNING.
static OvenStep ovenPrompt(void *c, int status)
{
    if (status == BAD_INPUT) return OVEN_WRONG;
    Slot in = readSlot(c, SLOT_IN);
    Slot out = readSlot(c, SLOT_OUT);
    bool coke = readSlot(c, SLOT_SECOND).item == ourItem(COAL_COKE);
    if (out.item == ourItem(COAL_COKE) && (!in.item || in.item == itemById(IRON_INGOT)))
        return coke ? OVEN_BLOCKED : MOVE_COKE;
    if (status == BLOCKED) return OVEN_BLOCKED;
    if (in.item == itemById(COAL)) return MAKING_COKE;
    if (in.item == itemById(IRON_INGOT)) return coke ? MAKING_STEEL : ADD_COKE;
    if (out.item == ourItem(STEEL_INGOT)) return TAKE_STEEL;
    return coke ? ADD_IRON : BAKE_COAL;
}

static int ovenStep(void *c, Upgrades &u, bool slow = false)
{
    Slot in = readSlot(c,SLOT_IN), coke = readSlot(c,SLOT_SECOND);
    bool steel = in.item == itemById(IRON_INGOT);
    if (!in.item || in.tagged || in.aux || (!steel && in.item != itemById(COAL)) ||
        (steel && (!coke.item || coke.item != ourItem(COAL_COKE) || coke.tagged || coke.aux))) {
        u.work = 0;
        return !in.item || (steel && !coke.item) ? NEED_INPUT : BAD_INPUT;
    }
    void *out = ourItem(steel ? STEEL_INGOT : COAL_COKE);
    const Slot old = readSlot(c,SLOT_OUT);
    if (!out || !roomFor(old,out,0,1)) return BLOCKED;
    if (u.lane[0] != steel) u.lane[0] = steel, u.work = 0;      // half baked coal is no half made steel
    const int steps = ovenDuration(slow,steel);
    if (++u.work >= steps) {
        const int n = ovenLoad(in,coke,old,slow,steel);
        u.work = steps - 1;    // retry on the next exchange if the slot refused delivery
        if (!n) return BLOCKED;
        addToSlot(c,SLOT_OUT,out,0,n);
        const Slot result = readSlot(c,SLOT_OUT);
        const int made = result.count - old.count;
        if (result.item != out || result.aux || made <= 0 || made > n) return BLOCKED;
        takeFromSlot(c,SLOT_IN,made);
        if (steel) takeFromSlot(c,SLOT_SECOND,made);
        u.work = 0;
    }
    return RUNNING;
}

static int clocheStep(const PipezStorageApi *api, void *level, void *be, void *c, Upgrades &u, NetEnergy &net)
{
    const int cost = CLOCHE_J_PER_TICK * IO_DELAY;
    if ((unsigned)u.work >= CLOCHE_STEPS) u.work = 0;
    // Don't scan neighbouring blocks while idle, unless a player can see the gauge.
    const bool visible = be == openBe;
    u.source = (u.channels & PIPE_WATER_SOURCE) || (visible && touchesSource(level,be,u));
    const Slot seed = readSlot(c,SLOT_IN);
    if (!seed.item) return NEED_SEED;
    Crop other{};
    const Crop *crop = cropOf(seed,&other);
    if (!crop || seed.count != 1) return BAD_INPUT;
    void *product = itemById(crop->product);
    const Slot out = readSlot(c,SLOT_OUT);
    if (!product || !roomFor(out,product,0,crop->yield)) return BLOCKED;
    if (!(u.channels & PIPE_RF)) return NO_RF;
    if (net.energy < cost) return NO_POWER;
    // Only check network stock when starting an exportable crop. Retry
    // every ten seconds while stocked, or resume local harvest immediately
    // if the output face is disconnected.
    const bool check = !u.work && (u.channels & PIPE_ITEMS) && !(u.channels & PIPE_NO_PUSH) && api->count;
    if (!check) u.cropRetry = 0;
    if (u.cropRetry) {
        --u.cropRetry;
        return u.cropPause;
    }
    const bool harvest = u.work + 1 == CLOCHE_STEPS;
    const bool supplied = hasWater(net,u,CLOCHE_WATER);
    // A tank guarantees the current step. Only look for a higher priority
    // renewable source when drawing the water or showing the gauge.
    if (!u.source && !visible && (!supplied || harvest)) u.source = touchesSource(level,be,u);
    if (!u.source && !supplied) return NEED_WATER;
    if (check) {
        if (api->count(level,crop->product,0) >= CLOCHE_STOCK) u.cropPause = CROP_STOCKED;
        else if (crop->fuel && api->count(level,BIO_FUEL,0) >= CLOCHE_STOCK) u.cropPause = BIO_STOCKED;
        else u.cropPause = RUNNING;
        if (u.cropPause != RUNNING) {
            u.cropRetry = CLOCHE_RETRY - 1;
            return u.cropPause;
        }
    }

    // Work records paid exchanges. The seed stays planted, and water is
    // charged once at harvest so a save or a disconnected pipe cannot
    // charge a second dose or complete a crop without a water supply.
    if (harvest) {
        addToSlot(c,SLOT_OUT,product,0,crop->yield);
        const Slot result = readSlot(c,SLOT_OUT);
        if (result.item != product || result.count != out.count+crop->yield) return BLOCKED;
        if (!u.source) net.water -= CLOCHE_WATER;
    }
    net.energy -= cost;
    u.rate = CLOCHE_J_PER_TICK;
    u.work = harvest ? 0 : u.work + 1;
    return RUNNING;
}
#include "farm.inc"
#include "chemistry.inc"
#include "tanks.inc"

static void industryIo(const PipezStorageApi *api, void *level, int type, void *be, void *c, NetEnergy &net)
{
    Upgrades &u = *upgradesOf(be, true);
    u.rate = 0;
    u.source = false;
    int total;
    int *remote = nullptr;
    if (type == M_OVEN) {
        const bool slow = slowOven(level,be);
        u.status = ovenStep(c,u,slow);
        total = ovenSteps(c,slow);
    } else if (type == M_CLOCHE) {
        u.status = clocheStep(api,level,be,c,u,net);
        total = CLOCHE_STEPS;
    } else if (type == M_FARM) {
        u.status = farmStep(api,level,c,u,net,total);
    } else if (type == M_PRC) {
        u.status = reactionStep(api,level,be,c,u,net);
        u.work = net.ethylene;
        total = net.maxGas();
    } else if (type == M_FLUID_TANK || type == M_CHEM_TANK) {
        u.status = tankStep(type,level,be,c,u,net);
        u.work = type == M_FLUID_TANK ? u.reserve.water :
            (u.reserve.hydrogen + u.reserve.oxygen + u.reserve.ethylene) / 3;
        total = RESERVE_CAP;
    } else if (isCube(type)) {
        if (type == M_ULT_CUBE) remote = wirelessBalance(level,be);
        u.status = cubeStep(type,u,net,remote);
        total = cubeCapacity(type);
    } else if (chemical(type)) {
        u.status = chemicalStep(api,level,type,be,c,u,net);
        u.work = u.status == RUNNING ? 1 : 0;
        total = 1;
    } else if (type == M_REACTOR) {
        u.status = reactorStep(api, level, be, c, u, net);
        total = REACTOR_CYCLES;
    } else if (type == M_BUILDER) {
        u.status = builderStep(level, be, c, u, net);
        total = quarryLimit(field<BlockPos>(be, BE_POS).y);
    } else {
        u.status = barrelStep(api, level, c, u);
        total = DECAY_CYCLES;
    }
    field<int>(be, BE_BURN) = type == M_OVEN || type == M_FLUID_TANK || type == M_CHEM_TANK ?
        u.work * 1000 / total : net.energyGauge();
    field<int>(be, BE_BURN_MAX) = 1000;
    int progress = remote ? *remote : u.work;
    if (progress > total) progress = total;
    field<int>(be, BE_COOK) = total > 32767 ? progress * 1000 / total : progress;
    field<int>(be, BE_COOK_MAX) = total > 32767 ? 1000 : total > 0 ? total : 1;
}
