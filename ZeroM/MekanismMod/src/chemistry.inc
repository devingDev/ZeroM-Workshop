// A controller trades whole kFE packets. A directly wired cube can also
// hold the fraction left by a machine. Reserve space for that fraction.
static int cubeStep(int type, Upgrades &u, NetEnergy &net, int *remote = nullptr)
{
    int cap = cubeCapacity(type);
    int &balance = remote ? *remote : u.work;
    if (balance < 0 || balance > cap)
        balance = 0;
    if (!(u.channels & PIPE_RF))
        return NO_RF;
    // A common midpoint prevents adjacent cubes from charging each other.
    int packets = (net.energy - NET_CAPACITY / 2) / PACKET_J;
    int limit = 4 << (type - M_CUBE);
    if (packets > limit) packets = limit;
    if (packets < -limit) packets = -limit;
    int room = cap - balance - (u.cubeRemainder != 0);
    if (packets > room) packets = room;
    if (packets < -balance) packets = -balance;
    balance += packets;
    net.energy -= packets * PACKET_J;
    u.rate = (packets < 0 ? -packets : packets) * PACKET_J / IO_DELAY;
    if (packets) return packets > 0 ? CHARGING : DISCHARGING;
    return balance == cap ? CUBE_FULL : balance || u.cubeRemainder ? IDLE : CUBE_EMPTY;
}

// Call only once the input, output space, water and power are confirmed.
// Rotate after servicing a waiting job so a fast injector cannot starve
// the larger reaction and dissolution batches on a shared Separator.
static int takeGas(NetEnergy &net, void *level, GasJob job, const Upgrades &machine)
{
    GasDemand &d = net.demand;
    GasCost cost = gasCost[job];
    uint32_t now = (uint32_t)gameTime(level);
    GasCost held = reservedGas(net, now, job);
    const int bit = 1 << job;
    const uintptr_t self = reinterpret_cast<uintptr_t>(&machine);
    bool other = (d.pending & bit) && d.owner[job] != self;
    if (other) {
        // A second machine of this type may take surplus, but must leave
        // its peer one batch. Earlier jobs still have first claim.
        if (held.hydrogen < cost.hydrogen) held.hydrogen = cost.hydrogen;
        if (held.oxygen < cost.oxygen) held.oxygen = cost.oxygen;
    } else {
        // A disconnected peer cannot keep its place by proxy. It must
        // have asked since the owner's previous exchange.
        if (!(d.pending & bit) || !(d.waitingSeen & bit)) d.waiting[job] = 0;
        d.waitingSeen &= ~bit;
    }
    bool needH2 = cost.hydrogen && net.hydrogen < cost.hydrogen + held.hydrogen;
    bool needO2 = cost.oxygen && net.oxygen < cost.oxygen + held.oxygen;
    if (needH2 || needO2) {
        if (other) {
            if (!d.waiting[job]) d.waiting[job] = self;
            if (d.waiting[job] == self) d.waitingSeen |= bit;
        } else {
            d.pending |= bit;
            d.owner[job] = self;
            d.until[job] = now + 2 * IO_DELAY;
        }
        return needH2 ? NEED_H2 : NEED_O2;
    }
    if (other) {
        if (d.waiting[job] == self) {
            d.waiting[job] = 0;
            d.waitingSeen &= ~bit;
        }
    } else if (d.pending & bit) {
        if (d.waiting[job]) {
            d.owner[job] = d.waiting[job];
            d.waiting[job] = 0;
            d.until[job] = now + 2 * IO_DELAY;
        } else {
            d.clear(job);
        }
        if (!held.hydrogen && !held.oxygen)
            d.next = (job + 1) % GAS_JOBS;
    }
    net.hydrogen -= cost.hydrogen;
    net.oxygen -= cost.oxygen;
    return RUNNING;
}

// Per operation. The left slot is an exact pull sample and is never spent.
// Without a sample only the centre input is processed.
struct ChemicalCost { int joules; GasJob gas; bool water; };
static const ChemicalCost costs[] = {
    {5000, GAS_PURIFY, false},
    {7500, GAS_INJECT, false},
    {15000, GAS_DISSOLVE, false},
    {2500, GAS_JOBS, true},     // washing
    {5000, GAS_JOBS, false}     // crystallization
};
static_assert(sizeof costs / sizeof *costs == M_CRYSTAL-M_PURIFY+1, "chemical costs");
static int chemicalStep(const PipezStorageApi *api, void *level, int type, void *be,
                        void *c, Upgrades &u, NetEnergy &net)
{
    const ChemicalCost &cost = costs[type-M_PURIFY];
    if (!(u.channels & PIPE_RF)) return NO_RF;
    if (cost.gas != GAS_JOBS && !(u.channels & PIPE_GAS)) return NO_GAS;
    u.source = cost.water && ((u.channels & PIPE_WATER_SOURCE) || touchesSource(level,be,u));
    bool draw = cost.water && !u.source;
    if (draw && !hasWater(net,u,100)) return NEED_SOURCE;
    Slot in = readSlot(c,SLOT_IN);
    if (!in.item) {
        Slot sample = readSlot(c,SLOT_SECOND);
        if (!sample.item) return NEED_INPUT;
        if (sample.tagged) return BAD_INPUT;
        int r = recipeFor(type,sample);
        if (r < 0) return BAD_INPUT;
        if (!(u.channels & PIPE_ITEMS)) return NO_ITEMS;
        if (api->extract(level,RECIPES[r].inId,sample.aux,1) != 1) return NEED_INPUT;
        addToSlot(c,SLOT_IN,sample.item,sample.aux,1);
        in = readSlot(c,SLOT_IN);
    }
    int r = recipeFor(type,in);
    if (r < 0) return BAD_INPUT;
    const MRecipe &recipe = RECIPES[r];
    if (!roomFor(readSlot(c,SLOT_OUT),recOut[r],recipe.outAux,recipe.outCount)) return BLOCKED;
    if (net.energy < cost.joules) return NO_POWER;
    if (cost.gas != GAS_JOBS) {
        int status = takeGas(net,level,cost.gas,u);
        if (status != RUNNING) return status;
    }
    if (draw) net.water -= 100;
    net.energy -= cost.joules;
    takeFromSlot(c,SLOT_IN,1);
    addToSlot(c,SLOT_OUT,recOut[r],recipe.outAux,recipe.outCount);
    u.rate = cost.joules / IO_DELAY;
    return RUNNING;
}
