// The player can place an item directly or use Triangle. Keep both paths in
// sync. A factory input is a recipe slot, not spare inventory. Only the
// Smelter consults the game's furnace registry, and only on a recipe miss.
namespace menuInputs {
static bool plain(const Slot &s) { return s.item && s.count > 0 && !s.tagged; }
static int inputLimit(int type) { return type == M_CLOCHE || type == M_FARM ? 1 : 64; }

template<class CanSmelt>
static bool ingredient(int type, const Slot &s, CanSmelt canSmelt)
{
    if (!plain(s)) return false;
    int base = baseOf(type);
    switch (base) {
    case M_ENRICH: case M_CRUSH: case M_SMELT: case M_INFUSE:
        return recipeFor(base,s) >= 0 || (base == M_SMELT && canSmelt());
    case M_SEPARATOR: return s.item == itemById(WATER_BUCKET) && !s.aux;
    case M_CLOCHE: { Crop other{}; return cropOf(s,&other) != nullptr; }
    case M_FARM: return s.item == ourItem(MOB_CARD);
    case M_FLUID_TANK:
        return !s.aux && (s.item == itemById(BUCKET) || s.item == itemById(WATER_BUCKET));
    case M_OVEN:
        return !s.aux && (s.item == itemById(COAL) || s.item == itemById(IRON_INGOT));
    case M_REACTOR: return s.item == ourItem(FISSILE_FUEL) && !s.aux;
    case M_BUILDER: return s.item == ourItem(QUARRY_CARD) && !s.aux;
    case M_BARREL: return s.item == ourItem(NUCLEAR_WASTE) && !s.aux;
    case M_PRC: return s.item == ourItem(BIO_FUEL) && !s.aux;
    default: return chemical(base) && recipeFor(base,s) >= 0;
    }
}

static bool second(int type, const Slot &s)
{
    if (!plain(s)) return false;
    switch (type) {
    case M_GENERATOR: case M_ENRICH: case M_CRUSH: case M_SMELT:
        return fuelTicks(s) > 0;
    case M_INFUSE: return infuseSource(s.item,s.aux) != nullptr;
    case M_OVEN: return s.item == ourItem(COAL_COKE) && !s.aux;
    case M_BIO: case M_PRC: return s.item == ourItem(BIO_FUEL) && !s.aux;
    case M_REACTOR: return s.item == itemById(WATER_BUCKET) && !s.aux;
    case M_FARM: return (s.item == ourItem(BIO_FUEL) || s.item == ourItem(COAL_COKE)) && !s.aux;
    default: return chemical(type) && recipeFor(type,s) >= 0; // automation sample
    }
}

// A hopper reaches only the original three furnace positions. A sample
// configures a recipe. The player must choose it, even on automated lines.
template<class CanSmelt>
static bool automated(int type, int slot, const Slot &s, CanSmelt canSmelt)
{
    // The permanent planting stock is a sample. A hopper would fill the
    // whole slot without ever needing a second seed.
    if (slot == SLOT_IN) return type != M_CLOCHE && type != M_FARM && !isFactory(type) && ingredient(type,s,canSmelt);
    if (slot == SLOT_SECOND) return !chemical(type) && type != M_PRC && second(type,s);
    return false;
}

static int upgrade(int type, const Slot &s)
{
    if (!plain(s) || s.aux) return -1;
    for (int k = 0; k < upgradeSlotsOf(type); ++k)
        if (s.item == ourItem(UP_ITEM[k])) return k;
    return -1;
}

template<class CanSmelt>
static bool extra(int type, int k, const Slot &s, CanSmelt canSmelt)
{
    if (!plain(s) || type < 0 || k < 0 || k >= extraSlotsOf(type)) return false;
    if (k < NUM_UP) return k == upgrade(type,s);
    if (type == M_FARM) return k == FILTER_FIRST; // the drop to aim for
    if (k < LANE_IN) return true; // filter samples
    return isFactory(type) && k < LANE_IN + lanesOf(type) && ingredient(type,s,canSmelt);
}

// The first visible lane means "merge, then fill any free lane".
template<class CanSmelt>
static int destination(int type, const Slot &s, CanSmelt canSmelt)
{
    int k = upgrade(type,s);
    if (k >= 0) return MENU_EXTRA_FIRST + k;
    if (ingredient(type,s,canSmelt))
        return isFactory(type) ? MENU_EXTRA_FIRST + LANE_IN : SLOT_IN;
    return second(type,s) ? SLOT_SECOND : -1;
}
// Coal is an ingredient and a fuel. With something else in the centre it goes to the fuel slot.
static int orFuel(int type, int target, const Slot &s, const Slot &centre)
{
    const bool burns = type == M_ENRICH || type == M_CRUSH || type == M_SMELT;
    const bool taken = centre.item && (centre.item != s.item || centre.aux != s.aux);
    return target == SLOT_IN && burns && taken && second(type,s) ? int(SLOT_SECOND) : target;
}
}
