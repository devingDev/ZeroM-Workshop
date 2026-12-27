#pragma once
// One server exchange can use RF, gas, water and item storage on different
// lines. Authorize each line independently. Controllers keep their old
// priority. A machine or tank never becomes a through connection.
namespace supply {
static int wanted(int type)
{
    if (type == M_OVEN || type == M_BARREL || isCube(type) ||
        type == M_CHEM_TANK || type == M_FLUID_TANK) return 0;
    int result = PIPE_RF;
    if (usesGas(type) || type == M_PURIFY || type == M_INJECT || type == M_DISSOLVE || type == M_PRC)
        result |= PIPE_GAS;
    if (type == M_SEPARATOR || type == M_PRC || type == M_WASH || type == M_REACTOR || type == M_CLOCHE)
        result |= PIPE_FLUID;
    return result;
}

// What makes power may also fill the small store of a Space Drill. Nothing takes power out of it.
static bool feeds(int type) { return isGenerator(type) || type == M_REACTOR || type == M_SOLAR || type == M_STAR; }
static const int DRILL_STORE = 40;                               // packets. More than a reactor makes in one exchange

static bool accepts(const PipePort &p, const Upgrades &u, int channel)
{
    int role = channel == PIPE_GAS ? FACE_GAS : channel == PIPE_FLUID ? FACE_FLUID : FACE_RF;
    for (int d=0; d<6; ++d)
        if ((p.faces & (1u<<d)) && (u.sides[d] == FACE_AUTO || u.sides[d] == role))
            return true;
    return false;
}

struct Bank {
    Upgrades *members[PIPE_BANK_SIZE];
    int count;

    bool add(Upgrades &u) {
        if (count >= PIPE_BANK_SIZE) return false;
        for (int i=0; i<count; ++i) if (members[i] == &u) return false;
        members[count++] = &u;
        return true;
    }
    typedef int Reserve::*Material;
    int total(Material field) const {
        int amount = 0;
        for (int i=0; i<count; ++i) amount += members[i]->reserve.*field;
        return amount;
    }
    // Apply just the difference. A read or idle exchange never rearranges
    // existing contents, even if a different outlet sees the tanks in reverse.
    void settle(Material field, int amount) {
        int delta = amount - total(field);
        for (int i=0; delta && i<count; ++i) {
            int &store = members[i]->reserve.*field;
            int move = delta > RESERVE_CAP-store ? RESERVE_CAP-store :
                       delta < -store ? -store : delta;
            store += move;
            delta -= move;
        }
    }
};

// Cubes on one line, or side by side, even out: what moves from the first to the second (below 0: back), in packets.
static int evening(int a, int capA, int b, int capB, int limit)
{
    if (a < 0 || b < 0 || a > capA || b > capB) return 0;
    const int move = int((int64_t(a) * capB - int64_t(b) * capA) / (capA + capB));       // towards the same share of each, never past it
    return move > limit ? limit : move < -limit ? -limit : move;
}

struct Exchange {
    Bank fluid, gas;
    Upgrades *cube;
    int *charge;
    int capacity;
    GasDemand *requests;
    NetEnergy local;
    NetEnergy *controller;
    int routed, direct;
    bool drill;

    bool useCube(int type, Upgrades &u, int *wireless) {
        if (cube || !isCube(type)) return false;
        int *stored = wireless ? wireless : &u.work;
        if (*stored<0 || *stored>cubeCapacity(type) || unsigned(u.cubeRemainder)>=PACKET_J ||
            (*stored==cubeCapacity(type) && u.cubeRemainder)) return false;
        cube = &u;
        charge = stored;
        capacity = cubeCapacity(type)*PACKET_J;
        return true;
    }

    bool useDrill(Upgrades &u) {
        if (cube || u.working<0 || u.working>DRILL_STORE || unsigned(u.cubeRemainder)>=PACKET_J) return false;
        cube = &u;
        charge = &u.working;
        capacity = DRILL_STORE*PACKET_J;
        return drill = true;
    }

    NetEnergy *start(NetEnergy *grid, int channels) {
        controller = grid;
        routed = grid ? channels : (channels & PIPE_WATER_SOURCE);
        direct = ((cube ? PIPE_RF : 0) | (gas.count ? PIPE_GAS : 0) |
                  (fluid.count ? PIPE_FLUID : 0)) & ~routed;
        if (!direct) return grid;
        local = grid ? *grid : NetEnergy{};
        if (direct & PIPE_RF) {
            local.energy = *charge*PACKET_J + cube->cubeRemainder;
            local.cubeJ = capacity;
        }
        if (direct & PIPE_GAS) {
            local.hydrogen = gas.total(&Reserve::hydrogen);
            local.oxygen = gas.total(&Reserve::oxygen);
            local.ethylene = gas.total(&Reserve::ethylene);
            local.tankMB = gas.count*RESERVE_CAP;
            local.demand = requests ? *requests : GasDemand{};
        }
        if (direct & PIPE_FLUID)
            local.water = fluid.total(&Reserve::water);
        return &local;
    }
    int channels() const { return routed | direct; }
    bool charging() const {
        return (direct & PIPE_RF) && !drill && local.energy > *charge*PACKET_J + cube->cubeRemainder;
    }

    void finish() {
        if (!direct) return; // Normal routes worked on the real controller.
        if (direct & PIPE_RF) {
            *charge = local.energy/PACKET_J;
            cube->cubeRemainder = local.energy%PACKET_J;
        } else if (routed & PIPE_RF) {
            controller->energy = local.energy;
        }
        if (direct & PIPE_GAS) {
            gas.settle(&Reserve::hydrogen,local.hydrogen);
            gas.settle(&Reserve::oxygen,local.oxygen);
            gas.settle(&Reserve::ethylene,local.ethylene);
            if (requests) *requests = local.demand;
        } else if (routed & PIPE_GAS) {
            controller->hydrogen = local.hydrogen;
            controller->oxygen = local.oxygen;
            controller->ethylene = local.ethylene;
            controller->demand = local.demand;
        }
        if (direct & PIPE_FLUID)
            fluid.settle(&Reserve::water,local.water);
        else if (routed & PIPE_FLUID)
            controller->water = local.water;
    }
};
}
