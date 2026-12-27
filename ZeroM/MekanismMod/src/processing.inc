// ---- the machines: our logic in FurnaceBlockEntity::tick for our machine blocks ----
// Also queried by the UI. Never move material or change the job in a preview.
static int infuserRecipe(void *c, const Slot &in, const Tank *tank)
{
    if (!in.item || in.tagged || !tank)
        return -1;
    Slot s2 = readSlot(c, SLOT_SECOND);
    if (s2.tagged)
        return -1;
    if (s2.item) {
        // An explicit ingredient wins, even when the tank could make a
        // different product from the same iron. An invalid pair waits.
        const InfuseSource *src = infuseSource(s2.item, s2.aux);
        return src ? recipeFor(M_INFUSE, in, src->type) : -1;
    }
    int r = tank->type != INF_NONE ? recipeFor(M_INFUSE, in, tank->type) : -1;
    if (r >= 0) return r;
    // A unique job can resume from its own saved balance. Never guess
    // between steel and alloy when the user hasn't selected a material.
    if (in.item == itemById(IRON_INGOT)) return -1;
    r = recipeFor(M_INFUSE, in);
    return r >= 0 && tank->amountOf(RECIPES[r].inf) ? r : -1;
}

// A number of uses is meaningful only when the cost is known. Diamond
// always costs 20, but redstone costs 10 for iron and 20 for osmium.
// A negative result asks the idle UI to show points until a job is selected.
static int infusionUses(void *c, const Tank &tank)
{
    if (tank.type == INF_NONE || tank.amount <= 0) return 0;
    int job = infuserRecipe(c, readSlot(c,SLOT_IN), &tank);
    if (job >= 0 && RECIPES[job].inf == tank.type && RECIPES[job].infAmount > 0)
        return tank.amount / RECIPES[job].infAmount;
    int cost = 0;
    for (const auto &r : RECIPES) {
        if (r.type != M_INFUSE || r.inf != tank.type) continue;
        if (cost && cost != r.infAmount) return -1;
        cost = r.infAmount;
    }
    return cost > 0 ? tank.amount / cost : -1;
}

static bool opFor(int type, void *c, const Slot &in, Tank *tank, Op &op)
{
    if (in.tagged)
        return false;
    int r = type == M_INFUSE ? infuserRecipe(c, in, tank) : in.item ? recipeFor(type, in) : -1;
    if (r >= 0) {
        op = {r, recOut[r], RECIPES[r].outAux, RECIPES[r].outCount, RECIPES[r].inf, RECIPES[r].infAmount};
        return true;
    }
    return type == M_SMELT && in.item && furnaceResult(c, op);
}

// Empty filter means no automatic input.
struct PullFilter { int n; int slot[NUM_FILTERS]; void *item[NUM_FILTERS]; int aux[NUM_FILTERS]; };
static bool holdPull;       // an order needs this machine: its own filter waits until the slot is free
static PullFilter filterOf(const Upgrades *u)
{
    PullFilter f = {};
    if (!holdPull && u && u->extra)
        for (int k = 0; k < NUM_FILTERS; k++) {
            Slot s = readExtraSlot(u->extra, FILTER_FIRST + k);
            if (s.item && !s.tagged) {
                f.slot[f.n] = FILTER_FIRST + k;
                f.item[f.n] = s.item;
                f.aux[f.n++] = s.aux;
            }
        }
    return f;
}
static bool passes(const PullFilter &f, void *item, int aux)
{
    for (int k = 0; k < f.n; k++)
        if (f.item[k] == item && f.aux[k] == aux)
            return true;
    return false;
}
// Validate the actual filter stack before extracting anything. The filter may have gaps.
static bool canPull(int type, const Upgrades *up, int slot, const Slot &want)
{
    Op op;
    return recipeFor(type, want) >= 0 ||
           (type == M_SMELT && up && up->extra && furnaceResult(up->extra, op, slot));
}
static bool plainBioFuel(const Slot &s)
{
    return s.item && s.item == ourItem(BIO_FUEL) && !s.aux && !s.tagged;
}

#include "work_status.h"
#include "gas.inc"
#include "crops.inc"
#include "industry.inc"

static int pullLimit(void *item)
{
    int limit = maxStackOf(item);
    return limit < PULL ? limit : PULL;
}
static int pullFiltered(const PipezStorageApi *api, void *level, const PullFilter &filter,
                        int k, int want, unsigned &missing)
{
    int id = itemIdOf(filter.item[k]);
    int got = id >= 0 ? api->extract(level, id, filter.aux[k], want) : 0;
    if (!got)
        for (int j = 0; j < filter.n; ++j)
            if (filter.item[j] == filter.item[k] && filter.aux[j] == filter.aux[k])
                missing |= 1u << j;
    return got;
}
static void topUp(const PipezStorageApi *api, void *level, void *c, int slot, const Slot &in,
                  const PullFilter &filter, unsigned &missing)
{
    if (!in.item || in.tagged)
        return;
    int want = pullLimit(in.item) - in.count;
    if (want <= 0)
        return;
    for (int k = 0; k < filter.n; ++k) {
        if (filter.item[k] != in.item || filter.aux[k] != in.aux || (missing & (1u << k)))
            continue;
        int got = pullFiltered(api, level, filter, k, want, missing);
        if (got > 0)
            addToSlot(c, slot, in.item, in.aux, got);
        break;
    }
}

static void chooseInfusion(void *be, Tank &tank, int material)
{
    if (material == tank.type) return;
    tank.select(material);
    field<int>(be, BE_COOK) = 0;
}

// The first compatible filter sample selects the automatic recipe. Pull
// just enough to finish one item, so switching jobs leaves no old stack
// in the material slot and a large diamond supply stays in storage.
static void pullInfusion(const PipezStorageApi *api, void *level, void *be, void *c,
                         const PullFilter &filter, Tank &tank)
{
    Slot in = readSlot(c, SLOT_IN);
    if (!in.item || in.tagged) return;
    Slot second = readSlot(c, SLOT_SECOND);
    if (second.tagged) return;
    const InfuseSource *manual = infuseSource(second.item, second.aux);
    if (second.item && !manual) return;
    int recipe = -1;
    for (int i = 0; i < filter.n; ++i) {
        const InfuseSource *s = infuseSource(filter.item[i], filter.aux[i]);
        if (!s || !s->pull || (manual && s->type != manual->type)) continue;
        recipe = recipeFor(M_INFUSE, in, s->type);
        if (recipe >= 0) break;
    }
    if (recipe < 0) return;
    const MRecipe &r = RECIPES[recipe];
    chooseInfusion(be, tank, r.inf);
    int missing = r.infAmount - tank.amount - (manual ? second.count * manual->amount : 0);
    if (missing <= 0 || !roomFor(readSlot(c,SLOT_OUT),recOut[recipe],r.outAux,r.outCount)) return;
    for (const InfuseSource &s : INFUSE_SOURCES) {
        if (s.type != r.inf || !s.pull || (manual && manual != &s)) continue;
        void *item = anyItem(s.id);
        if (!item || !passes(filter,item,s.aux)) continue;
        int want = (missing + s.amount - 1) / s.amount;
        int got = api->extract(level,s.id,s.aux,want);
        if (got > 0) {
            addToSlot(c,SLOT_SECOND,item,s.aux,got);
            return;
        }
    }
}

static void refillBuffer(void *be, NetEnergy &net, int lanes, const Upgrades *up);
// a factory: outputs to the network; lanes topped up with their kind, empty lanes get the filter's items (the
// first lane that's empty takes the next filter item the network has: different items spread over the lanes)
static void factoryIo(const PipezStorageApi *api, void *level, int type, void *be, NetEnergy &net)
{
    Upgrades *up = upgradesOf(be, true);
    void *c = extrasOf(up);
    if (!c)
        return;
    int lanes = lanesOf(type), base = baseOf(type);
    const PullFilter filter = filterOf(up);
    // All lanes share one storage snapshot. A failed pull stays empty
    // until a lane exports something or the next exchange starts.
    int next = 0;
    unsigned missing = 0;
    for (int i = 0; i < lanes; i++) {
        Slot out = readExtraSlot(c, LANE_OUT + i);
        if (out.item && !out.tagged) {
            int id = itemIdOf(out.item);
            int put = id >= 0 ? api->insert(level, id, out.aux, out.count) : 0;
            if (put > 0) {
                takeFromSlot(c, LANE_OUT + i, put);
                missing = 0;
            }
        }
        Slot in = readExtraSlot(c, LANE_IN + i);
        if (in.item) {
            topUp(api, level, c, LANE_IN + i, in, filter, missing);
            continue;
        }
        for (int tries = 0; tries < filter.n; tries++) {
            int k = (next + tries) % filter.n;
            if (missing & (1u << k))
                continue;
            Slot want = {filter.item[k], filter.aux[k], 1};
            if (!canPull(base, up, filter.slot[k], want))
                continue;
            int got = pullFiltered(api, level, filter, k, pullLimit(want.item), missing);
            if (got > 0) {
                addToSlot(c, LANE_IN + i, want.item, want.aux, got);
                next = k + 1;
                break;
            }
        }
    }
    refillBuffer(be, net, lanes, up);
}
// auto-sort (like Mekanism's factories): an empty lane takes half of the fullest lane, so one stack feeds all
static void spreadLanes(void *c, int lanes)
{
    // Each sort sees a live snapshot. Track successful splits locally rather
    // than acquiring seven more native stack references per empty lane.
    int counts[MAX_LANES];
    for (int i = 0; i < lanes; ++i) {
        Slot s = readExtraSlot(c, LANE_IN + i);
        counts[i] = s.tagged ? -1 : s.count;
    }
    for (int i = 0; i < lanes; ++i) {
        if (counts[i])
            continue;
        int from = -1, most = 1;
        for (int j = 0; j < lanes; ++j) {
            if (counts[j] > most) {
                most = counts[j];
                from = j;
            }
        }
        if (from < 0)
            return;
        // The transfer still checks the actual stacks and the accepted count.
        int moved = transferMachineStack(c, LANE_IN + from, c, LANE_IN + i, most / 2);
        counts[from] -= moved;
        counts[i] = moved;
    }
}
// the energy buffer from the network (a factory: lanes times the buffer and the rate)
static void refillBuffer(void *be, NetEnergy &net, int lanes, const Upgrades *up)
{
    int cap = capacityOf(up) * lanes;
    int buf = field<int>(be, BE_BURN), want = cap - buf;
    int rate = (int)(usageOf(up) * 2 + 1) * lanes;   // takes twice what it uses, at least INPUT_TICKS
    if (rate < INPUT_TICKS)
        rate = INPUT_TICKS;
    if (want > rate * IO_DELAY)
        want = rate * IO_DELAY;
    if (want > 0 && net.energy >= J_PER_TICK) {
        int ticks = net.energy / J_PER_TICK < want ? net.energy / J_PER_TICK : want;
        net.energy -= ticks * J_PER_TICK;
        field<int>(be, BE_BURN) = buf + ticks;
        field<int>(be, BE_BURN_MAX) = cap;
    }
}
static void networkIo(const PipezStorageApi *api, void *level, int type, void *be, void *c, NetEnergy &net, Tank *tank)
{
    if (isFactory(type))
        return factoryIo(api, level, type, be, net);
    Slot out = readSlot(c, SLOT_OUT);
    if (out.item && !out.tagged) {
        int id = itemIdOf(out.item);
        int put = id >= 0 ? api->insert(level, id, out.aux, out.count) : 0;
        if (put > 0)
            takeFromSlot(c, SLOT_OUT, put);
    }
    // A hopper or a previous version may have supplied an item with NBT.
    // Never feed it to an ID-only operation, even if the item ID matches.
    // The cloche validates its permanent, unconsumed planting stock itself.
    bool usesInput = type == M_SEPARATOR || (industrial(type) && !isCube(type) && type != M_CHEM_TANK && type != M_CLOCHE);
    Slot input = usesInput ? readSlot(c,SLOT_IN) : Slot{};
    bool consumesSecond = type == M_OVEN || type == M_REACTOR;
    if (input.tagged || (type == M_BUILDER && input.aux) || (consumesSecond && readSlot(c, SLOT_SECOND).tagged)) {
        if (Upgrades *u = upgradesOf(be, true)) {
            if (usesGas(type)) return pauseGas(level,be,type,*u,net,BAD_INPUT);
            u->status = BAD_INPUT;
            u->rate = 0;
        }
        return;
    }
    if (industrial(type))
        return industryIo(api, level, type, be, c, net);
    if (usesGas(type))
        return gasIo(api, level, type, be, c, net);
    Slot in = readSlot(c, SLOT_IN);
    if (!isGenerator(type)) {
        Upgrades *up = upgradesOf(be, false);
        const PullFilter filter = filterOf(up);
        Op op;
        unsigned missing = 0;
        if (in.item && filter.n && (type == M_INFUSE ? recipeFor(type,in) >= 0 : opFor(type,c,in,tank,op)))
            topUp(api, level, c, SLOT_IN, in, filter, missing);
        if (!in.item && filter.n)   // empty, a filter: the first filter item the network has and we can use
            for (int k = 0; k < filter.n; k++) {
                Slot want = {filter.item[k], filter.aux[k], 1};
                if ((missing & (1u << k)) || !canPull(type, up, filter.slot[k], want))
                    continue;
                int got = pullFiltered(api, level, filter, k, pullLimit(want.item), missing);
                if (got > 0) {
                    addToSlot(c, SLOT_IN, want.item, want.aux, got);
                    break;
                }
            }

        if (type == M_INFUSE && tank && filter.n)
            pullInfusion(api,level,be,c,filter,*tank);
        refillBuffer(be, net, 1, up);
        return;
    }
    // Heat Generator: keep fuel in the second slot, burn it (and lava) into the network
    Slot fuel = readSlot(c, SLOT_SECOND);
    Upgrades *up = upgradesOf(be, false);
    const PullFilter genFilter = filterOf(up);
    if (type == M_BIO) {   // Bio-Generator: Bio Fuel only
        void *bio = ourItem(BIO_FUEL);
        if (bio && fuel.count < 16 && (!fuel.item || plainBioFuel(fuel)) && passes(genFilter, bio, 0)) {
            int got = api->extract(level, BIO_FUEL, 0, 16 - fuel.count);
            if (got > 0)
                addToSlot(c, SLOT_SECOND, bio, 0, got);
        }
    } else if (!fuel.tagged && fuel.count < 8)
        for (const Fuel &f : FUELS)
            if (itemById(f.id) && (!fuel.item || (fuel.item == itemById(f.id) && fuel.aux == f.aux)) &&
                passes(genFilter, itemById(f.id), f.aux)) {
                int got = api->extract(level, f.id, f.aux, 8 - fuel.count);
                if (got > 0) {
                    addToSlot(c, SLOT_SECOND, itemById(f.id), f.aux, got);
                    break;
                }
            }
    int lava = 0;
    for (int d = 0; d < 6 && type == M_GENERATOR; d++) {
        int id = blockIdAt(level, field<int>(be, BE_POS) + DX[d], field<int>(be, BE_POS + 4) + DY[d], field<int>(be, BE_POS + 8) + DZ[d]);
        lava += id == LAVA || id == FLOWING_LAVA;
    }
    int gain = lava * LAVA_JOULES_PER_TICK * IO_DELAY;
    // Lava supplies the grid first. Keep unused fuel ticks for the next
    // exchange, even when the grid has room for less than one fuel tick.
    int rate = genJoulesPerTick(type);
    int roomTicks = (net.maxEnergy() - net.energy - gain) / rate;
    if (roomTicks > 0) {
        if (!fuel.tagged && field<int>(be, BE_BURN) <= 0) {
            fuel = readSlot(c, SLOT_SECOND);
            if (int t = type == M_BIO ? (plainBioFuel(fuel) ? BIO_FUEL_TICKS : 0) : fuelTicks(fuel)) {
                takeFromSlot(c, SLOT_SECOND, 1);
                field<int>(be, BE_BURN) = t;
                field<int>(be, BE_BURN_MAX) = t;
            }
        }
        int b = field<int>(be, BE_BURN), t = b < IO_DELAY ? b : IO_DELAY;
        if (t > roomTicks)
            t = roomTicks;
        if (t > 0) {
            field<int>(be, BE_BURN) = b - t;
            gain += t * rate;
        }
    }
    // Display the average J/t accepted by the controller, including lava
    // and partial exchanges. Remaining burn time alone cannot tell us this.
    if (gain > net.maxEnergy() - net.energy) gain = net.maxEnergy() - net.energy;
    net.energy += gain;
    if (up) {
        up->rate = gain / IO_DELAY;
        up->source = lava > 0;
    }
    field<int>(be, BE_COOK) = net.energyGauge();
    field<int>(be, BE_COOK_MAX) = 1000;
}

// Only dissolve a material when an actual powered job needs more of it.
static void fillTank(void *c, Tank &tank)
{
    Slot s2 = readSlot(c, SLOT_SECOND);
    const InfuseSource *src = infuseSource(s2.item, s2.aux);
    if (!src || tank.type != src->type || tank.amount + src->amount > INFUSE_MAX)
        return;
    takeFromSlot(c, SLOT_SECOND, 1);
    tank.amount += src->amount;
}

// every tick: work on the input with the buffer's energy (or the second slot's fuel)
// A power-only branch may charge buffers, but must never call storage. A
// dedicated item line can fill inputs and export output without providing RF.
static int noTransfer(void *, int, int, int) { return 0; }
static void routedIo(const PipezStorageApi *api, void *level, int type, void *be, void *c,
                     NetEnergy &net, Tank *tank, Upgrades &up, int channels)
{
    up.channels = channels;
    if (usesGas(type) && (channels & (PIPE_GAS | PIPE_RF)) != (PIPE_GAS | PIPE_RF)) {
        return pauseGas(level,be,type,up,net,channels & PIPE_RF ? NO_GAS : NO_RF);
    }
    up.status = IDLE;
    if (isGenerator(type) && !(channels & PIPE_RF)) {
        up.rate = 0;
        up.source = false;
        field<int>(be, BE_COOK) = 0;
        return;
    }
    PipezStorageApi isolated = {};
    if (!(channels & PIPE_ITEMS) || (channels & (PIPE_NO_PULL | PIPE_NO_PUSH))) {
        const bool exporting = (channels & PIPE_ITEMS) && !(channels & PIPE_NO_PUSH);
        isolated.insert = exporting ? api->insert : noTransfer;
        isolated.count = exporting ? api->count : nullptr;
        isolated.extract = (channels & PIPE_ITEMS) && !(channels & PIPE_NO_PULL) ? api->extract : noTransfer;
        api = &isolated;
    }
    NetEnergy disconnected = {};
    bool connected = (channels & PIPE_RF) || type == M_FLUID_TANK || type == M_CHEM_TANK;
    networkIo(api, level, type, be, c, connected ? net : disconnected, tank);
}

// a factory: each lane (extra LANE_IN + i -> LANE_OUT + i) works like the base machine, with its own progress;
// every working lane uses the machine's energy per tick
static bool laneOp(int base, void *c, int index, const Slot &in, Op &op)
{
    int r = in.item ? recipeFor(base, in) : -1;
    if (r >= 0) {
        op = {r, recOut[r], RECIPES[r].outAux, RECIPES[r].outCount, 0, 0};
        return true;
    }
    return base == M_SMELT && in.item && furnaceResult(c, op, index);
}
static bool factorySortTick(Upgrades &up)
{
    up.sortTick = (unsigned(up.sortTick) + 1u) & 7u;
    return !up.sortTick;
}
static void processFactory(int type, void *be)
{
    Upgrades *up = upgradesOf(be, true);
    void *c = extrasOf(up);
    if (!c)
        return;
    int base = baseOf(type), lanes = lanesOf(type), opTicks = opTicksOf(up), buf = field<int>(be, BE_BURN);
    int best = 0, working = 0;
    WorkStatus pause = NEED_INPUT;
    if (factorySortTick(*up))
        spreadLanes(c, lanes);
    for (int i = 0; i < lanes; i++) {
        Slot in = readExtraSlot(c, LANE_IN + i);
        // Report the actual reason a loaded factory is paused. A full
        // output is more useful to flag than another lane's bad input.
        Op op;
        if (!in.item || in.tagged || !laneOp(base, c, LANE_IN + i, in, op)) {
            if (in.item && pause == NEED_INPUT) pause = BAD_INPUT;
            up->lane[i] = 0;
            continue;
        }
        if (!roomFor(readExtraSlot(c, LANE_OUT + i), op.out, op.outAux, op.outCount)) {
            pause = BLOCKED;
            up->lane[i] = 0;
            continue;
        }
        float use = usageOf(up) + up->debt;
        int whole = (int)use;
        if (whole > buf) {
            pause = NO_POWER;
            break;   // no energy for this lane (and the next): they wait
        }
        up->debt = use - whole;
        buf -= whole;
        working++;
        if (++up->lane[i] >= opTicks) {
            up->lane[i] = 0;
            takeFromSlot(c, LANE_IN + i, 1);
            addToSlot(c, LANE_OUT + i, op.out, op.outAux, op.outCount);
#ifdef WORKSHOP_RECORD_OUTPUT
            WORKSHOP_RECORD_OUTPUT(type, op.out, op.outAux, op.outCount);
#endif
        }
        if (up->lane[i] > best)
            best = up->lane[i];
    }
    up->status = working ? RUNNING : pause;
    up->idleFactory = up->status == NEED_INPUT;
    up->working = working;
    field<int>(be, BE_BURN) = buf;
    field<int>(be, BE_COOK) = best;   // single-arrow fallback for older screens
    field<int>(be, BE_COOK_MAX) = opTicks;
}
static void tickFactory(int type, void *be, Upgrades &up, bool exchange)
{
    // Normal edits wake the owner. Also recheck opened screens and every
    // exchange, including offline factories and changes without callbacks.
    if (up.idleFactory && !exchange && be != openBe) {
        factorySortTick(up);
        return;
    }
    processFactory(type, be);
}
// Return the reason for a pause from this tick's actual recipe check.
// The menu must not repeat the furnace lookup or infer activity from a
// partially completed job, which keeps its progress while out of power.
static WorkStatus process(int type, void *be, void *c, Tank *tank)
{
    Upgrades *up = upgradesOf(be, false);
    int opTicks = opTicksOf(up);
    Slot in = readSlot(c, SLOT_IN);
    Op op;
    bool have = opFor(type, c, in, tank, op);
    bool valid = have && in.count >= 1;
    bool can = valid && roomFor(readSlot(c, SLOT_OUT), op.out, op.outAux, op.outCount);
    bool blocked = valid && !can;
    int buf = field<int>(be, BE_BURN);
    if (can && op.inf) {
        chooseInfusion(be, *tank, op.inf);
        if (tank->amount < op.infAmount && buf > 0)
            fillTank(c, *tank);
        can = tank->amount >= op.infAmount;
    }
    field<int>(be, BE_COOK_MAX) = opTicks;
    if (!can) {
        field<int>(be, BE_COOK) = 0;
        if (blocked) return BLOCKED;
        if (!in.item) return NEED_INPUT;
        return valid && !buf ? NO_POWER : BAD_INPUT;
    }
    float use = usageOf(up) + (up ? up->debt : 0.0f);
    int whole = (int)use;
    // A speed upgrade can need several buffer ticks at once. Carry the
    // remainder across refuelling so a partial tick cannot stall the job.
    if ((buf <= 0 || whole > buf) && type != M_INFUSE) {
        Slot fuel = readSlot(c, SLOT_SECOND);
        if (int t = fuel.tagged ? 0 : fuelTicks(fuel)) {
            takeFromSlot(c, SLOT_SECOND, 1);
            buf = (buf > 0 ? buf : 0) + t;
            field<int>(be, BE_BURN_MAX) = buf;
        }
    }
    if (buf <= 0 || whole > buf)
        return NO_POWER;
    if (up)
        up->debt = use - whole;
    field<int>(be, BE_BURN) = buf - whole;
    int done = field<int>(be, BE_COOK) + 1;
    if (done < opTicks) {
        field<int>(be, BE_COOK) = done;
        return RUNNING;
    }
    field<int>(be, BE_COOK) = 0;
    takeFromSlot(c, SLOT_IN, 1);
    if (op.inf)
        tank->amount -= op.infAmount;
    addToSlot(c, SLOT_OUT, op.out, op.outAux, op.outCount);
#ifdef WORKSHOP_RECORD_OUTPUT
    WORKSHOP_RECORD_OUTPUT(type, op.out, op.outAux, op.outCount);
#endif
    return RUNNING;
}
