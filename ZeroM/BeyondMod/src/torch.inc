// The Big Torch: a light that keeps monsters from appearing in the 9 x 9 chunks around it. Spawner blocks, animals and
// monsters that walk in are not touched. Rules and list: common/include/big_torch.h.
#include "../../common/include/big_torch.h"
namespace beyond { namespace torch {
static const uint32_t CAN_SPAWN = 0x8183F114;    // ServerLevel::canSpawnMobAt(category, kind, pos), asked by NaturalMobSpawner::tick for each try
static const uint32_t CHUNK_SOURCE = 0x81279536, SMOKE = 0x81DD14A0, FLAME = 0x81DD14E4;
enum { LIGHT_SLOT = 3, ANIMATE_SLOT = 61, HAS_CHUNK = 9, CATEGORY_FRIENDLY = 0x14, BRIGHT = 15 };
static void *spawnRef;
static int stopped;
static bigTorch::Table *table(void *level, int *dim)
{
    static bigTorch::Service open;
    if (!open && zm->getService) open = reinterpret_cast<bigTorch::Service>(zm->getService(BIG_TORCH_SERVICE));
    return open && level && !client(level) ? open(level,dim) : nullptr;
}
static bool loaded(void *level, int x, int z)
{
    void *source = gameFn<void *(*)(void *)>(CHUNK_SOURCE)(level);
    return source && method<bool (*)(void *, int, int)>(source,HAS_CHUNK)(source,x >> 4,z >> 4);
}
static bool standsAt(void *level, const bigTorch::Torch &t) { return !loaded(level,t.x,t.z) || blockAt(level,t.x,t.y,t.z) == tall(TORCH); }
static bool canSpawn(void *level, void *category, void *kind, const Pos *pos)
{
    int dim;
    if (level && category && pos && !field<uint8_t>(category,CATEGORY_FRIENDLY)) if (bigTorch::Table *t = table(level,&dim))
        for (int i = t->count ? t->guard(dim,pos->x,pos->z) : -1; i >= 0; i = t->guard(dim,pos->x,pos->z,i)) {
            if (standsAt(level,t->list[i])) { ++stopped; return false; }
            t->drop(i);                          // broken since, however that happened
        }
    return ZEROM_NEXT(canSpawn,spawnRef,level,category,kind,pos);
}
static bool list(void *level, const Pos &p)
{
    int dim;
    bigTorch::Table *t = table(level,&dim);
    if (!t) return false;
    if (t->count >= bigTorch::LIMIT) for (int i = t->count; i--;) if (t->list[i].dim == dim && !standsAt(level,t->list[i])) t->drop(i);
    return t->add(dim,p.x,p.y,p.z);
}
static void placed(void *self, void *level, const Pos *pos, void *state)
{
    reinterpret_cast<void (*)(void *, void *, const Pos *, void *)>((static_cast<void **>(gameText(CLAY_TABLE)) + 2)[ON_PLACE])(self,level,pos,state);
    if (level && pos && state && keyOf(state) == tall(TORCH) && !client(level)) list(level,*pos);
}
static void use(void *player, void *level, const Pos &p)
{
    char text[96];
    if (list(level,p)) sceClibSnprintf(text,sizeof text,"No monsters appear within %d chunks of this torch.",bigTorch::REACH);
    else sceClibSnprintf(text,sizeof text,"%d Big Torches are the most a world can have.",bigTorch::LIMIT);
    tell(player,text);
    LOG("torch: %d monsters kept away so far",stopped);
}
static int light(void *self, void *state)
{
    if (state && keyOf(state) == tall(TORCH)) return BRIGHT;
    return reinterpret_cast<int (*)(void *, void *)>((static_cast<void **>(gameText(CLAY_TABLE)) + 2)[LIGHT_SLOT])(self,state);
}
static void animate(void *, void *state, void *level, const Pos *pos, void *)
{
    if (!state || keyOf(state) != tall(TORCH) || !level || !pos) return;
    static unsigned seed = 1;
    auto random = [] { seed = seed * 1103515245u + 12345u; return double(seed >> 16 & 1023) / 1023 - .5; };
    auto add = gameFn<void (*)(void *, void *, int, int, double, double, double, double, double, double, int, int)>(ADD_PARTICLE);
    static const uint32_t KINDS_OF[] = {FLAME,SMOKE};
    for (uint32_t kind : KINDS_OF) if (void *type = *static_cast<void **>(gameData(kind)))
        add(level,type,0,0,pos->x + .5 + .3 * random(),pos->y + 1.05 + .1 * random(),pos->z + .5 + .3 * random(),0,.01,0,0,0);
}
static void block()
{
    shapedTable[LIGHT_SLOT] = reinterpret_cast<void *>(light);
    shapedTable[ANIMATE_SLOT] = reinterpret_cast<void *>(animate);
    shapedTable[ON_PLACE] = reinterpret_cast<void *>(placed);
}
static void install()
{
    spawnRef = zm->hookGameFunction(CAN_SPAWN,reinterpret_cast<const void *>(canSpawn));
    if (!spawnRef) LOG("the Big Torch cannot keep monsters away");
}
} } // namespace beyond::torch
