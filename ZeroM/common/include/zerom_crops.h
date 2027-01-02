#pragma once
#include <stdint.h>

/* ZeroM crop service v1. All numbers are the actual game IDs resolved at
 * startup. A plant owns four adjacent states in a reserved family. The
 * low two bits are the growth stage. Reserve the entire family first.
 * Strings and icon names must remain valid until unload. */
#define ZEROM_CROPS_SERVICE "zerom.crops.v1"
enum ZeroMCropOptions {
    ZC_GRASS = 1, ZC_MEAL = 2, ZC_FORTUNE = 4, ZC_WET = 8,
    ZC_PICK = 16, ZC_CLOCHE = 32, ZC_MISSING = 64
};
enum ZeroMCropEvent { ZC_EARLY = 0, ZC_RIPE = 1, ZC_USE = 2 };
typedef struct ZeroMYield {
    uint8_t fruitMin, fruitMax, seedMin, seedMax;
} ZeroMYield;
typedef struct ZeroMGrowth {
    ZeroMYield drops[3]; /* gross yield before paying the replant cost */
    uint8_t flags, cost, light, interval; /* random tick divisor, 28 = wheat pace */
    uint8_t shape, hunger, saturation, reserved; /* 1 cross or 6 rows, food points, tenths */
} ZeroMGrowth;
typedef struct ZeroMPlant {
    int state, plant, produce; /* state at stage zero. plant == produce for edible starts */
    const char *name;
    const uint16_t *icons[4]; /* registered block atlas names, sprout to ripe */
    ZeroMGrowth growth;
} ZeroMPlant;

typedef struct ZeroMCrops {
    uint32_t version, bytes;
    /* During onItemsReady or the final items pass. Supply 4 entries.
     * Leave unused entries zero. Returns NULL on success, or a diagnostic.
     * The service copies the entries, borrowing the strings. */
    const char *(*family)(int block, const uint16_t *internalName, const ZeroMPlant *plants);
    /* Build a seed or produce for the registered crop. Call before registering
     * that item and only for an ID owned by your plugin. Set its icon and name
     * and register it as usual. A produce item may also be supplied elsewhere. */
    void *(*makeItem)(int id);
    const ZeroMPlant *(*byState)(int state);
    const ZeroMPlant *(*bySeed)(int id);
    /* Optional harvesting integration. Leave unset for single-plant use.
     * The group handler returns the number of plants picked and calls pick
     * for each ripe shared plant. Arguments are Level, Pos, ServerPlayer. */
    int (*onHarvest)(int (*enabled)(void), int (*group)(void *,const void *,void *));
    int (*pick)(void *level,const void *pos,void *player);
} ZeroMCrops;

#ifdef __cplusplus
namespace zgrow {
enum { STAGES = 4, RIPE = 3, GRASS_CHANCE = 9, MIN_INTERVAL = 4, MAX_INTERVAL = 112 };
inline ZeroMGrowth defaults(bool seeds)
{
    ZeroMGrowth g = {};
    g.flags = ZC_GRASS | ZC_MEAL | ZC_FORTUNE | ZC_PICK | ZC_CLOCHE;
    g.cost = 1;
    g.light = 9;
    g.interval = 28;
    g.shape = 1;
    g.drops[ZC_EARLY] = seeds ? ZeroMYield{0,0,1,1} : ZeroMYield{1,1,0,0};
    g.drops[ZC_RIPE] = g.drops[ZC_USE] = seeds ? ZeroMYield{1,2,1,2} : ZeroMYield{2,4,0,0};
    return g;
}

inline const char *check(const ZeroMGrowth &g, bool seeds)
{
    if (g.reserved || (g.flags & ~63) || (g.shape != 1 && g.shape != 6)) return "Unknown crop options";
    if (g.light > 15 || g.interval < MIN_INTERVAL || g.interval > MAX_INTERVAL) return "Bad light or speed";
    if (g.hunger > 20 || g.saturation > 10 || (!g.hunger && g.saturation)) return "Invalid raw food";
    if (g.cost > 8 || (!(g.flags & ZC_PICK) && g.cost)) return "Invalid replant cost";
    for (int i=0; i<3; ++i) {
        const ZeroMYield &d = g.drops[i];
        if (d.fruitMax > 32 || d.seedMax > 32 || d.fruitMin > d.fruitMax || d.seedMin > d.seedMax)
            return "Drop ranges must be 0 to 32";
        if (!seeds && d.seedMax) return "Produce is the seed";
        if (i == ZC_EARLY && (d.fruitMax + d.seedMax > 1 || (seeds && d.fruitMax)))
            return "Early break can only refund one start";
        if (i == ZC_RIPE && (!d.fruitMin || (seeds ? !d.seedMin : d.fruitMin < 2)))
            return "Ripe break must give food and a start";
        if (i == ZC_USE && (g.flags & ZC_PICK) &&
            ((seeds ? d.seedMin : d.fruitMin) < g.cost || d.fruitMin <= (seeds ? 0 : g.cost)))
            return "Need produce after replanting";
    }
    return nullptr;
}
inline int rollOf(float speed, int interval = 28)
{
    if (speed <= 0) return interval;
    return speed >= interval ? 1 : int(float(interval) / speed);
}
inline int fed(int stage, int steps) { return stage + steps > RIPE ? int(RIPE) : stage + steps; }
inline bool growing(const ZeroMGrowth &g,int stage,int light,bool wet)
{
    return stage < RIPE && light >= g.light && (wet || !(g.flags & ZC_WET));
}
inline bool canPick(const ZeroMPlant *crop,int state)
{
    return crop && (state & 3) == RIPE && (crop->growth.flags & ZC_PICK);
}
struct Drops { int produce, seeds; };
template<class Roll> inline Drops drops(const ZeroMGrowth &g,bool seeds,int event,int fortune,Roll roll)
{
    if (unsigned(event) > ZC_USE || (g.flags & ZC_MISSING) || (event == ZC_USE && !(g.flags & ZC_PICK))) return {0,0};
    const ZeroMYield &d = g.drops[event];
    const int paid = event == ZC_USE ? g.cost : 0;
    const int bonus = event != ZC_EARLY && (g.flags & ZC_FORTUNE) && fortune > 0
                    ? roll((fortune > 3 ? 3 : fortune)+1) : 0;
    int fruit = d.fruitMin + (d.fruitMin < d.fruitMax ? roll(d.fruitMax-d.fruitMin+1) : 0) + bonus;
    int seed = d.seedMin + (d.seedMin < d.seedMax ? roll(d.seedMax-d.seedMin+1) : 0);
    return {fruit - (seeds ? 0 : paid), seed - (seeds ? paid : 0)};
}
} // namespace zgrow
#endif
