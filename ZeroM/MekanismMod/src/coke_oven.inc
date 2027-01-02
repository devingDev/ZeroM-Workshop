// The big Coke Oven, see common/include/coke_oven.h. The bricks are data 6 to 8 of our ore block, the mouth is
// data 1 to 4 of the workshop block and a machine of type M_OVEN like the small one, only slower.
namespace cokeOven {
static const int SLOT_LIGHT = 3, SLOT_ANIMATE = 61, SLOT_DROP_AUX = 74, SLOT_SILK = 103, SLOT_CLONE = 120, SLOT_ICONS = 130, WARM_LIGHT = 13;
static const uint32_t FN_CHUNK_SOURCE = 0x81279536, FN_ADD_PARTICLE = 0x8126BC10, SMOKE = 0x81DD14A0, FLAME = 0x81DD14E4;
static void *sprites[coke::TILES], **bricks, *claySlots[SLOT_FACE_TEXTURE + 1];     // bricks: the ore block's own table

static int codeOf(void *state) { return state ? wsids::localState(field<int>(state,8)) : 0; }
static int codeAt(void *level, int x, int y, int z) { return codeOf(stateAt(level,x,y,z)); }
static void put(void *level, int x, int y, int z, int code)
{
    BlockPos p = {x,y,z};
    if (void *state = stateById(code >> 4,code & 15)) gameFn<void (*)(void *, const BlockPos *, void *)>(FN_SET_BLOCK_AND_UPDATE)(level,&p,state);
}
static bool loaded(void *level, const coke::Spot &m)
{
    void *source = gameFn<void *(*)(void *)>(FN_CHUNK_SOURCE)(level);
    const int cx = m.x - coke::EAST[m.face], cz = m.z - coke::SOUTH[m.face];
    for (int i = 0; source && i < 4; ++i)
        if (!vslot<bool (*)(void *, int, int)>(source,9)(source,(cx + (i & 1 ? 1 : -1)) >> 4,(cz + (i & 2 ? 1 : -1)) >> 4)) return false;
    return source != nullptr;
}
// The mouth of the oven this block is a part of.
static bool find(void *level, int x, int y, int z, coke::Spot &m)
{
    return coke::find([&](int a, int b, int c) { return codeAt(level,a,b,c); },x,y,z,m);
}
static void loosen(void *level, const coke::Spot &m)         // its parts are plain bricks again
{
    coke::cube(m,[&](int x, int y, int z) {
        if (coke::part(codeAt(level,x,y,z))) put(level,x,y,z,coke::BRICK);
        return true;
    });
}
static void build(void *level, const coke::Spot &m)
{
    // The mouth comes first. Pipes look again with every part that changes, and by then it is there to be found.
    put(level,m.x,m.y,m.z,coke::mouth(m.face));
    const BlockPos at = {m.x,m.y,m.z};
    if (!ensureBlockEntity(level,&at,stateAt(level,m.x,m.y,m.z))) return put(level,m.x,m.y,m.z,coke::BRICK);
    coke::cube(m,[&](int x, int y, int z) { put(level,x,y,z,coke::PART); return true; });
    checkWorkshop(level,M_OVEN);
    LOG("coke oven at %d %d %d facing %d",m.x,m.y,m.z,m.face);
}
// A mouth whose oven lost a brick turns back into one and drops what it holds. Not in the middle of its own tick.
static struct { void *level; coke::Spot at; } broken;
static void crumble(void *)
{
    const auto b = broken;
    broken.level = nullptr;
    if (!b.level || (b.level != levelOfDim(0) && b.level != levelOfDim(-1) && b.level != levelOfDim(1)) ||
        codeAt(b.level,b.at.x,b.at.y,b.at.z) != coke::mouth(b.at.face)) return;
    loosen(b.level,b.at);
    put(b.level,b.at.x,b.at.y,b.at.z,coke::BRICK);
    LOG("coke oven at %d %d %d fell apart",b.at.x,b.at.y,b.at.z);
}
// Every exchange of a mouth. false: its oven is not whole.
static bool keep(void *level, int x, int y, int z, int face)
{
    const coke::Spot m = {x,y,z,face};
    if (!loaded(level,m) || coke::whole([&](int a, int b, int c) { return codeAt(level,a,b,c); },m)) return true;
    if (!broken.level) {
        broken = {level,m};
        zm->runOnServerTick(crumble,nullptr);
    }
    return false;
}
static void glow(void *level, int x, int y, int z, bool on)
{
    const int want = on ? coke::GLOW : coke::PART, now = codeAt(level,x,y - 1,z);
    if (coke::part(now) && now != want) put(level,x,y - 1,z,want);
}
// A machine was removed: the rest of its oven must not look like one.
static void removed(void *level, const BlockPos *pos, int code)
{
    const coke::Spot m = {pos->x,pos->y,pos->z,coke::facing(code)};
    if (m.face && loaded(level,m) && codeAt(level,m.x,m.y,m.z) != code) loosen(level,m);
}

} // namespace cokeOven
#include "reactor_shell.inc"
#include "foundry.inc"
namespace cokeOven {
static void *asBrick(void *state) { return coke::part(codeOf(state)) || coke::facing(codeOf(state)) ? stateById(ORE_BLOCK_ID,V_OVEN_BRICK) : fission::part(codeOf(state)) ? stateById(ORE_BLOCK_ID,V_CASING) : foundry::part(codeOf(state)) ? stateById(ORE_BLOCK_ID,V_MELT_BRICK) : state; }
static bool use(void *self, void *level, const BlockPos *pos, void *state, void **player, int hand, void *dir, float hx, float hy, float hz, bool soundOnly)
{
    coke::Spot m;
    if (!soundOnly && level && pos && fission::part(codeOf(state))) return reactorShell::use(self,level,pos,player,hand,dir,hx,hy,hz);
    if (!soundOnly && level && pos && foundry::part(codeOf(state))) return foundryBlock::usePart(self,level,pos,player,hand,dir,hx,hy,hz);
    if (soundOnly || !level || !pos || !coke::part(codeOf(state)) || !find(level,pos->x,pos->y,pos->z,m)) return false;
    const BlockPos at = {m.x,m.y,m.z};
    return machineUse(self,level,&at,stateAt(level,m.x,m.y,m.z),player,hand,dir,hx,hy,hz,false);
}
static bool finishBrick(void *level, void *player, int x, int y, int z)
{
    if (!level || !player || isClient(level) || !persistence::ready || codeAt(level,x,y,z) != coke::BRICK) return false;
    void *way = vslot<void *(*)(void *)>(player,196)(player);
    coke::Spot m;
    if (!coke::plan([&](int a, int b, int c) { return codeAt(level,a,b,c); },x,y,z,way ? field<int>(way,8) : 2,m) || !loaded(level,m))
        return false;
    build(level,m);
    return coke::part(codeAt(level,m.x,m.y - 1,m.z));
}
static void placedBy(void *self, void *level, const BlockPos *pos, void *state, void *const *placer, void *item)
{
    reinterpret_cast<void (*)(void *, void *, const BlockPos *, void *, void *const *, void *)>(originalPlacedBy)(self,level,pos,state,placer,item);
    if (codeOf(state) == coke::BRICK && pos && placer)
        finishBrick(level,*placer,pos->x,pos->y,pos->z);
}
static int dropAux(void *, void *state) { const int code = codeOf(state); return coke::part(code) ? int(V_OVEN_BRICK) : fission::part(code) ? int(V_CASING) : foundry::part(code) ? int(V_MELT_BRICK) : code & 15; }
static void silk(SharedPtr *out, void *, void *state)
{
    reinterpret_cast<void (*)(SharedPtr *, void *, void *)>(claySlots[SLOT_SILK])(out,coke::facing(codeOf(state)) ? oreBlock : blockOfState(state),asBrick(state));
}
static void clone(SharedPtr *out, void *self, void *level, const BlockPos *pos, void *state)
{
    reinterpret_cast<void (*)(SharedPtr *, void *, void *, const BlockPos *, void *)>(claySlots[SLOT_CLONE])(out,coke::facing(codeOf(state)) ? oreBlock : self,level,pos,asBrick(state));
}
static int light(void *self, void *state)
{
    return codeOf(state) == fission::GLOW ? reactorShell::WINDOW_LIGHT : foundry::lit(codeOf(state)) ? int(foundryBlock::WARM) : codeOf(state) == coke::GLOW ? WARM_LIGHT : reinterpret_cast<int (*)(void *, void *)>(claySlots[SLOT_LIGHT])(self,state);
}
// Client. Smoke from the vent, and sparks in front of the fire.
static void animate(void *, void *state, void *level, const BlockPos *pos, void *)
{
    static unsigned seed = 1;
    if (codeOf(state) == fission::GLOW && level && pos) return reactorShell::animate(level,pos);
    if (foundry::lit(codeOf(state)) && level && pos) return foundryBlock::animate(level,pos);
    if (codeOf(state) != coke::GLOW || !level || !pos) return;
    const int face = coke::facing(codeAt(level,pos->x,pos->y + 1,pos->z));
    if (!face) return;
    auto random = [] { seed = seed * 1103515245u + 12345u; return double(seed >> 16 & 1023) / 1023 - .5; };
    auto add = gameFn<void (*)(void *, void *, int, int, double, double, double, double, double, double, int, int)>(FN_ADD_PARTICLE);
    void *smoke = *static_cast<void **>(gameData(SMOKE)), *flame = *static_cast<void **>(gameData(FLAME));
    const double ex = coke::EAST[face], sz = coke::SOUTH[face], x = pos->x + .5, z = pos->z + .5;
    if (smoke) for (int i = 0; i < 2; ++i) add(level,smoke,0,0,x - ex + .3 * random(),pos->y + 3.05,z - sz + .3 * random(),0,.04,0,0,0);
    if (flame) {
        const double side = .5 * random();
        add(level,flame,0,0,x + .56 * ex + side * sz,pos->y + .35 + .3 * random(),z + .56 * sz + side * ex,0,0,0,0,0);
    }
}

// Pictures. The section builder asks from its own thread, its Region answers for blocks two away as well.
static void icons(void *self, void *registry)
{
    reinterpret_cast<void (*)(void *, void *)>(claySlots[SLOT_ICONS])(self,registry);
    for (int i = 0; i < coke::PLAIN; ++i) {
        char16_t name[] = u"zerom_oven_00";
        name[11] = char16_t(u'0' + i / 10);
        name[12] = char16_t(u'0' + i % 10);
        GameString text(name);
        sprites[i] = vslot<void *(*)(void *, GameWString *)>(registry,2)(registry,&text.s);
    }
    reactorShell::icons(registry);
    foundryBlock::icons(registry);
}
static void *plain() { return oreBlock ? field<void *>(oreBlock,0x8C + 4 * V_OVEN_BRICK) : nullptr; }
static int faceIndex(void *face)
{
    void **sides = static_cast<void **>(gameData(0x81DBDDC8));
    for (int i = 0; i < 6; ++i) if (sides[i] == face) return i;
    return -1;
}
// nullptr: not a part of an oven
static void *picture(void *source, const BlockPos *pos, void *face, int code)
{
    coke::Spot m = {0,0,0,coke::facing(code)};
    const int side = faceIndex(face);
    if (!m.face && !coke::part(code)) return nullptr;
    if (!source || !pos) return m.face && side == m.face ? sprites[coke::FRONT] : plain();
    auto read = [&](int x, int y, int z) {
        const BlockPos p = {x,y,z};
        return unsigned(y) > 255 ? 0 : codeOf(vslot<void *(*)(void *, const BlockPos *)>(source,7)(source,&p));
    };
    if (m.face) m = {pos->x,pos->y,pos->z,m.face};
    else if (!coke::find(read,pos->x,pos->y,pos->z,m)) return plain();
    if (side < 0) return plain();
    const int tile = coke::tile(m,pos->x,pos->y,pos->z,side,side == m.face && read(m.x,m.y - 1,m.z) == coke::GLOW);
    return tile == coke::PLAIN ? plain() : sprites[tile];
}
static void *texture(void *self, void *face, void *state)
{
    if (coke::part(codeOf(state))) return plain();
    if (fission::part(codeOf(state))) return reactorShell::plain();
    if (foundry::part(codeOf(state))) return foundryBlock::plain();
    return reinterpret_cast<void *(*)(void *, void *, void *)>(originalTexture)(self,face,state);
}
static void *worldTexture(void *self, void *source, const BlockPos *pos, void *face, void *state)
{
    const int code = codeOf(state);
    void *own = fission::part(code) ? reactorShell::picture(source,pos,faceIndex(face),code) : foundry::part(code) ? foundryBlock::picture(source,pos,faceIndex(face),code) : picture(source,pos,face,code);
    return own ? own : reinterpret_cast<void *(*)(void *, void *, void *)>(originalTexture)(self,face,state);
}

// The ore block was made without a table of its own until this oven.
static void **table(void **clay)
{
    for (int i = 0; i <= SLOT_FACE_TEXTURE; ++i) claySlots[i] = clay[i];
    return bricks = copyVtable(clay,BLOCK_VTABLE_SLOTS);
}
static const struct { int slot; void *ours; } SLOTS[] = {
    {SLOT_LIGHT,reinterpret_cast<void *>(light)}, {SLOT_ANIMATE,reinterpret_cast<void *>(animate)}, {SLOT_USE,reinterpret_cast<void *>(use)},
    {SLOT_DROP_AUX,reinterpret_cast<void *>(dropAux)}, {SLOT_SILK,reinterpret_cast<void *>(silk)}, {SLOT_PLACED_BY,reinterpret_cast<void *>(placedBy)},
    {SLOT_CLONE,reinterpret_cast<void *>(clone)}, {SLOT_ICONS,reinterpret_cast<void *>(icons)}, {SLOT_WORLD_TEXTURE,reinterpret_cast<void *>(worldTexture)},
    {SLOT_FACE_TEXTURE,reinterpret_cast<void *>(texture)}
};
static void install(void **clay)
{
    reactorShell::install();
    for (int i = 0; i <= SLOT_FACE_TEXTURE; ++i) claySlots[i] = clay[i];
    if (!bricks && oreBlock && *static_cast<void ***>(oreBlock) != clay) bricks = *static_cast<void ***>(oreBlock);     // from before a reload
    if (!bricks) return;
    for (const auto &s : SLOTS) bricks[s.slot] = s.ours;
    machineVtable[SLOT_SILK] = reinterpret_cast<void *>(silk);
    machineVtable[SLOT_CLONE] = reinterpret_cast<void *>(clone);
}
static void restore()
{
    if (!bricks) return;
    for (const auto &s : SLOTS) bricks[s.slot] = claySlots[s.slot];
    machineVtable[SLOT_SILK] = claySlots[SLOT_SILK];
    machineVtable[SLOT_CLONE] = claySlots[SLOT_CLONE];
}
} // namespace cokeOven
