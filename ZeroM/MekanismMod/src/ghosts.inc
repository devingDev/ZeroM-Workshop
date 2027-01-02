// Ghost items: an empty slot of a machine shows faintly what belongs there. Input, side slot and output always
// show the same recipe. With an ingredient in place the output shows what it will become. Only a picture: the
// menus, the server and the machine never see these stacks.
namespace ghosts {
struct Item { int id, aux, count; };
struct Set { Item in, second, out; };      // id 0: no hint
static const int BEAT_US = 1600000;        // one example after the other

// Not every recipe is worth a picture: these are shown while the slot is empty.
static bool showcase(const MRecipe &r)
{
    static const int ids[] = {IRON_ORE, GOLD_ORE, ORE_ITEM_ID, WHEAT, CARROT, IRON_INGOT, OSMIUM_CLUMP, COBBLESTONE, IRON_DUST, GOLD_DUST,
                              OSMIUM_DUST, STEEL_DUST, ENRICHED_IRON, INFUSED_ALLOY, OSMIUM_INGOT, IRON_SLURRY, GOLD_SLURRY, OSMIUM_SLURRY,
                              IRON_CLEAN_SLURRY, GOLD_CLEAN_SLURRY, OSMIUM_CLEAN_SLURRY, COAL, REDSTONE, DIAMOND};
    if (r.inId == COAL && r.inAux) return false;
    for (int id : ids) if (r.inId == id) return true;
    return false;
}
static Item infusion(int type, int amount)
{
    return type == INF_CARBON ? Item{COAL_COKE,0,1} : type == INF_REDSTONE ? Item{REDSTONE,0,amount > 10 ? 2 : 1} : type == INF_DIAMOND ? Item{ENRICHED_DIAMOND,0,1} : Item{};
}
// The first two jobs are consecutive. Let the same snapshot that writes
// the instructions choose the slot pictures, including between jobs.
static Set ovenExample(OvenStep step)
{
    switch (step) {
    case BAKE_COAL: case MAKING_COKE:
        return {{COAL,0,1},{},{COAL_COKE,0,1}};
    case MOVE_COKE: case ADD_COKE: case ADD_IRON: case MAKING_STEEL:
        return {{IRON_INGOT,0,1},{COAL_COKE,0,1},{STEEL_INGOT,0,1}};
    default:
        return {};          // clear the output or fix the input first
    }
}
static Set example(int type, const Slot &in, const Slot &second, unsigned beat, OvenStep step = BAKE_COAL)
{
    const int base = baseOf(type);
    switch (base) {
    case M_OVEN: return ovenExample(step);
    case M_CLOCHE: {
        Crop other{};
        const Crop *c = in.item ? cropOf(in,&other) : &CROPS[beat % (sizeof CROPS / sizeof *CROPS)];
        return c ? Set{{c->plant,0,1},{},{c->product,0,c->yield}} : Set{};
    }
    case M_FARM: return {{MOB_CARD,0,1},{BIO_FUEL,0,1},{}};
    case M_BIO: return {{},{BIO_FUEL,0,1},{}};
    case M_GENERATOR: return {{},{COAL,0,1},{}};
    case M_PRC: return {{BIO_FUEL,0,2},{},{SUBSTRATE,0,1}};
    case M_SEPARATOR: case M_FLUID_TANK: return {{WATER_BUCKET,0,1},{},{BUCKET,0,1}};
    case M_REACTOR: return {{FISSILE_FUEL,0,1},{WATER_BUCKET,0,1},{NUCLEAR_WASTE,0,1}};
    case M_BUILDER: return {{QUARRY_CARD,0,1},{},{COBBLESTONE,0,1}};
    case M_BARREL: return {{NUCLEAR_WASTE,0,1},{},{DECAY_CORE,0,1}};
    default: break;
    }
    const InfuseSource *source = base == M_INFUSE && second.item ? infuseSource(second.item,second.aux) : nullptr;
    int fits[24], n = 0;
    for (int i = 0; i < NUM_RECIPES && n < 24; ++i) {
        const MRecipe &r = RECIPES[i];
        if (r.type != base || !recipeUsable(i) || (source && r.inf != source->type)) continue;
        if (in.item ? in.item == recIn[i] && (r.inAux < 0 || r.inAux == in.aux) : showcase(r)) fits[n++] = i;
    }
    const bool burns = type == M_ENRICH || type == M_CRUSH || type == M_SMELT;
    Set s = {};
    if (n) {
        const MRecipe &r = RECIPES[fits[beat % unsigned(n)]];
        s = {{r.inId,r.inAux < 0 ? 0 : r.inAux,1},infusion(r.inf,r.infAmount),{r.outId,r.outAux,r.outCount}};
    }
    if (burns) s.second = {COAL,0,1};
    return s;
}
// What an empty slot of the menu shows. `lane` holds the first thing in each lane of a factory.
static Item hint(int type, int menuIndex, const Slot &in, const Slot &second, unsigned beat, OvenStep step = BAKE_COAL)
{
    if (menuIndex == SLOT_IN) return example(type,in,second,beat,step).in;
    if (menuIndex == SLOT_SECOND) return example(type,in,second,beat,step).second;
    if (menuIndex == SLOT_OUT) return example(type,in,second,beat,step).out;
    int k = menuIndex - MENU_EXTRA_FIRST;
    if (k >= 0 && k < upgradeSlotsOf(type)) return {UP_ITEM[k],0,1};
    if (!isFactory(type)) return {};
    if (k == LANE_IN) return example(type,Slot{},Slot{},beat).in;
    if (k >= LANE_OUT && k < LANE_OUT + lanesOf(type) && (in.item || k == LANE_OUT)) return example(type,in,Slot{},beat).out;
    return {};
}
}
