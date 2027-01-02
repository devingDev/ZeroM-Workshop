#include "../../common/include/pipez_water.h"
// One exchange per IO_DELAY ticks. Never debit a bucket until its return slot fits.
// Source water is renewable. A bucket feeds the local tank only when no source touches it.
static bool touchesSource(void *level, void *be, const Upgrades &u)
{
    const BlockPos &p = field<BlockPos>(be, BE_POS);
    for (int d = 0; d < 6; ++d) {
        if (u.sides[d] != FACE_AUTO && u.sides[d] != FACE_FLUID)
            continue;
        void *st = stateAt(level, p.x + DX[d], p.y + DY[d], p.z + DZ[d]);
        if (!st)
            continue;
        if (pipez::renewableWater(wsids::localState(field<int>(st,8))))
            return true;
    }
    return false;
}
static bool hasWater(const NetEnergy &net, const Upgrades &u, int amount)
{
    return (u.channels & PIPE_FLUID) && net.water >= amount;
}

struct GasCost { int hydrogen, oxygen; };
static const GasCost gasCost[GAS_JOBS] = {
    {0,20}, {40,0}, {80,40}, {100,0}  // purification, injection, dissolution, reaction
};

// Hold one operation for the first waiting consumer of each gas. Other
// consumers and the generator may still use surplus. A stopped machine's
// request expires even across a wrapped game clock. No network scans.
static GasCost reservedGas(NetEnergy &net, uint32_t now, GasJob self = GAS_JOBS)
{
    GasDemand &d = net.demand;
    GasCost held = {};
    for (int k = 0; d.pending && k < GAS_JOBS; ++k) {
        int job = (d.next + k) % GAS_JOBS;
        int bit = 1 << job;
        if (!(d.pending & bit)) continue;
        uint32_t remaining = d.until[job] - now;
        if (!remaining || remaining > 2 * IO_DELAY) {
            d.clear(job);
            continue;
        }
        if (job == self) break;
        if (!held.hydrogen) held.hydrogen = gasCost[job].hydrogen;
        if (!held.oxygen) held.oxygen = gasCost[job].oxygen;
    }
    return held;
}

static int splitRoom(const NetEnergy &net, const Upgrades &up, GasCost held)
{
    int room = (net.maxGas() - net.hydrogen) / 2;
    // A burner can turn every spare mB straight back into less energy.
    // On that grid only split for real jobs, including an odd H2 deficit.
    // Allow a new burner one poll to announce itself before each fast
    // Separator can spend a whole controller on speculative production.
    if (net.demand.burnerTick || (!up.gasPolled && up.n[UP_SPEED]))
        room = held.hydrogen > net.hydrogen ? (held.hydrogen - net.hydrogen + 1) / 2 : 0;
    int needed = held.oxygen - net.oxygen;
    return room > needed ? room : needed;
}
static int splitCost(const Upgrades &up)
{
    // Per mB of water, so upgrades cost the same as in every other machine: a faster turn is a shorter one.
    // Cost never falls below 50 J for 2 mB H2 (40 J recovered), even at max upgrades.
    int cost = (int)(100 * usageOf(&up) * opTicksOf(&up) / OP_TICKS + 0.5f);
    return cost < J_PER_TICK ? J_PER_TICK : cost;
}
static int splitWater(NetEnergy &net, Upgrades &up, bool source, GasCost held = {})
{
    int cost = splitCost(up);
    int room = splitRoom(net, up, held);
    int units = IO_DELAY * OP_TICKS / opTicksOf(&up);
    if (units > room)
        units = room;
    if (units > net.energy / cost)
        units = net.energy / cost;
    if (!source) {
        int &supply = !up.water && hasWater(net,up,1) ? net.water : up.water;
        if (units > supply) units = supply;
        supply -= units;
    }
    net.energy -= units * cost;
    net.hydrogen += 2 * units;
    // Only newly split surplus is vented. With a full hydrogen pool we
    // spend no more than the current oxygen consumer needs, even at speed 8.
    if (net.hydrogen > net.maxGas())
        net.hydrogen = net.maxGas();
    net.oxygen += units;
    if (net.oxygen > net.maxGas())
        net.oxygen = net.maxGas();   // vent excess oxygen until an oxygen consumer is available
    return units * cost;
}
static int burnHydrogen(NetEnergy &net, int reserved = 0)
{
    if (net.hydrogen <= reserved) return 0;
    const int joules = 20;
    int fuel = (net.maxEnergy() - net.energy) / joules;
    if (fuel > 10 * IO_DELAY)
        fuel = 10 * IO_DELAY;
    if (fuel > net.hydrogen - reserved)
        fuel = net.hydrogen - reserved;
    net.hydrogen -= fuel;
    net.energy += fuel * joules;
    return fuel * joules;
}
static void fillSeparator(const PipezStorageApi *api, void *level, void *c, Upgrades &up)
{
    void *water = itemById(WATER_BUCKET), *empty = itemById(BUCKET);
    if (!water || !empty || !roomFor(readSlot(c, SLOT_OUT), empty, 0, 1)) return;
    Slot in = readSlot(c, SLOT_IN);
    if (!in.item && passes(filterOf(&up), water, 0) && api->extract(level, WATER_BUCKET, 0, 1) == 1) {
        addToSlot(c, SLOT_IN, water, 0, 1);
        in = readSlot(c, SLOT_IN);
    }
    if (in.item == water && in.aux == 0) {
        takeFromSlot(c, SLOT_IN, 1);
        addToSlot(c, SLOT_OUT, empty, 0, 1);
        up.water = WATER_CAPACITY;
    }
}
// The furnace menu sends signed shorts. The generator swaps the bar and
// arrow. Losing one channel must not blank the other channel's meter.
static void gasMeters(void *be, int type, const NetEnergy &net, int channels)
{
    int energy = (channels & PIPE_RF) ? net.energyGauge() : 0;
    int hydrogen = (channels & PIPE_GAS) ? net.hydrogen : 0;
    int total = net.maxGas();
    if (total > 32767) {
        hydrogen = hydrogen * 1000 / total;
        total = 1000;
    }
    field<int>(be, BE_BURN) = type == M_GAS ? hydrogen : energy;
    field<int>(be, BE_BURN_MAX) = type == M_GAS ? total : 1000;
    field<int>(be, BE_COOK) = type == M_GAS ? energy : hydrogen;
    field<int>(be, BE_COOK_MAX) = type == M_GAS ? 1000 : total;
}

static void pauseGas(void *level, void *be, int type, Upgrades &up, const NetEnergy &net, int status)
{
    up.rate = 0;
    up.status = status;
    up.source = type == M_SEPARATOR && ((up.channels & PIPE_WATER_SOURCE) ||
                (be == openBe && touchesSource(level,be,up)));
    gasMeters(be,type,net,up.channels);
}

static void gasIo(const PipezStorageApi *api, void *level, int type, void *be, void *c, NetEnergy &net)
{
    Upgrades *up = upgradesOf(be, true);
    if (!up)
        return;
    GasDemand &d = net.demand;
    uint32_t now = type == M_GAS || d.pending || d.burnerTick ? (uint32_t)gameTime(level) : 0;
    GasCost held = d.pending ? reservedGas(net, now) : GasCost{};
    // Two-tick resolution leaves zero for disconnected. The one-byte
    // heartbeat lives in GasDemand's padding and expires after a missed poll.
    uint8_t stamp = (uint8_t)(now | 1u);
    if (type == M_GAS) {
        d.burnerTick = stamp;
        if (net.ethylene) {
            int amount = (net.maxEnergy() - net.energy) / ETHYLENE_J;
            if (amount > ETHYLENE_TURN) amount = ETHYLENE_TURN;
            if (amount > net.ethylene) amount = net.ethylene;
            net.ethylene -= amount;
            net.energy += amount * ETHYLENE_J;
            up->rate = amount * ETHYLENE_J / IO_DELAY;
        } else {
            up->rate = burnHydrogen(net, held.hydrogen) / IO_DELAY;
        }
    } else {
        if ((uint8_t)(stamp - d.burnerTick) >= 2 * IO_DELAY)
            d.burnerTick = 0;
        bool room = splitRoom(net, *up, held) > 0;
        bool canSplit = room && net.energy >= splitCost(*up);
        // Only a working machine or a visible water readout needs a block scan.
        if (canSplit || be == openBe)
            up->source = (up->channels & PIPE_WATER_SOURCE) || touchesSource(level, be, *up);
        up->rate = 0;
        if (canSplit) {
            if (!up->source && !up->water && !hasWater(net,*up,1))
                fillSeparator(api,level,c,*up);
            up->rate = splitWater(net,*up,up->source,held) / IO_DELAY;
        }
        if (up->rate)
            up->status = RUNNING;
        else if (!room)
            up->status = net.hydrogen >= net.maxGas()-1 ? H2_FULL : WAIT_GAS_JOB;
        else
            up->status = canSplit ? NEED_WATER : NO_POWER;
        up->gasPolled = true;
    }
    gasMeters(be,type,net,PIPE_RF|PIPE_GAS);
}
