// EU 1.84 crop families. The game owns soil checks, hydration, collision,
// harvesting permissions and planting sounds. Providers own the items and art.
#include <psp2/kernel/clib.h>
#include <stdlib.h>
#include "gamemod.h"
#include "zerom_items.h"
#include "zerom_content.h"
extern "C" {
#include "content_ids.h"
}
#include "plant_book.h"

namespace plants {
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


static const uint32_t LEVEL_STATE = 0x8126A50A, DESTROY_BLOCK = 0x8185A1AE;
static const uint32_t STATE_ID = 0x8105ECA4, LEVEL_EVENT = 0x8126950C, PROMPT = 0x11D66E3A;
enum { USE = 85, USE_PROMPT = 5, UPDATE_ALL = 3 };
static void *grassRef;
static void **methods;
static const ZeroMContent *memory;
static Book *book;
static bool closed;
static int (*enabled)();
static int (*group)(void *,const void *,void *);
static const ZeroMPlant *at(int state) { return book ? book->at(state) : nullptr; }
static const ZeroMPlant *seed(int id) { return book ? book->seed(id) : nullptr; }

template<class F> static F method(void *object, int slot) { return reinterpret_cast<F>((*static_cast<void ***>(object))[slot]); }
static int keyOf(void *state) { return state ? field<int>(state,8) : -1; }
static void *stateOf(int key) { return (*static_cast<void ***>(gameData(STATE_TABLE)))[key + 1]; }
static int roll(void *random, int n) { return gameFn<int (*)(void *, int)>(NEXT_INT)(random,n); }


static void *current(void *level,const Pos *p)
{
    return gameFn<void *(*)(void *, const Pos *)>(LEVEL_STATE)(level,p);
}
static bool setStage(void *level,const Pos *pos,int key,int update = UPDATE_CLIENTS)
{
    auto state = stateOf(key);
    return state && method<bool (*)(void *,const Pos *,void *,int,bool)>(level,LEVEL_SET_BLOCK)(level,pos,state,update,false);
}
static void tick(void *self,void *level,const Pos *pos,void *state,void *random)
{
    const int key = keyOf(state);
    const auto *p = at(key);
    if (!p || p->growth.flags & ZC_MISSING || !level || field<uint8_t>(level,LEVEL_CLIENT)) return;
    gameFn<void (*)(void *,void *,const Pos *,void *,void *)>(BUSH_TICK)(self,level,pos,state,random);
    // A check for missing soil may just have broken this plant.
    if ((key & 3) == zgrow::RIPE || current(level,pos) != state) return;
    const Pos above = {pos->x,pos->y+1,pos->z}, below = {pos->x,pos->y-1,pos->z};
    const int light = gameFn<int (*)(void *,const Pos *)>(RAW_LIGHT)(level,&above);
    const bool wet = !(p->growth.flags & ZC_WET) || (keyOf(current(level,&below)) & 7) > 0;
    if (!zgrow::growing(p->growth,key & 3,light,wet)) return;
    float speed = gameFn<float (*)(void *,void *,const Pos *)>(GROWTH_SPEED)(self,level,pos);
    if (roll(random,zgrow::rollOf(speed,p->growth.interval)) == 0) setStage(level,pos,key+1);
}
static bool canFeed(void *,void *,const Pos *,void *state,bool)
{
    const int key = keyOf(state);
    auto p = at(key);
    return p && (p->growth.flags & ZC_MEAL) && (key & 3) < zgrow::RIPE;
}
static void grow(void *,void *level,const Pos *pos,void *state)
{
    if (!level || field<uint8_t>(level,LEVEL_CLIENT) || !canFeed(nullptr,level,pos,state,false) || current(level,pos) != state) return;
    const int key = keyOf(state);
    setStage(level,pos,(key & ~3) + zgrow::fed(key & 3,1+roll(field<void *>(level,LEVEL_RANDOM),2)));
}
static int renderShape(void *,void *state)
{
    auto p = at(keyOf(state));
    return p && p->growth.shape ? p->growth.shape : 6;
}
static const void *shape(void *,void *state,void *,const Pos *)
{
    return static_cast<const void **>(gameData(SHAPES))[1+2*(keyOf(state)&3)];
}
static void *texture(void *,void *,void *state)
{
    const int key = keyOf(state);
    return at(key) ? book->blocks[key >> 4]->sprites[key & 15] : nullptr;
}
static Family *familyFor(void *self)
{
    for (auto f=book->head; f; f=f->next) if (f->object == self) return f;
    return nullptr;
}
static void icons(void *self,void *registry)
{
    if (auto f=familyFor(self)) for (int i=0;i<16;++i) {
        const auto &p = f->plants[i >> 2];
        if (!p.state) continue;
        GameString name(reinterpret_cast<const char16_t *>(p.icons[i & 3]));
        f->sprites[i] = method<void *(*)(void *,GameWString *)>(registry,2)(registry,&name.s);
    }
}
static void *resource(void *,void *state,void *,int)
{
    const int key = keyOf(state);
    auto p = at(key);
    if (!p || !p->plant) return nullptr;
    return itemById((key & 3) == zgrow::RIPE ? p->produce : p->plant);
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

// A synchronous, server-side destroy pays exactly one configured yield.
// Include the position so a secondary block update never inherits the cost.
static struct Harvest {
    void *level;
    Pos pos;
    int key;
    bool matches(void *l,const Pos &p,int k) const
    {
        return level == l && key == k && pos.x == p.x && pos.y == p.y && pos.z == p.z;
    }
} picking;
static void spawnResources(void *,void *level,const Pos *pos,void *state,float chance,int fortune)
{
    const int key = keyOf(state);
    auto p = at(key);
    if (!p || !p->plant || !level || field<uint8_t>(level,LEVEL_CLIENT)) return;
    void *random = field<void *>(level,LEVEL_RANDOM);
    if (chance < 1 && roll(random,100) >= int(chance*100)) return;
    int event = (key & 3) != zgrow::RIPE ? ZC_EARLY : picking.matches(level,*pos,key) ? ZC_USE : ZC_RIPE;
    auto d = zgrow::drops(p->growth,p->plant != p->produce,event,fortune,[random](int n){return roll(random,n);});
    drop(level,pos,p->produce,d.produce);
    drop(level,pos,p->plant,d.seeds);
}
static void clone(Shared *out,void *,void *,const Pos *,void *state)
{
    out->ptr = out->ctrl = nullptr;
    auto p = at(keyOf(state));
    if (p && p->plant && itemById(p->plant)) makeStack(out,p->plant,1);
}
static bool allowed() { return !enabled || enabled(); }
static int pick(void *level,const void *raw,void *who)
{
    auto pos = static_cast<const Pos *>(raw);
    auto player = static_cast<ServerPlayer *>(who);
    if (!level || !pos || !player || picking.level || field<uint8_t>(level,LEVEL_CLIENT) ||
        player->getLevel() != level || !player->isAlive() || !allowed()) return 0;
    void *state = current(level,pos);
    int key = keyOf(state);
    if (!zgrow::canPick(at(key),key)) return 0;
    void *mode = player->GetGameMode();
    if (!mode) return 0;
    int look = gameFn<int (*)(void *)>(STATE_ID)(state);
    picking = {level,*pos,key};
    bool done = gameFn<int (*)(void *,const Pos *)>(DESTROY_BLOCK)(mode,pos) != 0;
    picking.level = nullptr;
    if (!done || keyOf(current(level,pos)) != 0) return 0;
    setStage(level,pos,key & ~3,UPDATE_ALL);
    void *nobody[2] = {};
    gameFn<void (*)(void *,void **,int,const Pos *,int)>(LEVEL_EVENT)(level,nobody,2001,pos,look);
    return 1;
}
static bool use(void *,void *level,const Pos *pos,void *state,void **who,int hand,void *,float,float,float,bool test)
{
    int key = keyOf(state);
    if (!level || !pos || hand || !allowed() || !zgrow::canPick(at(key),key)) return false;
    if (test || field<uint8_t>(level,LEVEL_CLIENT)) return true;
    if (!who || !*who || current(level,pos) != state) return false;
    return (group ? group(level,pos,*who) : pick(level,pos,*who)) > 0;
}
static uint32_t prompt(void *self,void *look)
{
    void *state = look ? field<void *>(look,0x1C) : nullptr;
    int key = keyOf(state);
    if (state && field<int>(look,0x2C) != 2 && allowed() && zgrow::canPick(at(key),key)) return PROMPT;
    auto table = static_cast<void **>(gameText(CROP_TABLE)) + 2;
    return reinterpret_cast<uint32_t (*)(void *,void *)>(table[USE_PROMPT])(self,look);
}
static void *age(void *) { return *static_cast<void **>(gameData(REED_AGE)); }
static int maxAge(void *) { return 15; }
static void *firstSeed(void *self)
{
    if (auto f=familyFor(self)) for (auto &p:f->plants) if (p.plant) return itemById(p.plant);
    return itemById(WHEAT_SEEDS);
}
static bool registerStates(void *block, int id)
{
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
    t[USE] = reinterpret_cast<void *>(use);
    t[USE_PROMPT] = reinterpret_cast<void *>(prompt);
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

static int plantWith(void **game,void *self,void **player,void *level,const Pos *pos,int hand,void *side,float x,float y,float z,bool test)
{
    int done = reinterpret_cast<UseOn>(game[ITEM_USE_ON])(self,player,level,pos,hand,side,x,y,z,test);
    if (!done && !test && level && !field<uint8_t>(level,LEVEL_CLIENT)) {
        const Pos above = {pos->x,pos->y+1,pos->z};
        auto p = seed(itemIdOf(self));
        if (p && keyOf(current(level,&above)) == (p->state & ~15) && (p->state & 15)) setStage(level,&above,p->state);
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

static void *makeItem(int id)
{
    if (!book || closed || id <= 0 || id >= ITEMS || itemById(id)) return nullptr;
    auto p = seed(id);
    bool planting = p != nullptr;
    if (!p) for (auto f=book->head; f && !p; f=f->next)
        for (auto &v:f->plants) if (v.produce == id) { p=&v; break; }
    if (!p) return nullptr;
    auto block = book->blocks[p->state >> 4]->object;
    auto wheat = itemById(WHEAT_SEEDS), carrot = itemById(CARROT);
    if (!wheat || !carrot) return nullptr;
    auto soil = field<void *>(wheat,SEED_SOIL);
    if (!soil || soil != field<void *>(carrot,CARROT_SOIL)) return nullptr;
    int points = p->produce == id ? p->growth.hunger : 0;
    float saturation = p->growth.saturation / 10.0f;
    if (!planting && !points) return newItem();
    void *item = gameNew(0x90);
    if (!item) return nullptr;
    sceClibMemset(item,0,0x90);
    if (planting && !points) {
        gameFn<void *(*)(void *,void *,void *)>(SEED_CTOR)(item,block,soil);
        if (!seedTable) seedTable = ownTable(item,gameSeed,useSeed);
        if (!seedTable) return nullptr;
        field<void **>(item,0) = seedTable;
    } else if (planting) {
        gameFn<void *(*)(void *,int,float,void *,void *)>(SEED_FOOD_CTOR)(item,points,saturation,block,soil);
        if (!seedFoodTable) seedFoodTable = ownTable(item,gameSeedFood,useSeedFood);
        if (!seedFoodTable) return nullptr;
        field<void **>(item,0) = seedFoodTable;
    } else gameFn<void *(*)(void *,int,float,bool)>(FOOD_CTOR)(item,points,saturation,false);
    return item;
}
static void *grassDrop(void *self,void *state,void *random,int fortune)
{
    void *item = ZEROM_NEXT(grassDrop,grassRef,self,state,random,fortune);
    // Tall grass returns the air item for an empty roll. Leave wheat and
    // any drops from other providers intact, including with Fortune.
    if (!book || !book->wild || !random || (item && item != itemById(0)) ||
        roll(random,zgrow::GRASS_CHANCE)) return item;
    auto p = book->grass(roll(random,book->wild));
    auto start = p ? itemById(p->plant) : nullptr;
    return start ? start : item;
}
static void *allocate(unsigned size)
{
    void *p = memory ? memory->allocate(size) : nullptr;
    if (p) sceClibMemset(p,0,size);
    return p;
}
static const char *family(int block,const uint16_t *name,const ZeroMPlant *plants)
{
    if (closed || !name || !*name) return "Invalid or late crop family";
    if (!book) book = static_cast<Book *>(allocate(sizeof(Book)));
    if (!book) return "No memory for crop index";
    if (auto error = book->check(block,plants,contentFamilyLimit())) return error;
    char *registry = *static_cast<char **>(gameData(BLOCK_REGISTRY));
    if (!registry || field<void *>(registry,0xB4+4*block)) return "Crop block family in use";
    for (int i=0;i<4;++i) if (plants[i].plant && itemById(plants[i].plant)) return "Planting item in use";
    if (!methods) methods = blockTable();
    if (!methods) return "No memory for crop methods";
    Family *f = static_cast<Family *>(allocate(sizeof(Family)));
    if (!f) return "No memory for plant family";
    void *b = gameNew(CROP_SIZE);
    if (!b) { memory->release(f); return "Cannot allocate CropBlock"; }
    sceClibMemset(b,0,CROP_SIZE);
    gameFn<void *(*)(void *,bool)>(CROP_CTOR)(b,true);
    field<void **>(b,0) = methods;
    method<void (*)(void *)>(b,INIT)(b);
    field<void **>(b,BONEMEAL) = bonemealTable+2;
    f->object = b;
    sceClibMemcpy(f->plants,plants,sizeof f->plants);
    book->add(block,f);
    GameString text(reinterpret_cast<const char16_t *>(name));
    gameFn<void (*)(int,GameWString *,void *)>(REGISTER_BLOCK)(block,&text.s,b);
    if (field<void *>(registry,0xB4+4*block) != b || !registerStates(b,block)) return "Crop states unavailable";
    return nullptr;
}
static int onHarvest(int (*active)(),int (*area)(void *,const void *,void *))
{
    if (!active || !area || enabled || group || closed) return -1;
    enabled = active;
    group = area;
    return 0;
}
static ZeroMCrops api = {1,sizeof api,family,makeItem,at,seed,onHarvest,pick};

extern "C" void *cropService(ZeroMData *data)
{
    init(data);
    memory = static_cast<const ZeroMContent *>(data->getService(ZEROM_CONTENT_SERVICE));
    return &api;
}
extern "C" void sealCrops()
{
    closed = true;
    if (!book) return;
    int count=0, families=0, missing=0;
    for (auto f=book->head; f; f=f->next) {
        ++families;
        for (auto &p:f->plants) if (p.state) {
            ++count;
            if (p.plant && itemById(p.plant) && itemById(p.produce)) continue;
            if (p.growth.flags & ZC_GRASS) --book->wild;
            p.growth.flags = ZC_MISSING;
            if (p.plant) book->states[p.plant] = 0;
            p.plant = p.produce = 0;
            ++missing;
        }
    }
    if (book->wild) {
        grassRef = zm->hookGameFunction(GRASS_DROP,reinterpret_cast<const void *>(grassDrop));
        if (!grassRef) sceClibPrintf("[ZeroM] Cannot add grass drops\n");
    }
    sceClibPrintf("[ZeroM] Crops: %d plants, %d families, %d missing, %d grass, %u bytes\n",
        count,families,missing,book->wild,unsigned(sizeof(Book)+sizeof(Family)*families));
}
extern "C" void releaseCrops()
{
    if (!book) return;
    while (book->head) {
        Family *f=book->head;
        book->head=f->next;
        memory->release(f);
    }
    memory->release(book);
    book=nullptr;
}
} // namespace plants
