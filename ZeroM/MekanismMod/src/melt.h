#pragma once
#include <stdint.h>
#include "../../KitchenMod/src/metals.h"
// What happens inside the Big Smeltery: metals melt into one tank, mix by themselves as soon as all parts of an alloy
// are in it, and are cast into ingots and tool parts. One unit is one ingot or one other thing. No game calls.
namespace melt {
// Numbers of what can be in the tank. Save data: metals keep their place in tinker::METALS, the others start at EXTRA.
enum { METALS = tinker::METAL_COUNT, EXTRA = 16, BLAZE = EXTRA, SLIME, MELON, EMBER, KINDS, LAYERS = 5, CAPACITY = 32, NOTHING = -1 };
static_assert(METALS <= EXTRA, "numbers in the save");
struct Thing { short item; const char *name; uint32_t color; };
static constexpr uint32_t COLOR[] = {0xff8a3c,0xffd23e,0x9fd6e6,0xb4b8c4,0xe8401c,0xf59a86,0x52cf9a,0xcfe0f2,0xc22a4a};    // molten metals, also in tools/smeltery_art.py
static_assert(sizeof COLOR / sizeof *COLOR == METALS, "a colour for every metal");
static constexpr Thing EXTRAS[] = {{377,"Blaze Powder",0xffb020}, {341,"Slimeball",0x6fc05c}, {382,"Glistering Melon",0xe86a50}, {1382,"Ember",0xd8542c}};
static bool valid(int k) { return (k >= 0 && k < METALS) || (k >= EXTRA && k < KINDS); }
static bool metal(int k) { return k >= 0 && k < METALS; }
static int itemOf(int k) { return metal(k) ? tinker::METALS[k].ingot : EXTRAS[k - EXTRA].item; }
static const char *nameOf(int k) { return metal(k) ? tinker::METALS[k].name : EXTRAS[k - EXTRA].name; }
static uint32_t colorOf(int k) { return metal(k) ? COLOR[k] : EXTRAS[k - EXTRA].color; }
static int kindOf(int item)                                     // NOTHING: does not melt here
{
    for (int k = 0; k < KINDS; ++k) if (valid(k) && itemOf(k) == item) return k;
    return NOTHING;
}

// The same as in the small Smeltery (KitchenMod/src/dishes.h, the test compares them).
enum { IRON, GOLD, OSMIUM, STEEL, EMBER_STEEL, ROSE_GOLD, SLIME_STEEL, TITANIUM, MARS_STEEL, MOST = 3 };
struct Part { signed char kind, count; };
struct Alloy { signed char metal, makes; Part in[MOST]; };
static constexpr Alloy ALLOYS[] = {
    {EMBER_STEEL,1,{{STEEL,1},{BLAZE,2}}}, {ROSE_GOLD,2,{{IRON,1},{GOLD,1},{MELON,1}}},
    {SLIME_STEEL,1,{{STEEL,1},{SLIME,2}}}, {MARS_STEEL,2,{{STEEL,2},{TITANIUM,1},{EMBER,1}}},
};
enum { ALLOY_COUNT = sizeof ALLOYS / sizeof *ALLOYS };

struct Layer { signed char kind; unsigned char count; };
struct Pool {
    Layer layer[LAYERS];                                        // the oldest first, no gaps
    int total() const { int n = 0; for (const Layer &l : layer) n += l.count; return n; }
    int of(int kind) const { for (const Layer &l : layer) if (l.count && l.kind == kind) return l.count; return 0; }
    bool fits(int kind, int n = 1) const
    {
        if (!valid(kind) || n < 1 || total() + n > CAPACITY) return false;
        for (const Layer &l : layer) if (!l.count || l.kind == kind) return true;
        return false;
    }
    bool add(int kind, int n)
    {
        if (!fits(kind,n)) return false;
        for (Layer &l : layer) if (l.count && l.kind == kind) { l.count = uint8_t(l.count + n); return true; }
        for (Layer &l : layer) if (!l.count) { l = {int8_t(kind),uint8_t(n)}; return true; }
        return false;
    }
    bool take(int kind, int n)
    {
        if (n < 1 || of(kind) < n) return false;
        for (int i = 0; i < LAYERS; ++i) if (layer[i].count && layer[i].kind == kind) {
            layer[i].count = uint8_t(layer[i].count - n);
            if (layer[i].count) return true;
            for (; i + 1 < LAYERS; ++i) { const Layer empty = layer[i]; layer[i] = layer[i + 1]; layer[i + 1] = empty; }    // swapped: a plain move would call memmove
            layer[LAYERS - 1] = {};
            return true;
        }
        return false;
    }
    int main() const                                            // the metal that colours the windows
    {
        int best = NOTHING, most = 0;
        for (const Layer &l : layer) if (metal(l.kind) && l.count > most) { best = l.kind; most = l.count; }
        return best;
    }
    // One batch of the first alloy that is complete, or NOTHING.
    int mix()
    {
        for (const Alloy &a : ALLOYS) {
            Pool p = *this;
            bool all = true;
            for (const Part &q : a.in) all = all && (!q.count || p.take(q.kind,q.count));
            if (!all || !p.add(a.metal,a.makes)) continue;
            *this = p;
            return a.metal;
        }
        return NOTHING;
    }
};
// What is still missing for an alloy that has been started. An Ember or the like always wants one; two metals of an alloy may.
struct Hint { int alloy, kind, count; };                        // alloy: a place in ALLOYS or NOTHING
static Hint hint(const Pool &p)
{
    for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < ALLOY_COUNT; ++i) {
        const Alloy &a = ALLOYS[i];
        bool started = false;
        int metals = 0;
        Hint h = {NOTHING,0,0};
        for (const Part &q : a.in) {
            if (!q.count) continue;
            const int have = p.of(q.kind);
            started |= have && !metal(q.kind);
            metals += have && metal(q.kind);
            if (have < q.count && h.alloy == NOTHING) h = {i,q.kind,q.count - have};
        }
        if (h.alloy != NOTHING && (pass ? metals > 1 : started)) return h;
    }
    return {NOTHING,0,0};
}

// ---- casting ----
enum Shape { INGOT, FIRST_SHAPE, SHAPES = tinker::KINDS + 1 };  // then the kinds of tinker::Kind
static int costOf(int shape) { static const signed char cost[] = {1,3,2,5,1,3,1}; static_assert(sizeof cost == SHAPES,"a cost for every shape"); return cost[shape]; }
static int castItem(int kind, int shape) { return shape == INGOT ? tinker::METALS[kind].ingot : tinker::partOf(kind,shape - FIRST_SHAPE); }
static const char *shapeName(int shape) { static const char *const names[] = {"Ingot","Pickaxe Head","Blade","Hammer Head","Rod","Axe Head","Shovel Head"}; return names[shape]; }
enum { STEPS_A_SECOND = 2, MELT_STEPS = 1, MIX_STEPS = 2, CAST_STEPS = 4, ALWAYS = 99, MOST_CASTS = 64 };
struct Order { int kind, shape, left, beat; };                  // left 0: nothing is cast. ALWAYS: as long as there is metal
enum Say { COLD, IDLE_NOW, WORKING, NO_ROOM /* in the slot */, TANK_FULL, WAITS /* for more of the metal */ };
struct Works {
    Pool pool;
    Order cast;
    int stir;                                                   // steps until the next batch mixes
    // One step of half a second. next(): the kind of the next thing to melt or NOTHING, eat() uses it up.
    // room(item): how many more fit in the slot, put(item) lays one there.
    template<class Next, class Eat, class Room, class Put> Say step(bool hot, Next next, Eat eat, Room room, Put put)
    {
        if (!hot) return COLD;
        bool busy = false, full = false;
        for (int i = 0; i < MELT_STEPS; ++i) {
            const int k = next();
            if (k == NOTHING) break;
            if (!pool.fits(k)) { full = true; break; }
            eat();
            pool.add(k,1);
            busy = true;
        }
        Pool tried = pool;
        if (tried.mix() == NOTHING) stir = 0;
        else {
            busy = true;
            if (++stir >= MIX_STEPS) { pool = tried; stir = 0; }
        }
        if (cast.left > 0) {
            const int item = castItem(cast.kind,cast.shape), cost = costOf(cast.shape);
            if (room(item) < 1) { cast.beat = 0; return NO_ROOM; }
            if (pool.of(cast.kind) < cost) {
                cast.beat = 0;
                return busy ? WORKING : cast.left == ALWAYS ? full ? TANK_FULL : IDLE_NOW : WAITS;
            }
            if (++cast.beat >= CAST_STEPS) {
                cast.beat = 0;
                pool.take(cast.kind,cost);
                put(item);
                if (cast.left != ALWAYS) --cast.left;
            }
            return WORKING;
        }
        return busy ? WORKING : full ? TANK_FULL : IDLE_NOW;
    }
    bool order(int kind, int shape, int times)                  // more of the same is added
    {
        if (!metal(kind) || shape < 0 || shape >= SHAPES || times < 1) return false;
        const bool same = cast.left > 0 && cast.kind == kind && cast.shape == shape;
        if (times == ALWAYS || (same && cast.left == ALWAYS)) times = ALWAYS;
        else if (same) times += cast.left;
        if (times != ALWAYS && times > MOST_CASTS) times = MOST_CASTS;
        cast = {kind,shape,times,same ? cast.beat : 0};
        return true;
    }
};

// ---- the numbers in the save: each below 700, zero is empty ----
static int pack(const Layer &l) { return l.count ? l.kind * (CAPACITY + 1) + l.count : 0; }
static Layer unpack(int n)
{
    const int kind = n / (CAPACITY + 1), count = n % (CAPACITY + 1);
    return n > 0 && count && valid(kind) ? Layer{int8_t(kind),uint8_t(count)} : Layer{};
}
}
