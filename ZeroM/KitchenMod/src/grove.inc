// The four fruit trees: sapling, leaves, blossom and fruit in one block, on trunks of the game's wood. EU 1.84.
#include "orchard.h"

namespace grove {
using namespace zitems;
using crops::Pos; using crops::Shared; using crops::method; using crops::keyOf; using crops::stateOf; using crops::roll;
using stations::blockAt; using stations::drop;
static const uint32_t WILD_LEAF = 0x8134EDB4;           // OldLeafBlock::dropExtraLoot(level, pos, state, chance)
static const uint32_t LEVEL_EVENT = 0x8126950C, PROMPT_HARVEST = 0x11D66E3A, PROMPT_GROW = 0x9F5FDC40, CHUNK_SOURCE = 0x81279536;
static const int LIGHT_BLOCK = 0x30, TICKING = 0x49, SOUND_TYPE = 0x5C, MATERIAL = 0x64, ITEM_IN_HAND = 329, CREATIVE_MODE = 0;
enum { TOOLTIP = 5, MAP_COLOR = 7, VIEW_BLOCKING = 24, FACE = 48, CLIP = 55, NEIGHBOR = 63, DROP_AUX = 74, MAY_PLACE = 81, SILK_ITEM = 103 };
enum { DYE = 351, BONE = 15, UPDATE_ALL = 3 };

static void *block, *leafRef, *sprites[16], **base;
static bool ready;

static void set(void *level, const Pos &p, int key)
{
    if (void *state = stateOf(key)) method<bool (*)(void *, const Pos *, void *, int, bool)>(level,crops::LEVEL_SET_BLOCK)(level,&p,state,UPDATE_ALL,false);
}
static bool loaded(void *level, int x, int z)
{
    void *source = gameFn<void *(*)(void *)>(CHUNK_SOURCE)(level);
    return source && method<bool (*)(void *, int, int)>(source,9)(source,x >> 4,z >> 4);
}
static bool around(void *level, const Pos &p)           // nothing is judged by a part of the world that is not there
{
    return loaded(level,p.x - orchard::SPREAD,p.z - orchard::SPREAD) && loaded(level,p.x + orchard::SPREAD,p.z - orchard::SPREAD) &&
           loaded(level,p.x - orchard::SPREAD,p.z + orchard::SPREAD) && loaded(level,p.x + orchard::SPREAD,p.z + orchard::SPREAD);
}
static bool open(void *level, const Pos &p)             // room for a flower: beside or below
{
    static const signed char SIDES[5][3] = {{0,-1,0},{1,0,0},{-1,0,0},{0,0,1},{0,0,-1}};
    for (const auto &s : SIDES) if (!blockAt(level,p.x + s[0],p.y + s[1],p.z + s[2])) return true;
    return false;
}
static bool grow(void *level, const Pos &p, int kind, void *random)
{
    if (!around(level,p)) { LOG("no tree at %d %d %d: the land around is not there",p.x,p.y,p.z); return false; }
    orchard::Cell cells[orchard::MOST];
    const int n = orchard::build(kind,[random](int k) { return roll(random,k); },cells);
    for (int i = 0; i < n; ++i) {
        const int y = p.y + cells[i].y;
        if (y > 255 || (cells[i].log && !orchard::passes(blockAt(level,p.x,y,p.z) >> 4))) {
            LOG("no tree at %d %d %d: block %d is %d",p.x,p.y,p.z,y,blockAt(level,p.x,y,p.z));
            return false;
        }
    }
    for (int i = 0; i < n; ++i) {
        const Pos at = {p.x + cells[i].x,p.y + cells[i].y,p.z + cells[i].z};
        const int there = blockAt(level,at.x,at.y,at.z), id = there >> 4;
        if (cells[i].log) set(level,at,17 << 4 | fruits::LIST[kind].wood);
        else if (orchard::passes(id) && id != 18 && id != 161 && !fruits::is(there)) set(level,at,fruits::keyOf(kind,fruits::LEAVES));
    }
    LOG("%s tree at %d %d %d, %d blocks",fruits::LIST[kind].name,p.x,p.y,p.z,n);
    return true;
}
static void loot(void *level, const Pos &p, int key, void *random, int fortune)
{
    const int kind = fruits::kindOf(key), stage = fruits::stageOf(key), item = dish::blockItem(fruits::BLOCK);
    if (stage == fruits::FRUIT) drop(level,p,fruits::fruitOf(kind),0,1 + roll(random,2) + (fortune > 0 ? roll(random,fortune + 1) : 0));
    if (stage == fruits::SAPLING || roll(random,orchard::SAPLING_BACK) == 0) drop(level,p,item,kind << 2,1);
}
static void removeWithLoot(void *level, const Pos &p, int key, void *random) { set(level,p,0); loot(level,p,key,random,0); }

static bool loose(void *level, const Pos &p)
{
    return !orchard::held([&](int x, int y, int z) { return blockAt(level,p.x + x,p.y + y,p.z + z) >> 4; });
}
// The game ticks a block about once in 40 to 110 seconds and in clumps. One dead leaf takes the loose ones beside it along.
static void wither(void *level, const Pos &p, void *random)
{
    for (int y = -1; y <= 1; ++y) for (int x = -1; x <= 1; ++x) for (int z = -1; z <= 1; ++z) {
        const Pos at = {p.x + x,p.y + y,p.z + z};
        const int key = blockAt(level,at.x,at.y,at.z);
        if (fruits::is(key) && fruits::stageOf(key) != fruits::SAPLING && loose(level,at)) removeWithLoot(level,at,key,random);
    }
}
static void tick(void *, void *level, const Pos *pos, void *state, void *random)
{
    if (!level || field<bool>(level,crops::LEVEL_CLIENT) || !random) return;
    const int key = keyOf(state), kind = fruits::kindOf(key), stage = fruits::stageOf(key);
    const Pos p = *pos;
    if (stage == fruits::SAPLING) {
        const Pos above = {p.x,p.y + 1,p.z};
        if (gameFn<int (*)(void *, const Pos *)>(crops::RAW_LIGHT)(level,&above) >= orchard::LIGHT && roll(random,orchard::GROW) == 0) grow(level,p,kind,random);
        return;
    }
    if (!around(level,p)) return;
    if (loose(level,p)) { wither(level,p,random); return; }
    if (stage == fruits::LEAVES ? orchard::bears(p.x,p.y,p.z) && roll(random,orchard::BLOOM) == 0 && open(level,p) : stage == fruits::BLOSSOM && roll(random,orchard::SET) == 0)
        set(level,p,key + 1);
}
static void neighborChanged(void *, void *state, void *level, const Pos *pos, void *, const Pos *)
{
    if (!level || field<bool>(level,crops::LEVEL_CLIENT) || fruits::stageOf(keyOf(state)) != fruits::SAPLING) return;
    const Pos p = *pos;
    if (blockAt(level,p.x,p.y,p.z) == keyOf(state) && !orchard::soil(blockAt(level,p.x,p.y - 1,p.z) >> 4))
        removeWithLoot(level,p,keyOf(state),field<void *>(level,crops::LEVEL_RANDOM));
}
static bool mayPlace(void *self, void *level, const Pos *pos)       // only saplings can be placed by hand
{
    return reinterpret_cast<bool (*)(void *, void *, const Pos *)>(base[MAY_PLACE])(self,level,pos) && orchard::soil(blockAt(level,pos->x,pos->y - 1,pos->z) >> 4);
}
static bool boneMeal(void *player, int hand, Shared *held)
{
    *held = {nullptr,nullptr,{0,0}};
    method<void (*)(Shared *, void *, int)>(player,ITEM_IN_HAND)(held,player,hand);
    return held->ptr && field<int>(held->ptr,stations::STACK_COUNT) > 0 && field<void *>(held->ptr,stations::STACK_ITEM) == itemById(DYE) &&
           field<int>(held->ptr,stations::STACK_AUX) == BONE;
}
static bool use(void *, void *level, const Pos *pos, void *state, void **player, int hand, void *, float, float, float, bool test)
{
    if (!level || !player || !*player) return false;
    const int key = keyOf(state), kind = fruits::kindOf(key), stage = fruits::stageOf(key);
    const Pos p = *pos;
    const bool client = test || field<bool>(level,crops::LEVEL_CLIENT);
    if (stage == fruits::FRUIT) {
        if (client) return true;
        void *random = field<void *>(level,crops::LEVEL_RANDOM);
        set(level,p,fruits::keyOf(kind,fruits::LEAVES));
        drop(level,stations::feet(*player),fruits::fruitOf(kind),0,1 + roll(random,2));
        stations::soundAt(level,p,stations::SOUND_POP,0.3f,1.1f);
        return true;
    }
    Shared held;
    const bool feed = boneMeal(*player,hand,&held) && (stage == fruits::SAPLING || stage == fruits::BLOSSOM || orchard::bears(p.x,p.y,p.z));
    if (feed && !client) {
        void *random = field<void *>(level,crops::LEVEL_RANDOM);
        Shared nobody = {nullptr,nullptr,{0,0}};
        gameFn<void (*)(void *, Shared *, int, const Pos *, int)>(LEVEL_EVENT)(level,&nobody,2005,&p,0);        // the green sparks
        --field<int>(held.ptr,stations::STACK_COUNT);
        if (stage != fruits::SAPLING) set(level,p,key + 1);
        else if (roll(random,100) < 45) grow(level,p,kind,random);
    }
    crops::releaseStack(held);
    return feed;
}
static uint32_t prompt(void *self, void *look)
{
    void *state = look ? field<void *>(look,0x1C) : nullptr;
    if (state && fruits::is(keyOf(state)) && fruits::stageOf(keyOf(state)) == fruits::FRUIT && field<int>(look,0x2C) != 2) return PROMPT_HARVEST;
    return reinterpret_cast<uint32_t (*)(void *, void *)>(base[TOOLTIP])(self,look);
}

static stations::Bounds whole = {0,0,0,1,1,1}, young = {.1,0,.1,.9,.8,.9};
static bool sapling(void *state) { return state && fruits::stageOf(keyOf(state)) == fruits::SAPLING; }
static const void *shape(void *, void *state, void *, const Pos *) { return sapling(state) ? &young : &whole; }
static const void *clip(void *, void *state, void *, const Pos *) { return sapling(state) ? nullptr : &whole; }
static int renderShape(void *self, void *state) { return sapling(state) ? int(farm::CROSS) : reinterpret_cast<int (*)(void *, void *)>(base[crops::RENDER_SHAPE])(self,state); }
static bool never(void *, void *) { return false; }
// Leaves behind leaves are not drawn: a crown costs its outside only.
static bool face(void *self, void *state, void *level, const Pos *pos, void *side)
{
    static const signed char STEP[6][3] = {{0,-1,0},{0,1,0},{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}};
    if (!sapling(state)) {
        void **sides = static_cast<void **>(gameData(stations::DIRECTIONS));
        for (int i = 0; i < 6; ++i) if (sides[i] == side) {
            const Pos next = {pos->x + STEP[i][0],pos->y + STEP[i][1],pos->z + STEP[i][2]};
            void *other = next.y < 0 || next.y > 255 ? nullptr : method<void *(*)(void *, const Pos *)>(level,7)(level,&next);
            if (other && fruits::is(keyOf(other)) && !sapling(other)) return false;
        }
    }
    return reinterpret_cast<bool (*)(void *, void *, void *, const Pos *, void *)>(base[FACE])(self,state,level,pos,side);
}
static void *mapColor(void *, void *a, void *b, void *c)
{
    void *leaves = method<void *(*)(void *)>(stateOf(18 << 4),stations::STATE_BLOCK)(stateOf(18 << 4));
    return method<void *(*)(void *, void *, void *, void *)>(leaves,MAP_COLOR)(leaves,a,b,c);
}
static void spawnResources(void *, void *level, const Pos *pos, void *state, float chance, int fortune)
{
    if (field<bool>(level,crops::LEVEL_CLIENT)) return;
    void *random = field<void *>(level,crops::LEVEL_RANDOM);
    if (chance < 1 && roll(random,100) >= int(chance * 100)) return;
    loot(level,*pos,keyOf(state),random,fortune);
}
static void saplingOf(Shared *out, void *state)
{
    out->ptr = out->ctrl = nullptr;
    stations::makeStack(out,dish::blockItem(fruits::BLOCK),1,fruits::kindOf(keyOf(state)) << 2);
}
static void clone(Shared *out, void *, void *, const Pos *, void *state) { saplingOf(out,state); }
static void silkItem(Shared *out, void *, void *state) { saplingOf(out,state); }
static int dropAux(void *, void *state) { return fruits::kindOf(keyOf(state)) << 2; }
static void icons(void *, void *registry)
{
    for (int i = 0; i < 16; ++i) {
        char16_t name[40];
        crops::treeIcon(i,name);
        GameString text(name);
        sprites[i] = method<void *(*)(void *, GameWString *)>(registry,2)(registry,&text.s);
    }
}
static void *texture(void *, void *, void *state) { return sprites[state ? keyOf(state) & 15 : 0]; }

// Every wood of the game hides one of the saplings in its leaves.
static void wildLeaf(void *self, void *level, const Pos *pos, void *state, int chance)
{
    ZEROM_NEXT(wildLeaf,leafRef,self,level,pos,state,chance);
    if (!ready || !level || !state || field<bool>(level,crops::LEVEL_CLIENT)) return;
    if (keyOf(state) >> 4 == 18 && roll(field<void *>(level,crops::LEVEL_RANDOM),orchard::WILD) == 0)
        drop(level,*pos,dish::blockItem(fruits::BLOCK),fruits::fromLeaves(keyOf(state)) << 2,1);
}

static uint32_t nameMapper(void **stack) { return crops::blockName(crops::TREE_NAMES + (stations::auxOf(stack) >> 2 & 3)); }
static uint32_t descMapper(void **stack) { return nameMapper(stack) + 1; }
static bool makeFruit(int kind)
{
    const fruits::Kind &t = fruits::LIST[kind];
    void *item = gameNew(0x90);
    if (!item) return false;
    sceClibMemset(item,0,0x90);
    gameFn<void *(*)(void *, int, float, bool)>(crops::FOOD_CTOR)(item,t.hunger,t.saturation,false);
    char16_t icon[40];
    crops::wide(icon,"zerom_",t.fruitId);
    setIconName(item,icon);
    field<uint32_t>(item,ITEM_DESC_ID) = crops::nameOf(fruits::fruitOf(kind));
    field<uint32_t>(item,ITEM_USE_DESC_ID) = crops::nameOf(fruits::fruitOf(kind)) + 1;
    return registerItem(fruits::fruitOf(kind),icon,item);
}
static void create()
{
    void *leafState = stateOf(18 << 4), *leaves = leafState ? method<void *(*)(void *)>(leafState,stations::STATE_BLOCK)(leafState) : nullptr;
    if (!leaves || itemById(fruits::FIRST_FRUIT)) return;
    block = gameNew(stations::CLAY_SIZE);
    base = static_cast<void **>(gameText(stations::CLAY_TABLE)) + 2;
    void **table = copyVtable(base,stations::BLOCK_SLOTS);
    if (!block || !table) return;
    sceClibMemset(block,0,stations::CLAY_SIZE);
    gameFn<void *(*)(void *)>(stations::CLAY_CTOR)(block);
    table[TOOLTIP] = reinterpret_cast<void *>(prompt);
    table[MAP_COLOR] = reinterpret_cast<void *>(mapColor);
    table[VIEW_BLOCKING] = table[stations::SOLID] = reinterpret_cast<void *>(never);
    table[crops::RENDER_SHAPE] = reinterpret_cast<void *>(renderShape);
    table[crops::SHAPE] = reinterpret_cast<void *>(shape);
    table[FACE] = reinterpret_cast<void *>(face);
    table[CLIP] = reinterpret_cast<void *>(clip);
    table[crops::TICK] = reinterpret_cast<void *>(tick);
    table[NEIGHBOR] = reinterpret_cast<void *>(neighborChanged);
    table[crops::SPAWN_RESOURCES] = reinterpret_cast<void *>(spawnResources);
    table[DROP_AUX] = reinterpret_cast<void *>(dropAux);
    table[MAY_PLACE] = reinterpret_cast<void *>(mayPlace);
    table[stations::USE] = reinterpret_cast<void *>(use);
    table[SILK_ITEM] = reinterpret_cast<void *>(silkItem);
    table[crops::CLONE] = reinterpret_cast<void *>(clone);
    table[crops::ICONS] = reinterpret_cast<void *>(icons);
    table[crops::TEXTURE] = reinterpret_cast<void *>(texture);
    field<void **>(block,0) = table;
    gameFn<void *(*)(void *, float)>(stations::SET_DESTROY_TIME)(block,0.2f);
    // Never the material of leaves: a log that is cut asks every block of it nearby for a decay property. Ours has none
    // and the game stops for good. Wool burns too and needs no tool.
    void *woolState = stateOf(35 << 4), *wool = woolState ? method<void *(*)(void *)>(woolState,stations::STATE_BLOCK)(woolState) : nullptr;
    if (!wool) return;
    field<void *>(block,MATERIAL) = field<void *>(wool,MATERIAL);
    field<void *>(block,SOUND_TYPE) = field<void *>(leaves,SOUND_TYPE);
    {
        GameString name(u"zerom_trees");
        gameFn<void (*)(int, GameWString *, void *)>(crops::REGISTER_BLOCK)(wsids::gameBlock(fruits::BLOCK),&name.s,block);
    }
    if (!crops::registerStates(block,fruits::BLOCK)) LOG("trees: block %d has missing stages",int(fruits::BLOCK));
    field<int>(block,LIGHT_BLOCK) = 1;
    field<bool>(block,TICKING) = true;
    void *item = gameNew(stations::MULTI_ITEM_SIZE);
    if (!item) return;
    gameFn<void *(*)(void *, void *, void *, void *, void *)>(stations::MULTI_ITEM)(item,block,block,static_cast<char *>(gameText(stations::NAME_MAPPER)) + 1,
                                                                                   static_cast<char *>(gameText(stations::DESC_MAPPER)) + 1);
    field<void *>(item,0x7C) = reinterpret_cast<void *>(nameMapper);
    field<void *>(item,0x80) = reinterpret_cast<void *>(descMapper);
    gameFn<void (*)(void *, void *)>(stations::REGISTER_BLOCK_ITEM)(block,item);
    int made = 0;
    for (int k = 0; k < fruits::KINDS; ++k) made += makeFruit(k);
    ready = made == fruits::KINDS && itemById(dish::blockItem(fruits::BLOCK));
    LOG("trees: %d of 4 fruits, wild saplings %s",made,leafRef ? "on" : "OFF");
}
static void creative()
{
    if (!ready) return;
    for (int k = 0; k < fruits::KINDS; ++k) { creativeAdd(CREATIVE_FOOD,itemById(fruits::fruitOf(k))); creativeAdd(CREATIVE_DECORATION,itemById(dish::blockItem(fruits::BLOCK)),k << 2); }
}
static void install() { leafRef = zm->hookGameFunction(WILD_LEAF,reinterpret_cast<const void *>(wildLeaf)); }
}
