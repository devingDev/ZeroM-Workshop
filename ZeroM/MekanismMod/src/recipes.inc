#include "../../common/include/fruit_trees.h"
// ---- infusion types and materials ----
static const char *const INFUSE_NAMES[NUM_INF] = {"empty", "carbon", "redstone", "diamond"};
struct InfuseSource { int id, aux, type, amount; bool pull; };   // pull: the network tops the second slot up with it
static const InfuseSource INFUSE_SOURCES[] = {   // per type the enriched one first: the network prefers it
    {ENRICHED_CARBON, 0, INF_CARBON, 80, true}, {COAL_COKE, 0, INF_CARBON, 40, true},
    {COAL, 0, INF_CARBON, 10, true}, {COAL, 1, INF_CARBON, 10, true},
    {COAL_BLOCK, 0, INF_CARBON, 90, false},
    {ENRICHED_REDSTONE, 0, INF_REDSTONE, 80, true}, {REDSTONE, 0, INF_REDSTONE, 10, true},
    {REDSTONE_BLOCK, 0, INF_REDSTONE, 90, false},
    {ENRICHED_DIAMOND, 0, INF_DIAMOND, 80, true}, {DIAMOND, 0, INF_DIAMOND, 10, true},
};
static const InfuseSource *infuseSource(void *item, int aux)
{
    for (const InfuseSource &s : INFUSE_SOURCES)
        if (item && item == anyItem(s.id) && aux == s.aux)
            return &s;
    return nullptr;
}

// ---- recipes of the machines (item ids; Item* resolved in resolveRecipes) ----
// inAux -1 accepts any aux (wool colours, sandstone kinds). The Energized Smelter also smelts everything a furnace does.
struct MRecipe { int type, inId, inAux, outId, outAux, outCount, inf, infAmount; };
static const MRecipe RECIPES[] = {
    // Each downstream stage is one-to-one. Only raw ore sets the multiplier.
#define METAL_CHAIN(metal, ore, data) \
    {M_DISSOLVE, ore, data, metal##_SLURRY, 0, 5, 0, 0}, \
    {M_WASH, metal##_SLURRY, 0, metal##_CLEAN_SLURRY, 0, 1, 0, 0}, \
    {M_CRYSTAL, metal##_CLEAN_SLURRY, 0, metal##_CRYSTAL, 0, 1, 0, 0}, \
    {M_INJECT, metal##_CRYSTAL, 0, metal##_SHARD, 0, 1, 0, 0}, \
    {M_INJECT, ore, data, metal##_SHARD, 0, 4, 0, 0}, \
    {M_PURIFY, metal##_SHARD, 0, metal##_CLUMP, 0, 1, 0, 0}, \
    {M_PURIFY, ore, data, metal##_CLUMP, 0, 3, 0, 0}, \
    {M_CRUSH, metal##_CLUMP, 0, metal##_DIRTY_DUST, 0, 1, 0, 0}, \
    {M_ENRICH, metal##_DIRTY_DUST, 0, metal##_DUST, 0, 1, 0, 0}
    METAL_CHAIN(IRON, IRON_ORE, 0),
    METAL_CHAIN(GOLD, GOLD_ORE, 0),
    METAL_CHAIN(OSMIUM, ORE_ITEM_ID, V_ORE),
#undef METAL_CHAIN
    {M_ENRICH, ORE_ITEM_ID, V_ORE, OSMIUM_DUST, 0, 2, 0, 0},
    {M_ENRICH, ORE_ITEM_ID, V_URANIUM, FISSILE_FUEL, 0, 2, 0, 0},
    // Bio Fuel (Crusher): plants
    {M_CRUSH, 295, 0, BIO_FUEL, 0, 1, 0, 0},    // wheat seeds
    {M_CRUSH, 296, 0, BIO_FUEL, 0, 4, 0, 0},    // wheat
    {M_CRUSH, 338, 0, BIO_FUEL, 0, 2, 0, 0},    // sugar cane
    {M_CRUSH, 391, 0, BIO_FUEL, 0, 2, 0, 0},    // carrot
    {M_CRUSH, 392, 0, BIO_FUEL, 0, 2, 0, 0},    // potato
    {M_CRUSH, 260, 0, BIO_FUEL, 0, 2, 0, 0},    // apple
    {M_CRUSH, 360, 0, BIO_FUEL, 0, 1, 0, 0},    // melon slice
    {M_CRUSH, 361, 0, BIO_FUEL, 0, 1, 0, 0},    // pumpkin seeds
    {M_CRUSH, 362, 0, BIO_FUEL, 0, 1, 0, 0},    // melon seeds
    {M_CRUSH, 6, -1, BIO_FUEL, 0, 2, 0, 0},     // saplings
    {M_CRUSH, 18, -1, BIO_FUEL, 0, 1, 0, 0},    // leaves
    {M_CRUSH, 81, 0, BIO_FUEL, 0, 2, 0, 0},     // cactus
    {M_CRUSH, PUMPKIN, 0, BIO_FUEL, 0, 4, 0, 0},
    {M_CRUSH, CARVED_PUMPKIN, 0, BIO_FUEL, 0, 4, 0, 0},
    {M_CRUSH, 434, 0, BIO_FUEL, 0, 2, 0, 0},    // beetroot
    {M_CRUSH, 435, 0, BIO_FUEL, 0, 1, 0, 0},    // beetroot seeds
    // the Kitchen's crops, then their seeds
#define FRUIT(c) {M_CRUSH, farm::produceOf(c), 0, BIO_FUEL, 0, 2, 0, 0}
#define SEEDS(c) {M_CRUSH, farm::plantedOf(c), 0, BIO_FUEL, 0, 1, 0, 0}
    FRUIT(0), FRUIT(1), FRUIT(2), FRUIT(3), FRUIT(4), FRUIT(5), FRUIT(6), FRUIT(7),
    FRUIT(8), FRUIT(9), FRUIT(10), FRUIT(11), FRUIT(12), FRUIT(13), FRUIT(14), FRUIT(15),
    SEEDS(0), SEEDS(3), SEEDS(4), SEEDS(5), SEEDS(8), SEEDS(9), SEEDS(10), SEEDS(11),
    FRUIT(16), FRUIT(17), FRUIT(18), FRUIT(19),                       // orange, lemon, banana, cherries
    {M_CRUSH, fruits::BLOCK + 0x300, -1, BIO_FUEL, 0, 2, 0, 0},          // their saplings
#undef FRUIT
#undef SEEDS
    {M_ENRICH, IRON_ORE, 0, IRON_DUST, 0, 2, 0, 0},
    {M_ENRICH, GOLD_ORE, 0, GOLD_DUST, 0, 2, 0, 0},
    {M_ENRICH, COAL_ORE, 0, COAL, 0, 2, 0, 0},
    {M_ENRICH, DIAMOND_ORE, 0, DIAMOND, 0, 2, 0, 0},
    {M_ENRICH, REDSTONE_ORE, 0, REDSTONE, 0, 12, 0, 0},
    {M_ENRICH, LAPIS_ORE, 0, DYE, 4, 12, 0, 0},
    {M_ENRICH, EMERALD_ORE, 0, EMERALD, 0, 2, 0, 0},
    {M_ENRICH, QUARTZ_ORE, 0, QUARTZ, 0, 6, 0, 0},
    {M_ENRICH, ANCIENT_DEBRIS, 0, NETHERITE_SCRAP, 0, 2, 0, 0},   // with NetheriteMod
    {M_ENRICH, COAL, 0, ENRICHED_CARBON, 0, 1, 0, 0},
    {M_ENRICH, COAL, 1, ENRICHED_CARBON, 0, 1, 0, 0},           // charcoal
    {M_ENRICH, REDSTONE, 0, ENRICHED_REDSTONE, 0, 1, 0, 0},
    {M_ENRICH, DIAMOND, 0, ENRICHED_DIAMOND, 0, 1, 0, 0},
    {M_ENRICH, MOSSY_COBBLESTONE, 0, COBBLESTONE, 0, 1, 0, 0},
    {M_ENRICH, STONE_BRICKS, 1, STONE_BRICKS, 0, 1, 0, 0},      // mossy stone bricks
    {M_CRUSH, OSMIUM_INGOT, 0, OSMIUM_DUST, 0, 1, 0, 0},
    {M_CRUSH, IRON_INGOT, 0, IRON_DUST, 0, 1, 0, 0},
    {M_CRUSH, GOLD_INGOT, 0, GOLD_DUST, 0, 1, 0, 0},
    {M_CRUSH, STEEL_INGOT, 0, STEEL_DUST, 0, 1, 0, 0},
    {M_CRUSH, STONE, 0, COBBLESTONE, 0, 1, 0, 0},
    {M_CRUSH, COBBLESTONE, 0, GRAVEL, 0, 1, 0, 0},
    {M_CRUSH, GRAVEL, 0, SAND, 0, 1, 0, 0},
    {M_CRUSH, GLOWSTONE, 0, GLOWSTONE_DUST, 0, 4, 0, 0},
    {M_CRUSH, WOOL, -1, STRING, 0, 4, 0, 0},
    {M_CRUSH, BLAZE_ROD, 0, BLAZE_POWDER, 0, 4, 0, 0},
    {M_CRUSH, SANDSTONE, -1, SAND, 0, 2, 0, 0},
    {M_CRUSH, QUARTZ_BLOCK, -1, QUARTZ, 0, 4, 0, 0},
    {M_SMELT, OSMIUM_DUST, 0, OSMIUM_INGOT, 0, 1, 0, 0},
    {M_SMELT, IRON_DUST, 0, IRON_INGOT, 0, 1, 0, 0},
    {M_SMELT, GOLD_DUST, 0, GOLD_INGOT, 0, 1, 0, 0},
    {M_SMELT, STEEL_DUST, 0, STEEL_INGOT, 0, 1, 0, 0},
    {M_INFUSE, IRON_INGOT, 0, ENRICHED_IRON, 0, 1, INF_CARBON, 10},
    {M_INFUSE, ENRICHED_IRON, 0, STEEL_DUST, 0, 1, INF_CARBON, 10},
    {M_INFUSE, IRON_INGOT, 0, INFUSED_ALLOY, 0, 1, INF_REDSTONE, 10},
    {M_INFUSE, INFUSED_ALLOY, 0, REINFORCED_ALLOY, 0, 1, INF_DIAMOND, 20},
    {M_INFUSE, OSMIUM_INGOT, 0, BASIC_CIRCUIT, 0, 1, INF_REDSTONE, 20},
};
static const int NUM_RECIPES = sizeof RECIPES / sizeof RECIPES[0];
static void *recIn[NUM_RECIPES], *recOut[NUM_RECIPES];
// Store one-based recipe numbers so zero always terminates a bucket.
// Walk backwards while indexing to preserve the first matching infusion.
static_assert(NUM_RECIPES <= UINT8_MAX, "widen recipe links");
static uint8_t recipeHead[128], recipeNext[NUM_RECIPES];
static unsigned recipeBucket(int type, const void *item)
{
    return zitems::itemBucket(item) ^ ((unsigned(type) * 17) & 127u);
}
static void resolveRecipes()
{
    for (auto &head : recipeHead) head = 0;
    for (int i = NUM_RECIPES-1; i >= 0; --i) {
        recIn[i] = anyItem(RECIPES[i].inId);
        recOut[i] = anyItem(RECIPES[i].outId);
        uint8_t &head = recipeHead[recipeBucket(RECIPES[i].type,recIn[i])];
        recipeNext[i] = head;
        head = uint8_t(i+1);
    }
}
static bool recipeUsable(int i) { return recIn[i] && recOut[i]; }
// the recipe of machine `type` for an input (the Infuser: with infusion type inf; INF_NONE = the first one)
static int recipeFor(int type, const Slot &in, int inf = INF_NONE)
{
    if (!in.item) return -1;
    for (int i = recipeHead[recipeBucket(type,in.item)]-1; i >= 0; i = recipeNext[i]-1)
        if (RECIPES[i].type == type && recipeUsable(i) && in.item == recIn[i] && (RECIPES[i].inAux < 0 || in.aux == RECIPES[i].inAux) &&
            (inf == INF_NONE || RECIPES[i].inf == inf))
            return i;
    return -1;
}
struct Fuel { int id, aux, ticks; };
static const Fuel FUELS[] = {{COAL, 0, 1600}, {COAL, 1, 1600}, {COAL_BLOCK, 0, 16000}, {BLAZE_ROD, 0, 2400}};
static int fuelTicks(const Slot &s)
{
    for (const Fuel &f : FUELS)
        if (s.item && s.item == itemById(f.id) && s.aux == f.aux)
            return f.ticks;
    return 0;
}
