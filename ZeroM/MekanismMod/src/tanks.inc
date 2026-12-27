// The controller is one third of a controller + tank pair. Share even the
// first bucket while keeping at least one 100 mB job ready at the controller.
// Round toward the controller so a 1 mB remainder is still usable.
static int controllerShare(int total)
{
    if (total <= 100) return total;
    const int share = (total + 2) / 3;
    return share < 100 ? 100 : share;
}
static void balanceReserve(int &stored, int &pool)
{
    int delta = pool - controllerShare(stored + pool);
    if (delta > 500) delta = 500;
    if (delta < -500) delta = -500;
    if (delta > RESERVE_CAP - stored) delta = RESERVE_CAP - stored;
    if (delta < -stored) delta = -stored;
    pool -= delta;
    stored += delta;
}

static int tankStep(int type, void *level, void *be, void *c, Upgrades &u, NetEnergy &net)
{
    Reserve &r = u.reserve;
    if (type == M_CHEM_TANK) {
        if (!(u.channels & PIPE_GAS)) return LOCAL_TANK;
        balanceReserve(r.hydrogen,net.hydrogen);
        balanceReserve(r.oxygen,net.oxygen);
        balanceReserve(r.ethylene,net.ethylene);
        return BUFFERING;
    }
    const bool linked = u.channels & PIPE_FLUID;
    u.source = (u.channels & PIPE_WATER_SOURCE) || touchesSource(level,be,u);
    if (u.source && r.water < RESERVE_CAP) {
        int room = RESERVE_CAP - r.water;
        r.water += room < WATER_CAPACITY ? room : WATER_CAPACITY;
    }
    Slot s = readSlot(c,SLOT_IN);
    int status = linked ? BUFFERING : r.water == RESERVE_CAP ? CUBE_FULL : LOCAL_TANK;
    if (s.item) {
        const bool fill = s.item == itemById(WATER_BUCKET);
        if (s.tagged || s.aux || (!fill && s.item != itemById(BUCKET))) return BAD_INPUT;
        void *out = itemById(fill ? BUCKET : WATER_BUCKET);
        // A previous deposit may already have moved into the controller.
        // Check the whole bucket before spending anything. Always use
        // local space and water first, and never cross a disconnected face.
        int local = fill ? RESERVE_CAP - r.water : r.water;
        if (local > WATER_CAPACITY) local = WATER_CAPACITY;
        const int remote = WATER_CAPACITY - local;
        if (!out || !roomFor(readSlot(c,SLOT_OUT),out,0,1)) status = BLOCKED;
        else if (remote && (!linked || remote > (fill ? GAS_CAPACITY - net.water : net.water)))
            status = fill ? CUBE_FULL : WATER_LOW;
        else {
            takeFromSlot(c,SLOT_IN,1);
            r.water += fill ? local : -local;
            net.water += fill ? remote : -remote;
            addToSlot(c,SLOT_OUT,out,0,1);
            return RUNNING;
        }
    }
    if (linked) balanceReserve(r.water,net.water);
    return status;
}

static int reactionStep(const PipezStorageApi *api, void *level, void *be, void *c, Upgrades &u, NetEnergy &net)
{
    if (!(u.channels & PIPE_RF)) return NO_RF;
    if (!(u.channels & PIPE_GAS)) return NO_GAS;
    u.source = (u.channels & PIPE_WATER_SOURCE) || touchesSource(level,be,u);
    if (!u.source && !hasWater(net,u,100)) return NEED_SOURCE;
    void *bio = ourItem(BIO_FUEL), *out = ourItem(SUBSTRATE);
    if (!bio || !out) return BAD_INPUT;
    if (!roomFor(readSlot(c,SLOT_OUT),out,0,1)) return BLOCKED;
    if (net.ethylene > net.maxGas() - 100) return GAS_FULL;
    if (net.energy < 5000) return NO_POWER;
    Slot in = readSlot(c,SLOT_IN);
    if (in.item && !plainBioFuel(in)) return BAD_INPUT;
    if (in.count < 2) {
        // Only a plain Bio Fuel sample can authorize a network withdrawal.
        // A complete manual batch works independently of that slot.
        Slot sample = readSlot(c,SLOT_SECOND);
        if (!sample.item) return NO_BIO;
        if (!plainBioFuel(sample)) return BAD_INPUT;
        int n = api->extract(level,BIO_FUEL,0,2-in.count);
        if (n > 0) addToSlot(c,SLOT_IN,bio,0,n);
    }
    if (readSlot(c,SLOT_IN).count < 2) return NO_BIO;
    int status = takeGas(net,level,GAS_REACTION,u);
    if (status != RUNNING) return status;
    takeFromSlot(c,SLOT_IN,2);
    if (!u.source) net.water -= 100;
    net.ethylene += 100;
    net.energy -= 5000;
    u.rate = 5000 / IO_DELAY;
    addToSlot(c,SLOT_OUT,out,0,1);
    return RUNNING;
}
