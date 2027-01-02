// The 16 crops as four blocks. Each is the game's CropBlock with sugar cane's 16 states (place << 2 | stage),
// so farmland, light, water, trampling, sounds and drawing stay the game's own. EU 1.84.
#include "growth.h"
#include "register.h"

namespace crops {
using namespace zitems;
struct Pos { int x, y, z; };
struct Shared { void *ptr, *ctrl; uint32_t pad[2]; };
static const uint32_t CROP_CTOR = 0x81113492, CROP_TABLE = 0x81D05F74;     // (this, bool skip the state set-up)
static const uint32_t REED_STATE = 0x813938AA, REED_DATA = 0x81393932, REED_STATES = 0x81393970, REED_AGE = 0x81DD1F98;
static const uint32_t SHAPES = 0x81DBB4A8;                                 // const AABB *[8], wheat's heights
static const uint32_t BUSH_TICK = 0x810625B2, GROWTH_SPEED = 0x811136CE, RAW_LIGHT = 0x81269E88, NEXT_INT = 0x81387EDE;
static const uint32_t POP_RESOURCE = 0x81060096;                           // (level, pos, not_null_ptr<ItemInstance> *)
static const uint32_t STACK_CTOR = 0x8120DB44, STACK_COPY = 0x8120E2F0, STACK_SIZE = 0x48;
static const uint32_t REGISTER_BLOCK = 0x8106216A, BLOCK_REGISTRY = 0x81DB83D0, STATE_TABLE = 0x81DB83D4;
static const uint32_t SEED_CTOR = 0x813C4020, SEED_FOOD_CTOR = 0x813C56F6, FOOD_CTOR = 0x811DD872;
static const uint32_t GRASS_DROP = 0x81443A4E;                             // TallGrassBlock::getResource
static const int CROP_SIZE = 0xB0, CROP_SLOTS = 155, BONEMEAL = 0x8C, LEVEL_RANDOM = 0x128, LEVEL_CLIENT = 0x170;
static const int WHEAT_SEEDS = 295, CARROT = 391, SEED_SOIL = 0x74, CARROT_SOIL = 0x88;
enum Slot { FROM_DATA = 8, TO_DATA = 9, INIT = 16, RENDER_SHAPE = 28, SHAPE = 46, TICK = 60, RESOURCE = 69, SPAWN_RESOURCES = 72,
            CLONE = 120, ICONS = 130, TEXTURE = 134, STATES = 137, DEFINITION = 138, AGE = 146, MAX_AGE = 147, GROW = 148,
            SEED = 150, PLANT = 151, CAN_FEED = 152 };
enum { ITEM_USE_ON = 5, LEVEL_SET_BLOCK = 44, UPDATE_CLIENTS = 2 };

static void *blocks[farm::BLOCKS], *sprites[farm::CROPS * farm::STAGES];
static void *grassRef;
static bool made;

template<class F> static F method(void *object, int slot) { return reinterpret_cast<F>((*static_cast<void ***>(object))[slot]); }
static int keyOf(void *state) { return wsids::localState(field<int>(state,8)); }
static void *stateOf(int key) { return (*static_cast<void ***>(gameData(STATE_TABLE)))[wsids::gameState(key) + 1]; }
static int roll(void *random, int n) { return gameFn<int (*)(void *, int)>(NEXT_INT)(random,n); }

// ---- the block ----
static void setStage(void *level, const Pos *pos, int crop, int stage)
{
    if (void *state = stateOf(farm::keyOf(crop,stage)))
        method<bool (*)(void *, const Pos *, void *, int, bool)>(level,LEVEL_SET_BLOCK)(level,pos,state,UPDATE_CLIENTS,false);
}
static void tick(void *self, void *level, const Pos *pos, void *state, void *random)
{
    gameFn<void (*)(void *, void *, const Pos *, void *, void *)>(BUSH_TICK)(self,level,pos,state,random);
    const int key = keyOf(state), stage = farm::stageOf(key);
    if (!farm::isCrop(key) || stage >= farm::RIPE) return;
    const Pos above = {pos->x,pos->y + 1,pos->z};
    if (gameFn<int (*)(void *, const Pos *)>(RAW_LIGHT)(level,&above) < growth::LIGHT) return;
    const float speed = gameFn<float (*)(void *, void *, const Pos *)>(GROWTH_SPEED)(self,level,pos);
    if (roll(random,growth::rollOf(speed)) == 0) setStage(level,pos,farm::cropOf(key),stage + 1);
}
static void grow(void *, void *level, const Pos *pos, void *state)          // bone meal
{
    const int key = keyOf(state);
    if (farm::isCrop(key)) setStage(level,pos,farm::cropOf(key),growth::fed(farm::stageOf(key),1 + roll(field<void *>(level,LEVEL_RANDOM),2)));
}
static bool canFeed(void *, void *, const Pos *, void *state, bool) { return farm::isCrop(keyOf(state)) && farm::stageOf(keyOf(state)) < farm::RIPE; }
static int renderShape(void *, void *state) { return farm::isCrop(keyOf(state)) ? farm::LIST[farm::cropOf(keyOf(state))].look : int(farm::ROW); }
static const void *shape(void *, void *state, void *, const Pos *)
{
    static const signed char HEIGHT[farm::STAGES] = {1,3,5,7};
    return static_cast<const void **>(gameData(SHAPES))[HEIGHT[farm::stageOf(keyOf(state))]];
}
static void *texture(void *, void *, void *state)
{
    const int key = keyOf(state);
    return sprites[farm::isCrop(key) ? farm::cropOf(key) * farm::STAGES + farm::stageOf(key) : 0];
}
static void icons(void *self, void *registry)
{
    for (int b = 0; b < farm::BLOCKS; ++b) if (blocks[b] == self)
        for (int data = 0; data < 16; ++data) {
            const int crop = b * farm::PER_BLOCK + (data >> 2);
            char16_t name[40];
            plantIcon(crop,data & 3,name);
            GameString text(name);
            sprites[crop * farm::STAGES + (data & 3)] = method<void *(*)(void *, GameWString *)>(registry,2)(registry,&text.s);
        }
}
static void *resource(void *, void *state, void *, int)
{
    const int key = keyOf(state);
    if (!farm::isCrop(key)) return nullptr;
    const int crop = farm::cropOf(key);
    return itemById(farm::stageOf(key) == farm::RIPE ? farm::produceOf(crop) : farm::plantedOf(crop));
}
static void releaseStack(Shared &s)
{
    if (!s.ctrl) return;
    if (__atomic_fetch_sub(&field<int>(s.ctrl,4),1,__ATOMIC_ACQ_REL) == 1) {
        method<void (*)(void *)>(s.ctrl,0)(s.ctrl);
        if (__atomic_fetch_sub(&field<int>(s.ctrl,8),1,__ATOMIC_ACQ_REL) == 1) method<void (*)(void *)>(s.ctrl,1)(s.ctrl);
    }
    s = {nullptr,nullptr,{0,0}};
}
static void makeStack(Shared *out, int item, int count)
{
    alignas(8) unsigned char raw[STACK_SIZE];
    sceClibMemset(raw,0,sizeof raw);
    gameFn<void *(*)(void *, void *, int, int)>(STACK_CTOR)(raw,itemById(item),count,0);
    gameFn<void (*)(Shared *, void *)>(STACK_COPY)(out,raw);
}
static void drop(void *level, const Pos *pos, int item, int count)
{
    if (count <= 0 || !itemById(item)) return;
    Shared stack = {nullptr,nullptr,{0,0}};
    makeStack(&stack,item,count);
    gameFn<void (*)(void *, const Pos *, Shared *)>(POP_RESOURCE)(level,pos,&stack);
    releaseStack(stack);
}
static void spawnResources(void *, void *level, const Pos *pos, void *state, float chance, int fortune)
{
    const int key = keyOf(state);
    if (field<uint8_t>(level,LEVEL_CLIENT) || !farm::isCrop(key)) return;
    void *random = field<void *>(level,LEVEL_RANDOM);
    if (chance < 1 && roll(random,100) >= int(chance * 100)) return;        // blown up
    const int crop = farm::cropOf(key);
    const growth::Drops d = growth::drops(crop,farm::stageOf(key),fortune,[random](int n) { return roll(random,n); });
    drop(level,pos,farm::produceOf(crop),d.produce);
    drop(level,pos,farm::plantedOf(crop),d.seeds);
}
static void clone(Shared *out, void *, void *, const Pos *, void *state)
{
    out->ptr = out->ctrl = nullptr;
    makeStack(out,farm::plantedOf(farm::cropOf(keyOf(state))),1);
}
static void *age(void *) { return *static_cast<void **>(gameData(REED_AGE)); }
static int maxAge(void *) { return 15; }
static void *firstSeed(void *self)
{
    for (int b = 0; b < farm::BLOCKS; ++b) if (blocks[b] == self) return itemById(farm::plantedOf(b * farm::PER_BLOCK));
    return itemById(WHEAT_SEEDS);
}

static bool registerStates(void *block, int symbol)
{
    const int id = wsids::gameBlock(symbol);
    void **table = *static_cast<void ***>(gameData(STATE_TABLE));
    void *definition = method<void *(*)(void *)>(block,DEFINITION)(block);
    void **states = definition ? field<void **>(definition,0x14) : nullptr;
    const int count = states ? field<int>(definition,0x18) : 0;
    int seen = 0;
    for (int i = 0; i < count; ++i) if (states[i]) {
        const int data = method<int (*)(void *, void *)>(block,TO_DATA)(block,states[i]);
        if (data < 0 || data > 15) continue;
        field<int>(states[i],8) = id << 4 | data;
        table[(id << 4 | data) + 1] = states[i];
        seen |= 1 << data;
    }
    return seen == 0xFFFF;
}
static void *makeBlock(int index, void **table)
{
    void *b = gameNew(CROP_SIZE);
    if (!b) return nullptr;
    sceClibMemset(b,0,CROP_SIZE);
    gameFn<void *(*)(void *, bool)>(CROP_CTOR)(b,true);
    field<void **>(b,0) = table;
    method<void (*)(void *)>(b,INIT)(b);
    const int id = farm::FIRST_BLOCK + index;
    char16_t name[] = u"zerom_crops_a";
    name[12] = char16_t(u'a' + index);
    GameString text(name);
    gameFn<void (*)(int, GameWString *, void *)>(REGISTER_BLOCK)(wsids::gameBlock(id),&text.s,b);
    if (!registerStates(b,id)) LOG("crops: block %d has missing stages",id);
    return b;
}
static void **blockTable()
{
    void **t = copyVtable(static_cast<void **>(gameText(CROP_TABLE)) + 2,CROP_SLOTS);
    if (!t) return nullptr;
    auto thumb = [](uint32_t a) { return static_cast<void *>(static_cast<char *>(gameText(a)) + 1); };
    t[FROM_DATA] = thumb(REED_STATE);
    t[TO_DATA] = thumb(REED_DATA);
    t[STATES] = thumb(REED_STATES);
    t[RENDER_SHAPE] = reinterpret_cast<void *>(renderShape);
    t[SHAPE] = reinterpret_cast<void *>(shape);
    t[TICK] = reinterpret_cast<void *>(tick);
    t[RESOURCE] = reinterpret_cast<void *>(resource);
    t[SPAWN_RESOURCES] = reinterpret_cast<void *>(spawnResources);
    t[CLONE] = reinterpret_cast<void *>(clone);
    t[ICONS] = reinterpret_cast<void *>(icons);
    t[TEXTURE] = reinterpret_cast<void *>(texture);
    t[AGE] = reinterpret_cast<void *>(age);
    t[MAX_AGE] = reinterpret_cast<void *>(maxAge);
    t[GROW] = reinterpret_cast<void *>(grow);
    t[SEED] = t[PLANT] = reinterpret_cast<void *>(firstSeed);
    t[CAN_FEED] = reinterpret_cast<void *>(canFeed);
    return t;
}

// Bone meal reaches the block through a second table at +0x8C.
static bool canFeedSide(void *side, void *level, const Pos *pos, void *state, bool client) { return canFeed(static_cast<char *>(side) - BONEMEAL,level,pos,state,client); }
static bool feedWorks(void *, void *, void *, const Pos *, void *) { return true; }
static void feedSide(void *side, void *level, void *, const Pos *pos, void *state) { grow(static_cast<char *>(side) - BONEMEAL,level,pos,state); }
static void *bonemealTable[] = {nullptr,nullptr,reinterpret_cast<void *>(canFeedSide),reinterpret_cast<void *>(feedWorks),reinterpret_cast<void *>(feedSide)};

// ---- the items ----
// The game plants the block's first state. Its own checks and sounds are done by then: set the right crop.
typedef int (*UseOn)(void *, void **, void *, const Pos *, int, void *, float, float, float, bool);
static void **seedTable, **seedFoodTable, **gameSeed, **gameSeedFood;
static int plantWith(void **game, void *self, void **player, void *level, const Pos *pos, int hand, void *side, float x, float y, float z, bool test)
{
    const int done = reinterpret_cast<UseOn>(game[ITEM_USE_ON])(self,player,level,pos,hand,side,x,y,z,test);
    const int crop = farm::cropPlanted(itemIdOf(self));
    if (!done && !test && crop >= 0) {
        const Pos above = {pos->x,pos->y + 1,pos->z};
        setStage(level,&above,crop,0);
    }
    return done;
}
static int useSeed(void *self, void **player, void *level, const Pos *pos, int hand, void *side, float x, float y, float z, bool test)
{
    return plantWith(gameSeed,self,player,level,pos,hand,side,x,y,z,test);
}
static int useSeedFood(void *self, void **player, void *level, const Pos *pos, int hand, void *side, float x, float y, float z, bool test)
{
    return plantWith(gameSeedFood,self,player,level,pos,hand,side,x,y,z,test);
}
static void **ownTable(void *item, void **&game, UseOn use)
{
    game = field<void **>(item,0);
    void **t = copyVtable(game,64);
    if (t) t[ITEM_USE_ON] = reinterpret_cast<void *>(use);
    return t;
}
static void *makeItem(int crop, bool seed, void *soil)
{
    const farm::Crop &c = farm::LIST[crop];
    void *block = blocks[crop / farm::PER_BLOCK], *item = gameNew(0x90);
    if (!item) return nullptr;
    sceClibMemset(item,0,0x90);
    if (seed || (!c.seeds && !c.hunger)) {
        gameFn<void *(*)(void *, void *, void *)>(SEED_CTOR)(item,block,soil);
        if (!seedTable) seedTable = ownTable(item,gameSeed,useSeed);
        if (seedTable) field<void **>(item,0) = seedTable;
    } else if (!c.seeds) {
        gameFn<void *(*)(void *, int, float, void *, void *)>(SEED_FOOD_CTOR)(item,c.hunger,c.saturation,block,soil);
        if (!seedFoodTable) seedFoodTable = ownTable(item,gameSeedFood,useSeedFood);
        if (seedFoodTable) field<void **>(item,0) = seedFoodTable;
    } else {
        gameFn<void *(*)(void *, int, float, bool)>(FOOD_CTOR)(item,c.hunger,c.saturation,false);
    }
    const int id = seed ? farm::FIRST_SEED + crop : farm::FIRST_PRODUCE + crop;
    char16_t name[40];
    itemIcon(crop,seed ? u"_seeds" : u"",name);
    setIconName(item,name);
    field<uint32_t>(item,ITEM_DESC_ID) = nameOf(id);
    field<uint32_t>(item,ITEM_USE_DESC_ID) = nameOf(id) + 1;
    return registerItem(id,name,item) ? item : nullptr;
}

// Tall grass that would give nothing sometimes gives a Kitchen seed.
static void *grassDrop(void *self, void *state, void *random, int fortune)
{
    void *item = ZEROM_NEXT(grassDrop,grassRef,self,state,random,fortune);
    if (!made || !random || item == itemById(WHEAT_SEEDS) || roll(random,growth::GRASS_CHANCE)) return item;
    void *found = itemById(farm::plantedOf(roll(random,farm::CROPS)));
    return found ? found : item;
}

static void start()
{
    registerAll(zm,staticIconWriter(zm),sceClibSnprintf);
    if (auto pictures = reinterpret_cast<AddPagePictures>(zm->getService ? zm->getService(PAGE_PICTURES) : nullptr)) pictures(pictureOfItem);
    grassRef = zm->hookGameFunction(GRASS_DROP,reinterpret_cast<const void *>(grassDrop));
    if (!grassRef) LOG("crops: tall grass gives no seeds");
}
static bool create()
{
    void *wheat = itemById(WHEAT_SEEDS), *carrot = itemById(CARROT);
    if (!wheat || !carrot || itemById(farm::FIRST_PRODUCE)) return false;
    void *soil = field<void *>(wheat,SEED_SOIL);
    if (!soil || soil != field<void *>(carrot,CARROT_SOIL)) { LOG("crops: farmland not found"); return false; }
    void **table = blockTable();
    if (!table) return false;
    for (int i = 0; i < farm::BLOCKS; ++i) {
        blocks[i] = makeBlock(i,table);
        if (!blocks[i]) return false;
        field<void **>(blocks[i],BONEMEAL) = bonemealTable + 2;
    }
    int items = 0, wanted = 0;
    for (int c = 0; c < farm::CROPS; ++c) {
        ++wanted; items += makeItem(c,false,soil) != nullptr;
        if (farm::LIST[c].seeds) { ++wanted; items += makeItem(c,true,soil) != nullptr; }
    }
    made = items == wanted;
    LOG("crops: %d of %d items, 4 blocks",items,wanted);
    return made;
}
static void creative()
{
    if (!made) return;
    for (int c = 0; c < farm::CROPS; ++c) creativeAdd(CREATIVE_FOOD,itemById(farm::produceOf(c)));
    for (int c = 0; c < farm::CROPS; ++c) if (farm::LIST[c].seeds) creativeAdd(CREATIVE_MATERIALS,itemById(farm::FIRST_SEED + c));
}
} // namespace crops
