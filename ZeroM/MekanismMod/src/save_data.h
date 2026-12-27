#pragma once
#include "machines.h"
#include "wireless.h"
#include "../../common/include/pipez_api.h"
#include "../../common/include/workshop_marks.h"
#include "../../common/include/waystones.h"
#include "../../common/include/big_torch.h"

namespace persistence {
static const int WORLD_VERSION = 2;
// Only configured pipes take a record. The six low bits select source faces.
static const int PIPE_LIMIT = 128;
struct PipeRule { int dim, x, y, z, mask; };
struct World {
    NetEnergy pools[MAX_NETS];
    WorkshopMarks milestones;
    int pipeCount;
    PipeRule pipes[PIPE_LIMIT];
    flight::Wireless wireless;
    waystone::Table waystones;
    bigTorch::Table torches;
    int death[5];                    // set, dimension, x, y, z: the last death, for the minimap

    NetEnergy *controller(int dim, int x, int y, int z, bool create)
    {
        NetEnergy *free = nullptr, *empty = nullptr;
        for (NetEnergy &n : pools) {
            if (n.used && n.dim == dim && n.x == x && n.y == y && n.z == z) return &n;
            if (!create) continue;
            if (!n.used) {
                if (!free) free = &n;
            } else if (!empty && !free && !n.energy && !n.hydrogen && !n.oxygen &&
                       !n.ethylene && !n.water && !n.demand.pending)
                empty = &n;
        }
        // Empty slots from older saves and demolished bases are reusable.
        // Never steal another controller's charge, fluids or gas request.
        if (!free) free = empty;
        if (!free) return nullptr;
        *free = {true, dim, x, y, z, 0, 0, 0, 0, 0, {}};
        return free;
    }

    void removeController(int dim, int x, int y, int z)
    {
        if (NetEnergy *n = controller(dim,x,y,z,false)) *n = {};
    }

    int rule(int dim,int x,int y,int z,int value)
    {
        for (int i=0; i<pipeCount; ++i) {
            PipeRule &p = pipes[i];
            if (p.x!=x || p.y!=y || p.z!=z || p.dim!=dim) continue;
            if (value == -2) { p = pipes[--pipeCount]; return -1; }
            if (value >= 0 && value <= 63) p.mask = value;
            return p.mask;
        }
        if (value < 0 || value > 63 || pipeCount >= PIPE_LIMIT) return -1;
        pipes[pipeCount++] = {dim,x,y,z,value};
        return value;
    }
};
static_assert(sizeof(PipeRule)==5*sizeof(int),"pipe record size");
static const int OLD_META = 5 + SIDES + MAX_LANES, V2_META = OLD_META + 1, V3_META = V2_META + 4;
static const int MACHINE_VERSION = 4, META = V3_META + NUM_INF - 1;
static const unsigned WIDTH = 9;
struct StateData { int values[META]; };
static StateData encodeMachine(const Upgrades *u)
{
    StateData data = {{MACHINE_VERSION, u->tank.type, u->tank.amount, u->water, (int)(u->debt * 1000000)}};
    for (int i = 0; i < SIDES; ++i)
        data.values[5 + i] = u->sides[i];
    for (int i = 0; i < MAX_LANES; ++i)
        data.values[5 + SIDES + i] = u->lane[i];
    data.values[OLD_META] = u->work;
    data.values[V2_META] = u->reserve.water;
    data.values[V2_META+1] = u->reserve.hydrogen;
    data.values[V2_META+2] = u->reserve.oxygen;
    data.values[V2_META+3] = u->reserve.ethylene;
    for (int i = 0; i < NUM_INF - 1; ++i)
        data.values[V3_META+i] = u->tank.parked[i];
    return data;
}
static void decodeMachine(Upgrades *u, const int *d, unsigned count)
{
    if (!d || !((count == META && d[0] == MACHINE_VERSION) || (count == V3_META && d[0] == 3) ||
                (count == V2_META && d[0] == 2) || (count == OLD_META && d[0] == 1)))
        return;
    u->reserve = {};
    if (count >= V3_META) {
        auto amount = [](int n) { return n >= 0 && n <= RESERVE_CAP ? n : 0; };
        u->reserve = {amount(d[V2_META]),amount(d[V2_META+1]),amount(d[V2_META+2]),amount(d[V2_META+3])};
    }
    u->work = count >= V2_META && d[OLD_META] >= 0 && d[OLD_META] <= 255 * QUARRY_LAYER ? d[OLD_META] : 0;
    u->tank = {};
    if (d[1] > INF_NONE && d[1] < NUM_INF && d[2] >= 0 && d[2] <= INFUSE_MAX)
        u->tank = {d[1], d[2], {}};
    if (count == META)
        for (int i = 0; i < NUM_INF - 1; ++i) {
            int amount = d[V3_META+i];
            // Never credit a second copy of the active material.
            if (i + 1 != u->tank.type && amount > 0 && amount <= INFUSE_MAX)
                u->tank.parked[i] = (uint16_t)amount;
        }
    if (d[3] >= 0 && d[3] <= WATER_CAPACITY)
        u->water = d[3];
    if (d[4] >= 0 && d[4] < 1000000)
        u->debt = d[4] / 1000000.0f;
    for (int i = 0; i < SIDES; ++i)
        u->sides[i] = (unsigned)d[5+i] < FACE_COUNT ? (int8_t)d[5+i] : (int8_t)FACE_AUTO;
    for (int i = 0; i < MAX_LANES; ++i) {
        int p = d[5 + SIDES + i];
        u->lane[i] = p >= 0 && p < OP_TICKS ? p : 0;
    }
}
static unsigned encodeWorld(const World *world, int (&d)[1 + MAX_NETS * WIDTH])
{
    d[0] = WORLD_VERSION;
    unsigned k = 1;
    for (const NetEnergy &n : world->pools) {
        if (!n.used || !(n.energy || n.hydrogen || n.oxygen || n.ethylene || n.water))
            continue;
        d[k++] = n.dim; d[k++] = n.x; d[k++] = n.y; d[k++] = n.z;
        d[k++] = n.energy; d[k++] = n.hydrogen; d[k++] = n.oxygen;
        d[k++] = n.ethylene; d[k++] = n.water;
    }
    return k;
}
static void decodeWorld(World *w, const int *d, unsigned count)
{
    if (!d || !count || (d[0] != 1 && d[0] != WORLD_VERSION)) return;
    unsigned width = d[0] == 1 ? 7 : WIDTH;
    if (count > 1 + MAX_NETS * width || (count - 1) % width) return;
    for (unsigned i = 1; i < count; i += width) {
        const int *p = d + i;
        if (p[0] < -1 || p[0] > 1 || p[4] < 0 || p[4] > NET_CAPACITY ||
            p[5] < 0 || p[5] > GAS_CAPACITY || p[6] < 0 || p[6] > GAS_CAPACITY)
            continue;
        int ethylene = width == WIDTH ? p[7] : 0, water = width == WIDTH ? p[8] : 0;
        if (ethylene < 0 || ethylene > GAS_CAPACITY || water < 0 || water > GAS_CAPACITY) continue;
        w->pools[i / width] = {true, p[0], p[1], p[2], p[3], p[4], p[5], p[6], ethylene, water, {}};
    }
}
} // namespace persistence
