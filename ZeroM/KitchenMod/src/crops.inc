// The Kitchen owns the names, artwork, recipes and native key claims.
// ZeroM owns the crop simulation, planting, seed drops and game methods.
#include "growth.h"
#include "register.h"

namespace crops {
using namespace zitems;
struct Pos { int x, y, z; };
struct Shared { void *ptr, *ctrl; uint32_t pad[2]; };
static const uint32_t RAW_LIGHT = 0x81269E88, NEXT_INT = 0x81387EDE, POP_RESOURCE = 0x81060096;
static const uint32_t STACK_CTOR = 0x8120DB44, STACK_COPY = 0x8120E2F0, STACK_SIZE = 0x48;
static const uint32_t REGISTER_BLOCK = 0x8106216A, STATE_TABLE = 0x81DB83D4, FOOD_CTOR = 0x811DD872;
enum { LEVEL_RANDOM = 0x128, LEVEL_CLIENT = 0x170, LEVEL_SET_BLOCK = 44 };
enum Slot { TO_DATA = 9, RENDER_SHAPE = 28, SHAPE = 46, TICK = 60, SPAWN_RESOURCES = 72,
            CLONE = 120, ICONS = 130, TEXTURE = 134, DEFINITION = 138 };
static const ZeroMCrops *service;
static bool made;

template<class F> static F method(void *object, int slot) { return reinterpret_cast<F>((*static_cast<void ***>(object))[slot]); }
static int keyOf(void *state) { return wsids::localState(field<int>(state,8)); }
static void *stateOf(int key) { return (*static_cast<void ***>(gameData(STATE_TABLE)))[wsids::gameState(key) + 1]; }
static int roll(void *random, int n) { return gameFn<int (*)(void *, int)>(NEXT_INT)(random,n); }

static void releaseStack(Shared &s)
{
    if (!s.ctrl) return;
    if (__atomic_fetch_sub(&field<int>(s.ctrl,4),1,__ATOMIC_ACQ_REL) == 1) {
        method<void (*)(void *)>(s.ctrl,0)(s.ctrl);
        if (__atomic_fetch_sub(&field<int>(s.ctrl,8),1,__ATOMIC_ACQ_REL) == 1) method<void (*)(void *)>(s.ctrl,1)(s.ctrl);
    }
    s = {nullptr,nullptr,{0,0}};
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

static void start()
{
    registerAll(zm,staticIconWriter(zm),sceClibSnprintf);
    if (auto pictures = reinterpret_cast<AddPagePictures>(zm->getService ? zm->getService(PAGE_PICTURES) : nullptr)) pictures(pictureOfItem);
    service = static_cast<const ZeroMCrops *>(zm->getService ? zm->getService(ZEROM_CROPS_SERVICE) : nullptr);
    if (!service || service->version != 1 || service->bytes < sizeof(*service)) {
        service = nullptr;
        LOG("Install matching ZeroM for shared crops");
    }
}
static bool makeItem(int crop,bool seed)
{
    int id = seed ? farm::plantedOf(crop) : farm::produceOf(crop);
    auto item = service->makeItem(wsids::gameItem(id));
    if (!item) return false;
    char16_t name[40];
    itemIcon(crop,seed ? u"_seeds" : u"",name);
    setIconName(item,name);
    field<uint32_t>(item,ITEM_DESC_ID) = nameOf(id);
    field<uint32_t>(item,ITEM_USE_DESC_ID) = nameOf(id)+1;
    return registerItem(id,name,item);
}
static bool create()
{
    static_assert(farm::STAGES == 4 && farm::PER_BLOCK == 4,"Crop family layout");
    if (!service) return false;
    static char16_t names[farm::CROPS][4][40];
    for (int b = 0; b < farm::BLOCKS; ++b) {
        ZeroMPlant four[4] = {};
        for (int i = 0; i < 4; ++i) {
            int c = 4*b+i;
            auto &p = four[i];
            p.state = wsids::gameState(farm::keyOf(c,0));
            p.plant = wsids::gameItem(farm::plantedOf(c));
            p.produce = wsids::gameItem(farm::produceOf(c));
            p.name = farm::LIST[c].name;
            p.growth = growth::rules(farm::LIST[c]);
            for (int j = 0; j < 4; ++j) {
                plantIcon(c,j,names[c][j]);
                p.icons[j] = reinterpret_cast<const uint16_t *>(names[c][j]);
            }
        }
        char16_t name[] = u"zerom_crops_a";
        name[12] += b;
        if (auto err = service->family(wsids::gameBlock(farm::FIRST_BLOCK+b),
                                      reinterpret_cast<const uint16_t *>(name),four)) {
            LOG("crop family %d: %s",b,err);
            return false;
        }
    }
    int items = 0, wanted = 0;
    for (int c=0;c<farm::CROPS;++c) {
        ++wanted; items += makeItem(c,false);
        if (farm::LIST[c].seeds) { ++wanted; items += makeItem(c,true); }
    }
    made = items == wanted;
    LOG("crops: %d of %d items, %d blocks",items,wanted,int(farm::BLOCKS));
    return made;
}
static void creative()
{
    if (!made) return;
    for (int c = 0; c < farm::CROPS; ++c) creativeAdd(CREATIVE_FOOD,itemById(farm::produceOf(c)));
    for (int c = 0; c < farm::CROPS; ++c) if (farm::LIST[c].seeds) creativeAdd(CREATIVE_MATERIALS,itemById(farm::FIRST_SEED + c));
}
} // namespace crops
