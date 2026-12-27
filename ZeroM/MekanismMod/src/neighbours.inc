#include "neighbours.h"
namespace neighbours {
static void hand(void *level, int x, int y, int z, int type, void *c, const Upgrades &u, int channels)
{
    if (isFactory(type) || stored(channels)) return;
    Slot out = readSlot(c,SLOT_OUT);
    if (!menuInputs::plain(out)) return;
    const bool fuel = out.item == ourItem(BIO_FUEL);
    for (int d = 0; d < 6 && out.count > 0; ++d) {
        if (!mayGive(type,u.sides[d],fuel)) continue;
        const BlockPos at = {x + DX[d],y + DY[d],z + DZ[d]};
        const int to = typeOfState(stateAt(level,at.x,at.y,at.z));
        if (to < 0 || to >= NUM_MACHINES) continue;
        SharedPtr be = blockEntityAt(level,&at);
        Upgrades *other = be.ptr ? bindMachine(be.ptr,level,to) : nullptr;
        if (other && mayTake(type,to,other->sides[d ^ 1],u.sides[d])) {
            void *target = containerOf(be.ptr);
            for (int slot = SLOT_IN; slot <= SLOT_SECOND && out.count > 0; ++slot) {
                if (!menuInputs::automated(to,slot,out,[&]() { return false; })) continue;
                const Slot there = readSlot(target,slot);
                if (there.item && (there.item != out.item || there.aux != out.aux || there.tagged)) continue;
                const int n = amount(out.count,there.item ? there.count : 0,maxStackOf(out.item));
                if (n < 1) continue;
                addToSlot(target,slot,out.item,out.aux,n);
                takeFromSlot(c,SLOT_OUT,n);
                out.count -= n;
                machineChanged(be.ptr);
                break;
            }
        }
        release(be);
    }
}
}
