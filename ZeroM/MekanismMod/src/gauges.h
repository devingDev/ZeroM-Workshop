#pragma once

// Each row shows one actual reservoir. Source water is renewable. A local
// bucket and a pipe are alternate supplies with different capacities.
namespace gauges {
enum Supply { OFFLINE, SOURCE, LOCAL, NETWORK, TANK, INFUSION, CUBE, DIRECT };

// The 32 px arrow is scaled to 20 px. A paused job retains its partial
// progress, and an upgrade can reduce the duration below saved work.
static int lanePixels(int ticks, int duration)
{
    if (ticks <= 0 || duration <= 0) return 0;
    if (ticks >= duration) return 20;
    int px = ticks * 20 / duration;
    return px ? px : 1;
}

struct Reading {
    int amount, capacity;
    Supply supply;
    const char *unit() const { return supply == CUBE ? "kFE" : supply == INFUSION ? "pts" : "mB"; }

    // One pixel is the frame. Reserve the extremes for completely empty
    // and full, so even a 20 mB oxygen job is visible on the 100 px tube.
    int pixels() const
    {
        if (supply == SOURCE) return 100;
        if (supply == OFFLINE || amount <= 0 || capacity <= 0) return 0;
        if (amount >= capacity) return 100;
        int n = (int)(((int64_t)amount * 100 + capacity / 2) / capacity);
        return n < 3 ? 3 : n > 97 ? 97 : n;
    }
    bool operator==(const Reading &r) const
    {
        return amount == r.amount && capacity == r.capacity && supply == r.supply;
    }
};

static const char *name(char k)
{
    switch (k) {
    case 'H': return "Hydrogen";
    case 'O': return "Oxygen";
    case 'E': return "Ethylene";
    case 'W': return "Water";
    case 'C': return "Carbon";
    case 'R': return "Redstone";
    case 'D': return "Diamond";
    case 'P': return "Stored";
    default: return "";
    }
}

// The native hover bubble is cached separately from the movie. Never put a
// second copy of the live quantity there. Explain what the supply is for.
static const char *usage(int type, char k)
{
    switch (type) {
    case M_INFUSE:
        if (k == 'C') return "10 points per iron step.";
        if (k == 'R') return "Iron uses 10. Osmium uses 20.";
        return "20 points per reinforced alloy.";
    case M_SEPARATOR:
        if (k == 'W') return "Splits water into both gases.";
        if (k == 'H') return "Feeds reactions and injection.";
        return "Feeds the Purification Chamber.";
    case M_GAS:
        return k == 'E' ? "Burns first at 400 FE per mB." : "Spare fuel at 8 FE per mB.";
    case M_REACTOR: return "1 bucket cools one fuel cycle.";
    case M_PURIFY: return "Uses 20 mB per operation.";
    case M_INJECT: return "Uses 40 mB per operation.";
    case M_DISSOLVE: return k == 'H' ? "Uses 80 mB per ore." : "Uses 40 mB per ore.";
    case M_WASH: return "Uses 100 mB per operation.";
    case M_CLOCHE: return "Uses 100 mB per harvest.";
    case M_PRC:
        return k == 'E' ? "Makes 100 mB per Substrate." : "Uses 100 mB per Substrate.";
    case M_FLUID_TANK: return "One bucket holds 1,000 mB.";
    case M_CHEM_TANK: return "Each gas has its own reserve.";
    case M_ULT_CUBE: return "Link a flight unit on top.";
    case M_CUBE: case M_ADV_CUBE: case M_ELITE_CUBE: return "Use a flight unit to charge it.";
    default: return nullptr;
    }
}

struct Levels {
    int routes, localWater, pipeWater, hydrogen, oxygen, ethylene;
    int localStore, tankH2, tankO2, tankEthylene;
    int reserves[NUM_INF];
    int direct, waterCapacity, gasCapacity;

    Reading read(int type, char k) const
    {
        if (k == 'C' || k == 'R' || k == 'D')
            return {reserves[k == 'C' ? INF_CARBON : k == 'R' ? INF_REDSTONE : INF_DIAMOND],
                    INFUSE_MAX, INFUSION};
        if (type == M_FLUID_TANK)
            return {localStore, RESERVE_CAP, TANK};
        if (isCube(type))
            return {localStore, cubeCapacity(type), CUBE};
        if (type == M_CHEM_TANK)
            return {k == 'H' ? tankH2 : k == 'O' ? tankO2 : tankEthylene, RESERVE_CAP, TANK};
        if (k == 'W') {
            if (localWater < 0 || (routes & PIPE_WATER_SOURCE)) return {0, 0, SOURCE};
            bool bucket = type == M_SEPARATOR || type == M_REACTOR;
            if (bucket && (localWater || !(routes & PIPE_FLUID)))
                return {localWater, WATER_CAPACITY, LOCAL};
            if (routes & PIPE_FLUID)
                return {pipeWater, waterCapacity ? waterCapacity : GAS_CAPACITY,
                        direct & PIPE_FLUID ? DIRECT : NETWORK};
        } else if (routes & PIPE_GAS) {
            return {k == 'H' ? hydrogen : k == 'O' ? oxygen : ethylene,
                    gasCapacity ? gasCapacity : GAS_CAPACITY, direct & PIPE_GAS ? DIRECT : NETWORK};
        }
        return {0, 0, OFFLINE};
    }
};
}
