// Solar panels: five variants of the workshop block. A block entity of ours without a screen, so no table of the machines grows.
#include "drill.h"
namespace drill { static int drillsAt(void *level, int x, int y, int z); }
namespace solar {
static const uint32_t RENDER = 0x8171E954, RENDER_BOX = 0x816E49EE;
enum { SHAPE = 46, SOLID = 56, NEIGHBOR_LIGHT = 0x3C, DATA_RAINING = 45, DATA_TIME = 14 };
static void *renderRef, *originalShape, *originalSolid;
static_assert(V_SOLAR == 8 && V_STAR == 9 && V_SOLAR2 == 11 && V_SOLAR3 == 12 && V_SOLAR4 == 13, "tierOf in solar.h");
static bool is(int code) { return code >> 4 == ZM_BLOCK_WORKSHOP && tierOf(code & 15) >= 0; }
static bool shaped(int code) { return is(code) || code == (ZM_BLOCK_WORKSHOP << 4 | V_DRILL); }     // not a full cube
static int say(void *level, int x, int y, int z, const Upgrades &u, char *out, int size)
{
    static const char *const words[] = {nullptr,"Power storage full","Sleeps until morning","Needs open sky above","No sun shines here","Connect it to power storage"};
    if (u.rate > 0) {
        char n[16];
        fmtThousands(n,toFE(u.rate));
        sceClibSnprintf(out,size,"Making %s FE/t",n);
        return STATUS_GOOD;
    }
    if (u.status <= MAKING || u.status > NO_WIRE) return STATUS_NONE;
    sceClibSnprintf(out,size,"%s",words[u.status]);
    return u.status == COVERED || u.status == NO_WIRE ? STATUS_WAIT : STATUS_INFO;
}
static bool open(void *level, int x, int y, int z)
{
    for (int up = y + 1; up < 256; ++up) if (!clear(blockIdAt(level,x,up,z))) return false;
    return true;
}
static void tick(void *be, void *level, int type)
{
    const int x = field<int>(be,BE_POS), y = field<int>(be,BE_POS + 4), z = field<int>(be,BE_POS + 8);
    const int64_t now = gameTime(level);
    if ((now + x * 7 + z * 13 + y) % IO_DELAY) return;
    Upgrades *u = bindMachine(be,level,type);
    if (!u) return;
    if (u->working == UNKNOWN || (now / IO_DELAY + x + z) % RECHECK == 0) u->working = open(level,x,y,z) ? OPEN : ROOF;
    void *data = field<void *>(level,LEVEL_DATA);
    const int dim = dimOf(level);
    Say why = COVERED;
    int made = 0;
    void *state = stateAt(level,x,y,z);
    const int tier = state && is(wsids::localState(field<int>(state,8))) ? tierOf(field<int>(state,8) & 15) : -1;
    if (u->working == OPEN && data && tier >= 0)
        made = output(tier,dim,x,z,int(daylight::dayTime(data) % 24000),dim == 0 && vslot<bool (*)(void *)>(data,DATA_RAINING)(data),why);
    // On the Moon and Mars it also made power while nobody was there. A drill on the same line uses it up, see drill::settle.
    Reserve &r = u->reserve;
    const int64_t last = drill::joined({r.water,r.hydrogen,r.oxygen}), gone = last > 0 && last <= now ? now - last : 0;
    const drill::Clock c = drill::split(now);
    r.water = c.low;
    r.hydrogen = c.middle;
    r.oxygen = c.high;
    int &saved = u->tank.amount;
    if (gone > drill::AWAY && drill::works(dim,x,z)) saved = drill::limited(gone * made);
    u->rate = 0;
    if (made > 0 && drill::works(dim,x,z) && drill::drillsAt(level,x,y,z)) { u->rate = made; saved = 0; }     // all of it goes into the drill, the time away too
    else if (made > 0) {
        useWorld(level);
        int channels = 0;
        PipePorts ports = {};
        supply::Access access = {};
        NetEnergy *grid = connect(storage(),level,x,y,z,u,&channels,&ports);
        NetEnergy *net = access.open(level,{x,y,z},type,grid,channels,ports,uint32_t(now));
        if (net && (access.tx.channels() & PIPE_RF)) {
            const int normal = made * IO_DELAY, room = net->maxEnergy() - net->energy, gain = normal < room ? normal : room;
            const int more = saved < (room - gain) / 2 ? saved : (room - gain) / 2;     // half, so other panels get their turn
            drill::settle(saved,u->cropPause,gain + more,normal);
            if (gain > 0) { net->energy += gain + more; u->rate = gain / IO_DELAY; }
            else why = FULL;
        } else {
            why = NO_WIRE;
            drill::settle(saved,u->cropPause,0,1);
        }
        access.close(true);
    }
    u->status = why;
}
// The blaster of the Beyond mod: `want` packets of 1,000 FE from the controller beside the player, else from the wireless cube.
static int charge(void *player, int want)
{
    void *level = player ? field<void *>(player,0xFC) : nullptr;
    if (!level || want <= 0 || isClient(level) || !persistence::ready) return 0;
    useWorld(level);
    int got = 0, at[3];
    const PipezStorageApi *api = storage();
    auto floorOf = [](double v) { const int i = int(v); return v < i ? i - 1 : i; };
    if (api && api->version >= 6 && api->craftStock &&
        api->craftStock(level,floorOf(field<double>(player,0x118)),floorOf(field<double>(player,0x120)),floorOf(field<double>(player,0x128)),at,nullptr,0))
        if (NetEnergy *net = netAt(dimOf(level),at[0],at[1],at[2],false)) {
            got = net->energy / PACKET_J;
            if (got > want) got = want;
            net->energy -= got * PACKET_J;
        }
    if (persistence::active && got < want) {
        auto &cube = persistence::active->wireless;
        if (cube.paired && cube.stored > 0) {
            const int more = cube.stored < want - got ? cube.stored : want - got;
            cube.stored -= more;
            got += more;
        }
    }
    return got;
}

// ---- its shape: a pole and the panel ----
struct Bounds { double x0, y0, z0, x1, y1, z1; };
static const Bounds HULL = {0,0,0,1,TOP / 16.0,1}, WHOLE = {0,0,0,1,1,1};
static const void *shape(void *self, void *state, void *level, const BlockPos *pos)
{
    if (state && shaped(wsids::localState(field<int>(state,8)))) return is(wsids::localState(field<int>(state,8))) ? &HULL : &WHOLE;
    return reinterpret_cast<const void *(*)(void *, void *, void *, const BlockPos *)>(originalShape)(self,state,level,pos);
}
static bool solid(void *self, void *state)
{
    if (state && shaped(wsids::localState(field<int>(state,8)))) return false;
    return reinterpret_cast<bool (*)(void *, void *)>(originalSolid)(self,state);
}
static bool render(void *r, void *state, const BlockPos *pos, void *actual, void *entity)
{
    if (!state || !shaped(wsids::localState(field<int>(state,8))) || !field<void *>(r,4) || field<bool>(r,0x2C)) return ZEROM_NEXT(render,renderRef,r,state,pos,actual,entity);
    struct Box { float v[6]; };                                  // x, y, z, each from and to
    static const Box PANEL_PARTS[] = {{{.375f,.625f,0,STAND_HEIGHT / 16.0f,.375f,.625f}},{{0,1,STAND_HEIGHT / 16.0f,TOP / 16.0f,0,1}}};
    static const float LEG = 2 / 16.0f, HEAD = 9 / 16.0f;        // the drill: a head on four legs, the bit in the middle
    static const Box DRILL_PARTS[] = {{{0,1,HEAD,1,0,1}},{{0,LEG,0,HEAD,0,LEG}},{{1 - LEG,1,0,HEAD,0,LEG}},{{0,LEG,0,HEAD,1 - LEG,1}},{{1 - LEG,1,0,HEAD,1 - LEG,1}},
                                      {{.3125f,.6875f,.25f,HEAD,.3125f,.6875f}},{{.4375f,.5625f,0,.25f,.4375f,.5625f}}};
    const bool panel = is(wsids::localState(field<int>(state,8)));
    const Box *parts = panel ? PANEL_PARTS : DRILL_PARTS;
    const int count = panel ? int(sizeof PANEL_PARTS / sizeof(Box)) : int(sizeof DRILL_PARTS / sizeof(Box));
    Box &now = field<Box>(r,0x14);
    const Box saved = now;
    const bool outside = field<bool>(r,0x2D), all = field<bool>(r,0x11);
    field<bool>(r,0x11) = field<bool>(r,0x2D) = true;
    bool any = false;
    for (int i = 0; i < count; ++i) { now = parts[i]; any |= gameFn<bool (*)(void *, void *, const BlockPos *)>(RENDER_BOX)(r,state,pos); }
    now = saved;
    field<bool>(r,0x11) = all;
    field<bool>(r,0x2D) = outside;
    return any;
}
static void install(void **clay)
{
    if (!machineVtable || !workshop) return;
    originalShape = clay[SHAPE];
    originalSolid = clay[SOLID];
    machineVtable[SHAPE] = reinterpret_cast<void *>(shape);
    machineVtable[SOLID] = reinterpret_cast<void *>(solid);
    field<bool>(workshop,NEIGHBOR_LIGHT) = true;                 // as slabs have it, or the panel would be black
    if (!renderRef) renderRef = zm->hookGameFunction(RENDER,reinterpret_cast<const void *>(render));
}
static void restore()
{
    if (!machineVtable || !originalShape) return;
    machineVtable[SHAPE] = originalShape;
    machineVtable[SOLID] = originalSolid;
}
}
