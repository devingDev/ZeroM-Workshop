// The Fission Reactor as one machine, see common/include/reactor_shell.h. Its casings are data 2 of the ore block, data 9
// is a part of a whole shell and 10 a window over burning fuel. Included by coke_oven.inc, which owns the block's table.
namespace reactorShell {
using cokeOven::codeAt; using cokeOven::codeOf; using cokeOven::put;
static const uint32_t STEAM = 0x81DD14F0;       // the cloud particle
static const int WINDOW_LIGHT = 15;
static void *sprites[fission::TILES];

static bool find(void *level, int x, int y, int z, coke::Spot &m)
{
    return fission::find([&](int a, int b, int c) { return codeAt(level,a,b,c); },x,y,z,m);
}
static bool loaded(void *level, int x, int z)   // everything a shell around x, z can reach
{
    void *source = gameFn<void *(*)(void *)>(cokeOven::FN_CHUNK_SOURCE)(level);
    for (int i = 0; source && i < 4; ++i)
        if (!vslot<bool (*)(void *, int, int)>(source,9)(source,(x + (i & 1 ? 4 : -4)) >> 4,(z + (i & 2 ? 4 : -4)) >> 4)) return false;
    return source != nullptr;
}
// Two reactors may share a wall. Does a whole one other than x, y, z need this cell?
template<class Read> static bool shared(Read read, int x, int y, int z, int a, int b, int c)
{
    return fission::cores(read,a,b,c,[&](int cx, int cy, int cz) {
        if (cx == x && cy == y && cz == z) return false;
        const coke::Spot other = {cx,cy,cz,fission::whole(read,cx,cy,cz)};
        return other.face && fission::covers(other,a,b,c);
    });
}
static void loosen(void *level, int x, int y, int z)        // its parts are plain casings again
{
    auto read = [&](int a, int b, int c) { return codeAt(level,a,b,c); };
    for (int face = 2; face < 6; ++face)
        fission::box({x,y,z,face},[&](int a, int b, int c) {
            if (fission::part(read(a,b,c)) && !shared(read,x,y,z,a,b,c)) put(level,a,b,c,fission::CASING);
            return true;
        });
}
// Every exchange of a reactor block. Shells from before Workshop 91 change here as well.
static void keep(void *level, int x, int y, int z, const Upgrades &u)
{
    auto read = [&](int a, int b, int c) { return codeAt(level,a,b,c); };
    if (!loaded(level,x,z)) return;
    const coke::Spot m = {x,y,z,fission::whole(read,x,y,z)};
    if (!m.face) return loosen(level,x,y,z);
    const bool hot = u.work > 0 || u.status == RUNNING;
    fission::box(m,[&](int a, int b, int c) {
        const int now = read(a,b,c), want = hot && fission::window(m,a,b,c) ? fission::GLOW : fission::PART;
        if (!fission::wall(now) || now == want || (now == fission::GLOW && shared(read,x,y,z,a,b,c))) return true;
        put(level,a,b,c,want);
        return true;
    });
}
static bool use(void *self, void *level, const BlockPos *pos, void **player, int hand, void *dir, float hx, float hy, float hz)
{
    coke::Spot m;
    if (!find(level,pos->x,pos->y,pos->z,m)) return false;
    const BlockPos at = {m.x,m.y,m.z};
    return machineUse(self,level,&at,stateAt(level,m.x,m.y,m.z),player,hand,dir,hx,hy,hz,false);
}
static void animate(void *level, const BlockPos *pos)       // client: steam from the roof
{
    coke::Spot m;
    if (!find(level,pos->x,pos->y,pos->z,m) || pos->y != m.y + 2) return;
    static unsigned seed = 1;
    auto random = [] { seed = seed * 1103515245u + 12345u; return double(seed >> 16 & 1023) / 1023 - .5; };
    void *steam = *static_cast<void **>(gameData(STEAM));
    if (steam) for (int i = 0; i < 4; ++i)
        gameFn<void (*)(void *, void *, int, int, double, double, double, double, double, double, int, int)>(cokeOven::FN_ADD_PARTICLE)(
            level,steam,0,0,pos->x + .5 + .7 * random(),pos->y + 1.05,pos->z + .5 + .7 * random(),0,.05,0,0,0);
}
// The game drops the light it looked up for a particle, so steam came out black (see ExtrasMod/src/spawn_check.inc).
static const uint32_t CLOUD_RENDER = 0x8181D95E;    // PlayerCloudParticle::render(buffer, camera, six floats)
static const int BUFFER_LIGHT = 0x14, FULL_LIGHT = 0xF000F0;
static void *cloudRef;
static void renderCloud(void *cloud, void *buffer, void *camera, float a, float b, float c, float d, float e, float f)
{
    if (!buffer) return ZEROM_NEXT(renderCloud,cloudRef,cloud,buffer,camera,a,b,c,d,e,f);
    const int before = field<int>(buffer,BUFFER_LIGHT);
    field<int>(buffer,BUFFER_LIGHT) = FULL_LIGHT;
    ZEROM_NEXT(renderCloud,cloudRef,cloud,buffer,camera,a,b,c,d,e,f);
    field<int>(buffer,BUFFER_LIGHT) = before;
}
static void install()
{
    if (!cloudRef) cloudRef = zm->hookGameFunction(CLOUD_RENDER,reinterpret_cast<const void *>(renderCloud));
}
static void icons(void *registry)
{
    for (int i = 0; i < fission::TILES; ++i) {
        char16_t name[] = u"zerom_core_00";
        name[11] = char16_t(u'0' + i / 10);
        name[12] = char16_t(u'0' + i % 10);
        GameString text(name);
        sprites[i] = vslot<void *(*)(void *, GameWString *)>(registry,2)(registry,&text.s);
    }
}
static void *plain() { return oreBlock ? field<void *>(oreBlock,0x8C + 4 * V_CASING) : nullptr; }
// nullptr: not a part of a whole reactor
static void *picture(void *source, const BlockPos *pos, int side, int code)
{
    if (code != fission::CORE && !fission::part(code)) return nullptr;
    if (!source || !pos) return code == fission::CORE ? nullptr : plain();
    auto read = [&](int x, int y, int z) {
        const BlockPos p = {x,y,z};
        return unsigned(y) > 255 ? 0 : codeOf(vslot<void *(*)(void *, const BlockPos *)>(source,7)(source,&p));
    };
    coke::Spot m = {pos->x,pos->y,pos->z,0};
    if (code == fission::CORE) {
        if (!(m.face = fission::facing(read,m.x,m.y,m.z))) return nullptr;
    } else if (!fission::find(read,pos->x,pos->y,pos->z,m)) return plain();
    if (side < 1) return plain();
    int x, y, z;
    fission::signal(m,side,x,y,z);
    const int tile = fission::tile(m,pos->x,pos->y,pos->z,side,read(x,y,z) == fission::GLOW);
    return tile < 0 ? plain() : sprites[tile];
}
} // namespace reactorShell
