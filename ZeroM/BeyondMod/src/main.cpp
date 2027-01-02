#define ZEROM_WORKSHOP_RUNTIME 1
// Beyond: a rocket to the Moon and Mars, and dreams. EU 1.84.
#include <psp2/kernel/clib.h>
#include <psp2/kernel/modulemgr.h>
#include <stdint.h>
#include <stdlib.h>   // menuitems.h uses malloc/realloc
#include "gamemod.h"
#include "zerom_items.h"
#include "zerom_workshop_keys.h"
#include "static_icons.h"

extern "C" void *memset(void *d, int c, size_t n) { return sceClibMemset(d,c,n); }
extern "C" void *memcpy(void *d, const void *s, size_t n) { return sceClibMemcpy(d,s,n); }
#define LOG(fmt, ...) sceClibPrintf("[Beyond] " fmt "\n", ##__VA_ARGS__)

#include "things.h"
#include "register.h"
#include "engine.h"
#include "blocks.inc"
#include "world.inc"
#include "sky.inc"
#include "travel.inc"
#include "torch.inc"

static GameModInfo gameModInfo = {1,(char *)"Beyond",(char *)"ZeroM",nullptr};
static GameMod gameMod;
using namespace zitems;

// ---- recipes: the same stand in the journal, MekanismMod/src/workshop_recipe_data.h ----
static void addRecipes()
{
    using namespace beyond;
    typedef void (*Add)(void *, void *, const char16_t *, ...);
    void *recipes = *static_cast<void **>(gameData(RECIPES));
    void *diamond = itemById(264), *leather = itemById(334), *feather = itemById(288), *plate = itemById(311),
         *stick = itemById(280), *gold = itemById(266), *titanium = itemById(TITANIUM), *ember = itemById(EMBER);
    if (!recipes || !diamond || !leather || !feather || !plate || !stick || !gold || !titanium || !ember) { LOG("recipes not added"); return; }
    auto stack = [](void *item) { void *s = gameNew(STACK_SIZE); if (s) gameFn<void *(*)(void *, void *, int, int)>(STACK_CTOR)(s,item,1,0); return s; };
    auto column = [](void *like, int other) { const int own = field<int>(like,ITEM_BASE_TYPE); return own ? own : other; };
    const Add shaped = gameFn<Add>(ADD_SHAPED);
    int made = 0;
    if (void *wings = itemById(443)) { ++made; shaped(recipes,stack(wings),u"ssscicicicigb",u"TDT",u"TLT",u"F F",(int)u'T',titanium,(int)u'D',diamond,(int)u'L',leather,(int)u'F',feather,(int)u'A',column(plate,30)); }
    if (void *rod = itemById(369)) { ++made; shaped(recipes,stack(rod),u"sscicigb",u"E",u"S",(int)u'E',ember,(int)u'S',stick,(int)u'D',column(gold,31)); }
    gameFn<void (*)(void *)>(BUILD_LISTS)(recipes);
    LOG("%d recipes",made);
}
static void starRecipe(void *)
{
    using namespace beyond;
    typedef void (*Add)(void *, void *, const char16_t *, ...);
    void *recipes = *static_cast<void **>(gameData(RECIPES)), *core = itemById(STAR_CORE), *titanium = itemById(TITANIUM), *panels = itemById(itemOfBlock(ZM_BLOCK_WORKSHOP));
    if (!recipes || !core || !titanium || !panels) return;
    auto many = [](void *item, int count, int data) {
        void *made = item ? gameNew(STACK_SIZE) : nullptr;
        if (made) gameFn<void *(*)(void *, void *, int, int)>(STACK_CTOR)(made,item,count,data);
        return made;
    };
    void *ores = itemById(1048), *elite = many(panels,1,12), *titan = many(panels,1,13), *star = many(panels,1,9), *pack = many(ores,1,5), *nine = many(titanium,9,0);
    if (!elite || !titan || !star || !pack || !nine) return;
    gameFn<Add>(ADD_SHAPED)(recipes,pack,u"ssscig",u"###",u"###",u"###",(int)u'#',titanium,(int)u'D');      // Block of Titanium
    gameFn<Add>(ADD_SHAPED)(recipes,nine,u"sczgb",u"#",(int)u'#',pack,(int)u'D',31);
    gameFn<Add>(ADD_SHAPED)(recipes,titan,u"sczczgb",u"PBP",(int)u'P',elite,(int)u'B',pack,(int)u'A',30);
    gameFn<Add>(ADD_SHAPED)(recipes,star,u"ssciczgb",u"C",u"P",(int)u'C',core,(int)u'P',titan,(int)u'A',30);
    // Match the native block ingredients by any facing, like the Crusher
    // and Jack-O-Lantern. An 'i' argument would force the item data to 0.
    void *steel = itemById(1104), *circuit = itemById(ADVANCED_CIRCUIT);
    void *crystal = itemById(1139);   // Osmium Crystal: the 5x line comes first
    void *piston = many(itemById(33),1,-1), *drill = many(panels,1,10);
    if (steel && circuit && piston && crystal && drill) {
        gameFn<Add>(ADD_SHAPED)(recipes,drill,u"sssciciciczcigb",u"SCS",u"TPT",u"KSK",(int)u'S',steel,(int)u'C',circuit,(int)u'T',titanium,(int)u'P',piston,(int)u'K',crystal,(int)u'A',30);
    }
    // The rocket and its fuel need MekanismMod's machines: a first flight is something to work for.
    void *furnace = stateOf(61 << 4 | 2), *oven = furnace ? method<void *(*)(void *)>(furnace,STATE_BLOCK)(furnace) : nullptr, *glass = itemById(20), *cart = itemById(328), *casing = itemById(1114),
         *bio = itemById(1118), *substrate = itemById(1141), *coke = itemById(1142), *rocket = gameNew(STACK_SIZE), *fuel = gameNew(STACK_SIZE), *metal = ores, *block = gameNew(STACK_SIZE);
    if (steel && circuit && oven && glass && cart && casing && bio && substrate && coke && rocket && fuel && metal && block && itemById(ROCKET) && itemById(ROCKET_FUEL)) {
        gameFn<void *(*)(void *, void *, int, int)>(STACK_CTOR)(rocket,itemById(ROCKET),1,0);
        gameFn<void *(*)(void *, void *, int, int)>(STACK_CTOR)(fuel,itemById(ROCKET_FUEL),1,0);
        gameFn<void *(*)(void *, void *, int, int)>(STACK_CTOR)(block,metal,1,4);        // Block of Steel
        const int own = field<int>(cart,ITEM_BASE_TYPE);
        gameFn<Add>(ADD_SHAPED)(recipes,rocket,u"ssscicicictczgb",u" G ",u"CAC",u"BFB",(int)u'G',glass,(int)u'C',casing,(int)u'A',circuit,(int)u'F',oven,(int)u'B',block,(int)u'V',own ? own : 52);
        gameFn<Add>(ADD_SHAPED)(recipes,fuel,u"ssscicicicigb",u"BUB",u"BKB",u"BSB",(int)u'B',bio,(int)u'U',substrate,(int)u'K',coke,(int)u'S',steel,(int)u'A',30);
    } else LOG("no rocket recipe: MekanismMod is missing");
    void *torch = itemById(50), *torchInput = many(torch,1,-1);
    void *big = many(itemById(itemOfBlock(ZM_BLOCK_BEYOND_TALL)),1,TORCH);
    if (big && torchInput && steel && coke) {
        const int own = field<int>(torch,ITEM_BASE_TYPE);
        gameFn<Add>(ADD_SHAPED)(recipes,big,u"sssczcicigb",u"TCT",u"TST",u" S ",(int)u'T',torchInput,(int)u'C',coke,(int)u'S',steel,(int)u'D',own ? own : 31);
    }
    gameFn<void (*)(void *)>(BUILD_LISTS)(recipes);
    LOG("star panel, drill, rocket and fuel recipes");
}
static void onItemsReady(void *)
{
    using namespace beyond;
    if (itemById(CHEESE_SLICE) || !createBlocks()) return;
    int made = 0;
    for (int id = CHEESE_SLICE; id < ITEM_END; ++id) {
        void *item;
        if (id == CHEESE_SLICE) {
            if (!(item = gameNew(0x90))) continue;
            sceClibMemset(item,0,0x90);
            gameFn<void *(*)(void *, int, float, bool)>(FOOD_CTOR)(item,5,0.6f,false);
        } else item = id == GRAVITY_BOOTS ? makeBoots() : newItem();
        if (!item) continue;
        char16_t icon[40];
        wide(icon,"zerom_b_",PICTURE_NAMES[ITEMS[id - CHEESE_SLICE].picture]);
        setIconName(item,icon);
        field<uint32_t>(item,ITEM_DESC_ID) = itemNameId(id);
        field<uint32_t>(item,ITEM_USE_DESC_ID) = itemNameId(id) + 1;
        if (id >= UMBRELLA && id != STAR_CORE && id != STAR_MAP && id != ROCKET_FUEL) field<int>(item,ITEM_MAX_STACK) = 1;
        if (id == BLASTER) field<int>(item,ITEM_MAX_DAMAGE) = BLASTER_SHOTS;
        if (id == RED_KEY || id == ROCKET || id == BLASTER || id == STAR_MAP) if (void **t = copyVtable(itemVtable(),ITEM_VTABLE_SLOTS)) {
            if (id == ROCKET) t[ITEM_USE_ON] = reinterpret_cast<void *>(placeRocket);
            else { t[ITEM_CAN_USE] = reinterpret_cast<void *>(canUse); t[ITEM_USE] = reinterpret_cast<void *>(id == BLASTER ? useBlaster : id == STAR_MAP ? useMap : useKey); }
            field<void **>(item,0) = t;
        }
        made += registerItem(id,icon,item);
    }
    aliens::ready();
    warden::ready();
    LOG("%d of %d items",made,ITEM_END - CHEESE_SLICE);
    addRecipes();
    // Queue the space tiers after the creative callbacks registered at
    // startup. Mekanism adds the first three solar panels in its callback.
    // Only the first item registration adds recipes, even after a reload.
    if (zitems::zm->onCreativeReady(starRecipe,nullptr) < 0) LOG("no room for space recipes");
}
static void onCreativeReady(void *)
{
    using namespace beyond;
    if (void *b = itemById(itemOfBlock(ZM_BLOCK_BEYOND))) for (int i = 0; i < KINDS; ++i) creativeAdd(CREATIVE_BUILDING,b,i);
    if (void *b = itemById(itemOfBlock(ZM_BLOCK_BEYOND_TALL))) for (int i = CRATE; i <= TORCH; ++i) if (i != ALTAR) creativeAdd(CREATIVE_BUILDING,b,i);
    for (int id = CHEESE_SLICE; id < ITEM_END; ++id) if (void *item = itemById(id)) creativeAdd(id == CHEESE_SLICE ? CREATIVE_FOOD : id < UMBRELLA || id == STAR_CORE || id == ROCKET_FUEL ? CREATIVE_MATERIALS : CREATIVE_TOOLS,item);
}
static void startFunction(ZeroMData *data)
{
    using namespace beyond;
    if (data->apiVersion < 9 || !data->hookGameFunction) { LOG("needs ZeroM with mod API v9; found v%u",(unsigned)data->apiVersion); return; }
    zitems::init(data);
    if (!wsids::numbers) { LOG("Missing Workshop ID service"); return; }
    registerAll(data,staticIconWriter(data));
    renderRef = data->hookGameFunction(RENDER,reinterpret_cast<const void *>(render));
    installWorld();
    installSky();
    installTravel();
    torch::install();
    if (auto pictures = reinterpret_cast<AddPagePictures>(data->getService ? data->getService(PAGE_PICTURES) : nullptr)) pictures(pictureOf);
    data->onItemsReady(onItemsReady,nullptr);
    data->onCreativeReady(onCreativeReady,nullptr);
}

extern "C" {
int module_start(SceSize, const void *)
{
    gameMod.tabs = nullptr;
    gameMod.tab_count = 0;
    workshop_keys::beyond(&gameModInfo);
    gameMod.gameModInfo = &gameModInfo;
    gameMod.startFunction = startFunction;
    return SCE_KERNEL_START_SUCCESS;
}
int module_stop(SceSize, const void *) { return SCE_KERNEL_STOP_SUCCESS; }
int _start(SceSize, const void *) __attribute__((weak, alias("module_start")));
GameMod *getGameMod() { return &gameMod; }
}
