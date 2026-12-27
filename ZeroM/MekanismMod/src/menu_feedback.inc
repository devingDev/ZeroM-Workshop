// The menu keeps the original furnace inventory order even when it only
// draws the two bucket slots, or just the fuel slot. Give every visible
// slot a short caption and recover older contents before hiding a slot.
namespace feedback {
struct Captions {
    const char *input, *second, *output;

    unsigned hidden() const
    {
        return (!input << SLOT_IN) | (!second << SLOT_SECOND) | (!output << SLOT_OUT);
    }
};
static Captions captions(int type)
{
    if (chemical(type)) return {"Input","Filter","Output"};
    switch (type) {
    case M_OVEN: return {"Input","Coke","Output"};
    case M_CLOCHE: return {"Plant",nullptr,"Crop"};
    case M_FARM: return {"Card","Fuel",nullptr};
    case M_ENRICH: case M_CRUSH: case M_SMELT: return {"Input","Fuel","Output"};
    case M_INFUSE: return {"Input","Infuse","Output"};
    case M_BIO: return {nullptr,"Bio Fuel",nullptr};
    case M_GENERATOR: return {nullptr,"Fuel",nullptr};
    case M_PRC: return {"Bio Fuel","Filter","Substrate"};
    case M_SEPARATOR: return {"Water",nullptr,"Bucket"};
    case M_REACTOR: return {"Fuel","Water","Waste"};
    case M_BUILDER: return {"Card",nullptr,"Mined"};
    case M_BARREL: return {"Waste",nullptr,"Core"};
    case M_FLUID_TANK: return {"Bucket",nullptr,"Output"};
    default: return {};
    }
}

static bool needsRecovery(int type, void *container)
{
    unsigned hidden = captions(type).hidden();
    for (int i = 0; i < 3; ++i)
        if ((hidden & (1u << i)) && readSlot(container,i).item)
            return true;
    return false;
}

// A material in the left slot is still a stack. The three gauges count
// only the material dissolved when a matching powered job starts.
static const char *infusionTip(void *c, const Tank &tank, bool hasPower)
{
    Slot material = readSlot(c,SLOT_SECOND), in = readSlot(c,SLOT_IN);
    const InfuseSource *src = infuseSource(material.item,material.aux);
    if (in.tagged || material.tagged || (material.item && !src)) return "Check input";
    if (!in.item) {
        if (!src) return nullptr;
        if (src->type == INF_REDSTONE) return "Add osmium/iron";
        if (src->type == INF_DIAMOND) return "Add alloy";
        return "Add iron";
    }
    if (src && recipeFor(M_INFUSE,in,src->type) < 0) return "Check pairing";
    if (src && !hasPower) return "Needs power";
    if (!src && infuserRecipe(c,in,&tank) < 0) return "Infuse on left";
    return nullptr;
}

static const char *powerHint(int routes)
{
    return !(routes & PIPE_RF) ? "Connect RF" : nullptr;
}

// Explain which path is missing and which one already works.
struct GasLink { const char *action, *detail; };
static GasLink gasLink(int routes)
{
    switch (routes & (PIPE_RF | PIPE_GAS)) {
    case PIPE_RF: return {"Connect a gas tank", "RF connected"};
    case PIPE_GAS: return {"Connect RF", "Gas connected"};
    case 0: return {"Link RF and gas", "Cube + gas tank"};
    default: return {};
    }
}

// A generator with no room on the grid keeps its next item in the slot.
// A disconnected generator can also have a full stack ready to burn.
static const char *fuelHint(int type, const Slot &fuel, bool lava)
{
    if (fuel.item)
        return menuInputs::second(type,fuel) ? "Fuel ready" : "Check fuel";
    if (lava && type == M_GENERATOR) return "Lava heat";
    return type == M_BIO ? "Add Bio Fuel" : "Add fuel or lava";
}

// Native Triangle prompts. The generic furnace assumes coal always goes
// to its fuel slot. The Workshop oven and Enrichment Chamber cook it.
enum MoveTip { NONE = -1, QUICK = 13, INGREDIENT = 14, FUEL = 15 };
static int moveTip(int type, int destination)
{
    if (destination < 0) return NONE;
    if (destination == SLOT_IN || destination == MENU_EXTRA_FIRST + LANE_IN) return INGREDIENT;
    if (destination == SLOT_SECOND && (type == M_GENERATOR || type == M_BIO ||
        type == M_ENRICH || type == M_CRUSH || type == M_SMELT)) return FUEL;
    return QUICK;
}
}
