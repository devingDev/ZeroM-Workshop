#include "local_supply.h"
namespace drill { static bool works(int dim, int x, int z); }
namespace supply {
// Addresses returned by Pipez are hints. Recheck the actual block and
// its current face settings and hold a reference until the exchange ends.
// Never cache a block entity or a game pointer across server ticks.
struct Access {
    Exchange tx;
    SharedPtr pins[1+2*PIPE_BANK_SIZE];
    int count;

    void attach(void *level, const BlockPos &pos, const PipePort &p, int channel,
                uint32_t now, bool visiting, bool toDrill=false)
    {
        BlockPos at = {pos.x+p.dx,p.y,pos.z+p.dz};
        int type = typeOfState(stateAt(level,at.x,at.y,at.z));
        if (toDrill ? type != M_DRILL || !drill::works(dimOf(level),at.x,at.z) : channel == PIPE_RF ? !isCube(type) :
            type != (channel == PIPE_GAS ? M_CHEM_TANK : M_FLUID_TANK)) return;
        SharedPtr be = blockEntityAt(level,&at);
        Upgrades *u = be.ptr ? bindMachine(be.ptr,level,type) : nullptr;
        bool retain = false;
        if (u && accepts(p,*u,channel)) {
            if (toDrill) {
                retain = tx.useDrill(*u);
            } else if (channel == PIPE_RF) {
                int *radio = type == M_ULT_CUBE ? wirelessBalance(level,be.ptr) : nullptr;
                retain = tx.useCube(type,*u,radio);
            } else if (auto *link = persistence::records->tanks.ensure(*u)) {
                if (channel == PIPE_GAS) {
                    retain = tx.gas.add(*u);
                    if (retain && !tx.requests) tx.requests = &link->requests;
                } else retain = tx.fluid.add(*u);
                if (retain && !visiting) {
                    link->direct = true;
                    link->directUntil = now + 2*IO_DELAY;
                }
            }
        }
        if (retain) pins[count++] = be;
        else release(be);
    }

    struct Cube { SharedPtr be; Upgrades *u; int *stored, capacity; };
    static Cube cubeAt(void *level, const BlockPos &pos, const PipePort &p)      // release its be
    {
        Cube c = {};
        BlockPos at = {pos.x+p.dx,p.y,pos.z+p.dz};
        const int type = typeOfState(stateAt(level,at.x,at.y,at.z));
        if (!isCube(type)) return c;
        c.be = blockEntityAt(level,&at);
        Upgrades *u = c.be.ptr ? bindMachine(c.be.ptr,level,type) : nullptr;
        if (!u || !accepts(p,*u,PIPE_RF)) return c;
        int *radio = type == M_ULT_CUBE ? wirelessBalance(level,c.be.ptr) : nullptr;
        c.u = u;
        c.stored = radio ? radio : &u->work;
        c.capacity = cubeCapacity(type);
        return c;
    }
    // Generators fill the emptiest cube of their line, everything else takes from the fullest. -1: no cube there.
    static int cubeFor(void *level, const BlockPos &pos, const PipePorts &ports, bool filling)
    {
        int best = -1, stored = 0, capacity = 1;
        for (int i=0; i<PIPE_POWER_PORTS && ports.power[i].faces; ++i) {
            Cube c = cubeAt(level,pos,ports.power[i]);
            if (c.u) {
                const int64_t here = int64_t(*c.stored)*capacity, there = int64_t(stored)*c.capacity;
                if (best < 0 || (filling ? here < there : here > there)) { best = i; stored = *c.stored; capacity = c.capacity; }
            }
            release(c.be);
        }
        return best;
    }
    // A cube's own turn: it evens out with every cube on its line. True if anything moved.
    static bool evenOut(void *level, const BlockPos &pos, int type, Upgrades &u, int *radio, const PipePorts &ports)
    {
        int &own = radio ? *radio : u.work;
        const int cap = cubeCapacity(type);
        bool moved = false;
        for (int i=0; i<PIPE_POWER_PORTS && ports.power[i].faces; ++i) {
            Cube c = cubeAt(level,pos,ports.power[i]);
            if (c.u && c.stored != &own) {
                int packets = evening(own,cap,*c.stored,c.capacity,16 << (type - M_CUBE));
                const int room = c.capacity - *c.stored - (c.u->cubeRemainder != 0), back = cap - own - (u.cubeRemainder != 0);
                if (packets > room) packets = room;
                if (packets < -back) packets = -back;
                if (packets) { own -= packets; *c.stored += packets; machineChanged(c.be.ptr); moved = true; }
            }
            release(c.be);
        }
        return moved;
    }

    NetEnergy *open(void *level, const BlockPos &pos, int type, NetEnergy *grid, int channels,
                    const PipePorts &ports, uint32_t now, bool visiting=false)
    {
        const int missing = wanted(type) & ~channels;
        if (missing & PIPE_RF) {
            const int best = cubeFor(level,pos,ports,feeds(type));
            if (best >= 0) attach(level,pos,ports.power[best],PIPE_RF,now,visiting);
            int rows = 0;
            while (rows < PIPE_POWER_PORTS && ports.power[rows].faces) ++rows;
            if (feeds(type))
                for (int i=0; i<rows && !tx.cube; ++i)       // two drills take turns
                    attach(level,pos,ports.power[(i+now/IO_DELAY)%rows],PIPE_RF,now,visiting,true);
        }
        if (missing & PIPE_GAS)
            for (const auto &p : ports.gas) {
                if (!p.faces) break;
                attach(level,pos,p,PIPE_GAS,now,visiting);
            }
        if ((missing & PIPE_FLUID) && !(channels & PIPE_WATER_SOURCE))
            for (const auto &p : ports.fluid) {
                if (!p.faces) break;
                attach(level,pos,p,PIPE_FLUID,now,visiting);
            }
        return tx.start(grid,channels);
    }
    void close(bool commit) {
        if (commit) tx.finish();
        for (int i=0; i<count; ++i) {
            if (commit) machineChanged(pins[i].ptr);
            release(pins[i]);
        }
        count = 0;
    }
};
}
