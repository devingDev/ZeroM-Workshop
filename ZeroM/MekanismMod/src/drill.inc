// The Space Drill, one more variant of the workshop block without a screen: look at it to see how it does, use it to take the finds.
// Chests, hoppers and shulker boxes against it are filled first.
// Saved in the numbers every block entity of ours has: work (progress), reserve.water/hydrogen/oxygen (game time of the last
// turn), reserve.ethylene (power of the panels against it at that time), and the finds in the extra container.
// Not saved: working and cubeRemainder (energy from generators, see supply::Exchange), tank.amount (joules for the time away), cropPause.
#include "drill.h"
namespace drill {
static const uint32_t CONTAINER_AT = 0x812464B8;                // HopperBlockEntity::getContainerAt, a double chest is one
static const int CODE = ZM_BLOCK_WORKSHOP << 4 | V_DRILL, PLAYER_BAG = 0x60C, SIDE[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
static bool isAt(void *level, int x, int y, int z)
{
    void *st = stateAt(level,x,y,z);
    return st && wsids::localState(field<int>(st,8)) == CODE;
}
static int drillsAt(void *level, int x, int y, int z)            // around a panel
{
    int n = 0;
    for (auto &s : SIDE) n += isAt(level,x + s[0],y,z + s[1]);
    return n;
}
static int powerAt(void *level, int x, int y, int z)             // a panel between two drills gives each a half
{
    int joules = 0;
    for (auto &s : SIDE) {
        const int px = x + s[0], pz = z + s[1];
        void *st = stateAt(level,px,y,pz);
        const int code = st ? wsids::localState(field<int>(st,8)) : 0;
        if (!solar::is(code) || !solar::open(level,px,y,pz)) continue;
        solar::Say why;
        const int drills = drillsAt(level,px,y,pz);
        joules += solar::output(solar::tierOf(code & 15),1,px,pz,6000,false,why) / (drills ? drills : 1);
    }
    joules /= 10;
    return joules > FULL_SPEED ? int(FULL_SPEED) : joules;
}
static int stock(const Upgrades &u)
{
    int n = 0;
    if (u.extra) for (int i = 0; i < SLOTS; ++i) n += readExtraSlot(u.extra,i).count;
    return n;
}
static int speed(const Upgrades &u) { const int p = u.rate / JOULES; return p < 1 ? 1 : p > FULL_SPEED ? int(FULL_SPEED) : p; }
static int say(const Upgrades &u, char *out, int size)
{
    const int n = stock(u);
    switch (u.status) {
    case DRILLING:
        if (n) sceClibSnprintf(out,size,"Drilling %d%%, %d inside",speed(u),n);
        else sceClibSnprintf(out,size,"Drilling %d%%",speed(u));
        return STATUS_GOOD;
    case NO_PANEL:
        if (n) sceClibSnprintf(out,size,"No power, %d inside",n);
        else sceClibSnprintf(out,size,"Needs a panel, cube or RF pipe");
        return STATUS_WAIT;
    case WRONG_PLACE: sceClibSnprintf(out,size,"Take it to the Moon or Mars"); return STATUS_INFO;
    case STORE_FULL: sceClibSnprintf(out,size,"Full, %d inside",n); return STATUS_WAIT;
    }
    return STATUS_NONE;
}
static int pour(void *from, void *to, int room)                 // whole kinds first, then free slots. Says how many went over
{
    int took = 0;
    for (int i = 0; i < SLOTS; ++i) {
        const Slot item = readExtraSlot(from,i);
        if (!item.item) continue;
        int rest = item.count;
        const int most = maxStackOf(item.item);
        for (int pass = 0; pass < 2; ++pass)
            for (int k = 0; k < room && rest; ++k) {
                const Slot there = readSlot(to,k);
                if (pass ? there.item != nullptr : there.item != item.item || there.aux != item.aux || there.tagged || there.count >= most) continue;
                const int n = rest < most - there.count ? rest : most - there.count;
                addToSlot(to,k,item.item,item.aux,n);
                rest -= n;
            }
        if (item.count > rest) takeFromSlot(from,i,item.count - rest);
        took += item.count - rest;
    }
    return took;
}
static int empty(void *level, int x, int y, int z, const Upgrades &u)      // into the chests against it
{
    static const signed char D[6][3] = {{0,-1,0},{0,1,0},{1,0,0},{-1,0,0},{0,0,1},{0,0,-1}};
    int moved = 0;
    if (!stock(u)) return 0;
    for (auto &d : D) {
        const int cx = x + d[0], cy = y + d[1], cz = z + d[2];
        if (cy < 0 || cy > 255 || !isChest(blockIdAt(level,cx,cy,cz))) continue;
        SharedPtr chest = {nullptr,nullptr,{0,0}};
        gameFn<void (*)(SharedPtr *, void *, double, double, double)>(CONTAINER_AT)(&chest,level,cx + 0.5,cy + 0.5,cz + 0.5);
        if (chest.ptr) moved += pour(u.extra,chest.ptr,vslot<int (*)(void *)>(chest.ptr,C_GET_SIZE)(chest.ptr));
        release(chest);
    }
    return moved;
}
static bool fill(Upgrades &u, bool mars, int &left)
{
    Store store = {};
    int before[SLOTS];
    for (int i = 0; i < SLOTS; ++i) {
        const Slot s = readExtraSlot(u.extra,i);
        store.pile[i] = {s.item ? itemIdOf(s.item) : 0,before[i] = s.count};
    }
    const bool all = collect(store,mars,left,farmRandom);
    for (int i = 0; i < SLOTS; ++i) {
        const int more = store.pile[i].count - before[i];
        void *item = more > 0 ? anyItem(store.pile[i].id) : nullptr;
        if (item) addToSlot(u.extra,i,item,0,more);
    }
    return all;
}
static int draw(void *level, int x, int y, int z, Upgrades &u, int want, int64_t now)     // joules from generators, a cube or a controller
{
    if (want <= 0) return 0;
    int stored = u.working * PACKET_J + u.cubeRemainder;
    int got = take(stored,0,want);
    u.working = stored / PACKET_J;
    u.cubeRemainder = stored % PACKET_J;
    if (got == want) return got;
    useWorld(level);
    int channels = 0;
    PipePorts ports = {};
    supply::Access access = {};
    NetEnergy *grid = connect(storage(),level,x,y,z,&u,&channels,&ports);
    NetEnergy *net = access.open(level,{x,y,z},M_DRILL,grid,channels,ports,uint32_t(now));
    // The last quarter of a controller stays for the other machines.
    if (net && (access.tx.channels() & PIPE_RF)) got += take(net->energy,access.tx.direct & PIPE_RF ? 0 : NET_CAPACITY / 4,want - got);
    access.close(true);
    return got;
}
static void tick(void *be, void *level)
{
    const int x = field<int>(be,BE_POS), y = field<int>(be,BE_POS + 4), z = field<int>(be,BE_POS + 8);
    const int64_t now = gameTime(level);
    if ((now + x * 7 + z * 13 + y) % IO_DELAY) return;
    Upgrades *u = bindMachine(be,level,M_DRILL);
    if (!u) return;
    if (!works(dimOf(level),x,z)) { u->status = WRONG_PLACE; return; }
    Reserve &r = u->reserve;
    const int64_t last = joined({r.water,r.hydrogen,r.oxygen});
    // The power of the last turn counts for the time since then: the panels beside may not be there yet right after coming back.
    const int64_t gone = last > 0 && last <= now ? now - last : 0;
    const bool waiting = u->work >= FIND;                         // full since the last turn: it needs no power
    int n = due(u->work,r.ethylene,gone);
    bool full = false;
    const int normal = (FULL_SPEED - r.ethylene) * JOULES * IO_DELAY;
    if (gone > AWAY) u->tank.amount = limited(gone * normal / IO_DELAY);
    const int got = waiting ? 0 : draw(level,x,y,z,*u,normal + u->tank.amount,now);
    if (!waiting) settle(u->tank.amount,u->cropPause,got,normal);
    n += drilled(u->work,got);
    if (gone > AWAY) LOG("drill at %d %d %d: away for %d ticks, %d finds",x,y,z,int(gone),n);
    if (n && !extrasOf(u)) return;
    const bool look = ++u->channels >= solar::RECHECK || !r.ethylene || gone > AWAY;       // not saved, so a new place is looked at in its first second
    if (n) {
        // Fill the drill, hand it on to the chests, fill it again: a long time away can fill them all.
        int left = n;
        while (!fill(*u,beyond::placeAt(x,z) == beyond::MARS,left) && empty(level,x,y,z,*u)) {}
        if (left) u->work = FIND;
        else empty(level,x,y,z,*u);
        full = left > 0;
    } else if (look && u->extra) empty(level,x,y,z,*u);
    const Clock c = split(now);
    r.water = c.low;
    r.hydrogen = c.middle;
    r.oxygen = c.high;
    if (look) {
        u->channels = 0;
        r.ethylene = powerAt(level,x,y,z);
    }
    u->status = full ? STORE_FULL : r.ethylene || got || waiting ? DRILLING : NO_PANEL;
    u->rate = r.ethylene * JOULES + got / IO_DELAY;
    machineChanged(be);
    sounds::run(level,M_DRILL,x,y,z,*u);
}
static void use(void *level, const BlockPos *pos, void *player)
{
    SharedPtr be = blockEntityAt(level,pos);
    Upgrades *u = be.ptr ? bindMachine(be.ptr,level,M_DRILL) : nullptr;
    void *inv = field<void *>(player,PLAYER_BAG), *bag = u ? u->extra : nullptr;
    int took = 0, left = 0;
    if (bag && inv) {
        took = pour(bag,inv,36);
        left = stock(*u);
        vslot<void (*)(void *)>(bag,C_SET_CHANGED)(bag);
        machineChanged(be.ptr);
    }
    if (u && u->status == STORE_FULL && took) u->status = DRILLING;
    char line[96];
    if (left) sceClibSnprintf(line,sizeof line,"You took %d. %d more in the drill, your bag is full.",took,left);
    else if (took) sceClibSnprintf(line,sizeof line,"You took %d finds out of the drill.",took);
    else if (!u || say(*u,line,sizeof line) == STATUS_NONE || u->status == DRILLING) sceClibSnprintf(line,sizeof line,"Nothing yet. It keeps drilling while you are away.");
    release(be);
    tell(player,line);
}
}
