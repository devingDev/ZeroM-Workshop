#pragma once
#include <cstdint>
// Builder's Wand rules without the game: which cells one use fills, how blocks
// are paid for and how the last use is taken back.
//
// World:  int code(Pos)            id << 4 | data, or -1 when unloaded or outside the world
//         bool allowed(Pos)        the game's own placement check
//         void set(Pos, int code)
// Supply: int carried()            matching blocks in the bag
//         bool spend()             one of them
//         int fetch(int n)         take up to n from storage
//         int store(int n)         put n back into storage, returns how many fit
//         void give(int n)         hand n to the player, or drop them at their feet
namespace wand {
enum { LIMIT = 64, REACH = 24, SPAN = 2 * REACH + 1 };
struct Pos {
    int x, y, z;
    bool operator==(const Pos &p) const { return x == p.x && y == p.y && z == p.z; }
};
struct Plan {
    int count;
    Pos at[LIMIT];
};
// The last use, kept until it is undone or replaced by another one.
struct Record {
    int count, code, stored;   // stored: how many of them came out of storage
    bool free;                 // placed in Creative: nothing to give back
    Pos at[LIMIT];
    int before[LIMIT];
};

// One layer per press. The game repeats an action while its button is held, so
// `triggers` counts real presses << 1 | held (0 without that service). A use that
// came from no trigger at all falls back to a pause between two uses.
struct Press {
    enum { PAUSE = 10 };   // ticks, the game repeats after four
    uint32_t count, tick;
    bool fresh(uint32_t triggers, uint32_t now)
    {
        const bool other = triggers >> 1 != count, paused = !(triggers & 1) && now - tick >= PAUSE;
        count = triggers >> 1;
        tick = now;
        return other || paused;
    }
};

// Whole blocks may displace fluids. Slabs, stairs and fences stay out of them.
inline bool vacant(int code, bool whole)
{
    switch (code < 0 ? -1 : code >> 4) {
    case 0: case 31: case 32: case 51: return true;     // air, grass, dead bush, fire
    case 78: return !(code & 15);                       // one layer of snow
    case 8: case 9: case 10: case 11: return whole;
    default: return false;
    }
}

inline Pos step(Pos p, int face, int n = 1)   // down up north south west east
{
    int d = face & 1 ? n : -n;
    if (face < 2) p.y += d;
    else if (face < 4) p.z += d;
    else p.x += d;
    return p;
}

template<class World>
int open(World &world, const Plan &plan)   // cells nobody stands in
{
    int n = 0;
    for (int i = 0; i < plan.count; ++i) n += world.allowed(plan.at[i]);
    return n;
}

// Spread over equal blocks in the plane of the clicked face, nearest first.
// Each one whose face is open gets a copy in front of it.
template<class World>
void survey(World &world, Pos start, int face, bool whole, Plan &plan, bool stone = false)
{
    plan.count = 0;
    if (face < 0 || face > 5) return;
    const int code = world.code(start);
    if (code <= 0) return;
    unsigned char seen[(SPAN * SPAN + 7) / 8] = {};
    int side[4], n = 0;
    for (int f = 0; f < 6; ++f)
        if (f >> 1 != face >> 1) side[n++] = f;
    struct Cell { signed char u, v; } from[LIMIT];
    auto where = [&](int u, int v) { return step(step(start,side[1],u),side[3],v); };
    auto visit = [&](int u, int v) {
        // A 3x3 square centred where the player aimed. Just limiting
        // the search to nine visits would give an unpredictable diamond.
        if (stone && (u < -1 || u > 1 || v < -1 || v > 1)) return;
        if (plan.count == LIMIT || u < -REACH || u > REACH || v < -REACH || v > REACH) return;
        const int bit = (u + REACH) * SPAN + v + REACH;
        if (seen[bit >> 3] >> (bit & 7) & 1) return;
        seen[bit >> 3] |= 1 << (bit & 7);
        const Pos p = where(u,v), q = step(p,face);
        if (world.code(p) != code || !vacant(world.code(q),whole)) return;
        from[plan.count] = {(signed char)u,(signed char)v};
        plan.at[plan.count++] = q;
    };
    visit(0,0);
    for (int i = 0; i < plan.count; ++i) {
        const int u = from[i].u, v = from[i].v;
        visit(u+1,v); visit(u-1,v); visit(u,v+1); visit(u,v-1);
    }
}

// Every placed block is paid for, from the bag while it lasts, and every block taken from storage is
// either placed or returned.
template<class World, class Supply>
int build(World &world, Supply &supply, const Plan &plan, int code, bool free, Record &last, bool storage = true)
{
    int carried = free ? 0 : supply.carried(), fetched = 0;
    Record done = {};
    done.code = code;
    done.free = free;
    const int need = free || !storage || carried >= plan.count ? 0 : open(world,plan);
    if (carried < need) fetched = supply.fetch(need - carried);
    int left = fetched;
    for (int i = 0; i < plan.count && (free || left > 0 || carried > 0); ++i) {
        const Pos p = plan.at[i];
        const int before = world.code(p);
        if (before < 0 || !world.allowed(p)) continue;
        world.set(p,code);
        if (world.code(p) != code) continue;   // the game refused or changed it: nothing is charged
        if (!free) {
            if (carried > 0 && supply.spend()) {
                --carried;
            } else if (left > 0) {
                carried = 0;
                --left;
                ++done.stored;
            } else {
                world.set(p,before);
                break;
            }
        }
        done.at[done.count] = p;
        done.before[done.count++] = before;
    }
    if (left > 0) {
        const int fit = supply.store(left);
        if (fit < left) supply.give(left - fit);
    }
    if (done.count) last = done;
    return done.count;
}

// Only cells that still hold the placed block are cleared and paid back.
template<class World, class Supply>
int undo(World &world, Supply &supply, Record &last)
{
    int n = 0;
    for (int i = last.count - 1; i >= 0; --i) {
        const Pos p = last.at[i];
        if (world.code(p) != last.code) continue;
        world.set(p,last.before[i]);
        if (world.code(p) != last.code) ++n;
    }
    if (!last.free && n) {
        int back = n < last.stored ? n : last.stored;
        if (back) back = supply.store(back);
        if (back < n) supply.give(n - back);
    }
    last.count = 0;
    return n;
}
}
