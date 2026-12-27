#pragma once
#include <stdint.h>

// The player has already harvested the root normally. Survey matching wood
// before making any more cuts. Never follow the leaves into another crown.
namespace tree {

struct Pos { int x, y, z; };
struct Log { int8_t x, y, z; uint8_t axis; };

enum {
    MAX_LOGS = 192, HEIGHT = 40, RADIUS = 6, WIDTH = 2 * RADIUS + 1,
    SURVEY_PER_TICK = 12, CUTS_PER_TICK = 3
};

enum Result { Pending, Complete, Unsafe, TooLarge, NoCrown, Unloaded, Interrupted, Denied };

static inline bool axe(int id)
{
    // Iron, wood, stone, diamond, gold, NetheriteMod, and the Tinkers' axes (KitchenMod/src/metals.h).
    return id == 258 || id == 271 || id == 275 || id == 279 || id == 286 || id == 1005 || (id >= 1362 && id < 1376 && id % 2 == 0) || (id >= 1440 && id < 1600 && id % 16 == 14);
}

static inline bool rootLog(int key)
{
    return (key >= 17 * 16 && key <= 17 * 16 + 3) ||
           (key >= 162 * 16 && key <= 162 * 16 + 1);
}

static inline bool soil(int key) { return (key >> 4) == 2 || (key >> 4) == 3; }
static inline int magnitude(int n) { return n < 0 ? -n : n; }

// A log by itself cannot tell us who placed it. Check the soil, branch
// shape, surrounding materials and matching canopy together. Leaves with
// bit 4 set are persistent. Bit 8 just asks the game to recheck decay.
static inline bool naturalFace(int key, int y)
{
    switch (key >> 4) {
    case 0: case 2: case 3: case 6: case 8: case 9:       // air, dirt, sapling, water
    case 31: case 32: case 37: case 38: case 39: case 40: // plants and mushrooms
    case 78: case 80: case 106: case 127: case 175:      // snow, vines, cocoa, tall plants
        return true;
    case 18: case 161: return !(key & 4);
    case 1: case 12: case 13: return y <= 1;             // hillside at the foot
    default: return false;
    }
}

// Neighbouring 3x3x3 surveys overlap. Reuse a block state only in this
// tick's read-only survey. The harvest path always reads the live world.
struct SurveyCache {
    struct Entry { uint16_t tag, block; } cells[64];

    template<class World>
    int read(World &world, const Pos &root, int x, int y, int z)
    {
        // Offsets include the one-block halo. The smallest y is -1.
        // Reserve zero for an empty cell and compare the full relative
        // position even when the low two bits of each axis collide.
        static_assert(WIDTH + 2 <= 16 && HEIGHT + 2 < 256, "packed survey bounds");
        unsigned tag = ((y + 2) << 8) | ((x + RADIUS + 1) << 4) | (z + RADIUS + 1);
        Entry &entry = cells[(x & 3) | ((z & 3) << 2) | ((y & 3) << 4)];
        if (entry.tag == tag) return entry.block;
        int block = world.read({root.x + x,root.y + y,root.z + z});
        if (unsigned(block) <= UINT16_MAX) entry = {uint16_t(tag),uint16_t(block)};
        return block;
    }
};

struct Plan {
    Pos root;
    int wood, leaves, top, crown;
    int count, checked, next;
    Log logs[MAX_LOGS];
    // One bit per possible log. Owned by a single zero-initialized server
    // job. Clear only touched words when recycling a finished survey.
    uint32_t bits[(HEIGHT * WIDTH * WIDTH + 31) / 32];

    static int index(int x, int y, int z)
    {
        return (y * WIDTH + x + RADIUS) * WIDTH + z + RADIUS;
    }

    static bool fits(int x, int y, int z)
    {
        return unsigned(y) < HEIGHT && magnitude(x) <= RADIUS && magnitude(z) <= RADIUS;
    }

    bool contains(int x, int y, int z) const
    {
        if (!fits(x,y,z)) return false;
        int i = index(x,y,z);
        return (bits[i >> 5] & (1u << (i & 31))) != 0;
    }

    void append(int x, int y, int z, int axis)
    {
        int i = index(x,y,z);
        bits[i >> 5] |= 1u << (i & 31);
        logs[count++] = {int8_t(x), int8_t(y), int8_t(z), uint8_t(axis)};
        if (y > top) top = y;
    }

    void start(const Pos &p, int key)
    {
        for (int i = 0; i < count; ++i) {
            const Log &l = logs[i];
            bits[index(l.x,l.y,l.z) >> 5] = 0;
        }
        root = p;
        wood = key;
        leaves = ((key >> 4) == 17 ? 18 : 161) * 16 + (key & 3);
        count = checked = top = 0;
        crown = -1;
        next = 1;                // the original cut is never repeated
        append(0,0,0,0);
    }

    Pos position(int x, int y, int z) const
    {
        return {root.x + x, root.y + y, root.z + z};
    }

    // At the soil line accept either a single root or an exact 2x2
    // spruce, jungle or dark oak. A second tree touching at a branch
    // must not extend the set of roots.
    bool footprint() const
    {
        int bases = 0;
        for (int i = 0; i < count; ++i)
            if (!logs[i].y) ++bases;
        if (bases == 1) return true;
        if (bases != 4 || (wood != 17 * 16 + 1 && wood != 17 * 16 + 3 && wood != 162 * 16 + 1))
            return false;
        int x = contains(1,0,0) ? 1 : -1;
        int z = contains(0,0,1) ? 1 : -1;
        for (int y = 0; y < 2; ++y)
            if (!contains(0,y,0) || !contains(x,y,0) || !contains(0,y,z) || !contains(x,y,z))
                return false;
        return true;
    }

    bool plausible(const Log &l) const
    {
        int x = magnitude(l.x), z = magnitude(l.z);
        if (contains(l.x,0,l.z)) return l.axis == 0;
        // Only large oak branches grow with the horizontal grain. Protect
        // trunks joined to beams, bark blocks or a neighbouring pillar.
        if (wood == 17 * 16)
            return l.y >= 1 && l.axis == (x >= z ? 4 : 8);
        if (l.axis) return false;
        if (wood == 162 * 16) return (x == 0 || z == 0) && x + z <= 3; // bent acacia
        if (wood == 162 * 16 + 1) return x <= 3 && z <= 3;           // dark oak
        return wood == 17 * 16 + 3 && l.y >= 3;                    // tall jungle
    }

    template<class World>
    Result survey(World &world, SurveyCache &cache, const Log &l)
    {
        if (!plausible(l)) return Unsafe;
        int foliage = 0;
        bool touchesLeaf = false, risingLeaf = false, branchContinues = false;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                for (int dz = -1; dz <= 1; ++dz) {
                    int x = l.x + dx, y = l.y + dy, z = l.z + dz;
                    bool farther = l.axis && dy >= 0 && magnitude(x) >= magnitude(l.x) &&
                                   magnitude(z) >= magnitude(l.z) && (dy > 0 || dx || dz);
                    if (contains(x,y,z)) {
                        if (farther) branchContinues = true;
                        continue;
                    }
                    int key = cache.read(world,root,x,y,z);
                    if (key < 0) return Unloaded;
                    if (!dx && !dz && dy == -1 && soil(key) != (l.y == 0)) return Unsafe;
                    if ((key & ~12) == wood) {
                        if (count == MAX_LOGS || !fits(x,y,z)) return TooLarge;
                        if (y == 0 && checked != 0) return Unsafe;
                        append(x,y,z,key & 12);
                        if (farther) branchContinues = true;
                        continue;
                    }
                    bool face = magnitude(dx) + magnitude(dy) + magnitude(dz) == 1;
                    if (face && !naturalFace(key,y)) return Unsafe;
                    if ((key & ~8) == leaves) {
                        ++foliage;
                        if (face) touchesLeaf = true;
                        if (dy >= 0) risingLeaf = true;
                    }
                }
        // Natural oak limbs terminate inside clusters of leaves. A bare
        // horizontal beam connected to a real trunk is ambiguous.
        if (l.axis && !branchContinues && (foliage < 2 || !touchesLeaf)) return Unsafe;
        if (foliage >= 4 && touchesLeaf && risingLeaf && l.y > crown) crown = l.y;
        if (!checked && !footprint()) return Unsafe;
        return Pending;
    }

    // A tall tree can take several ticks. Recheck the target and its six
    // faces before each harvest in case a block changed since the survey.
    template<class World>
    Result cut(World &world, const Log &l)
    {
        if (!world.equipped()) return Interrupted;
        Pos p = position(l.x,l.y,l.z);
        int key = world.read(p);
        if (key < 0) return Unloaded;
        if (key != (wood | l.axis)) return Interrupted;
        for (int face = 0; face < 6; ++face) {
            int sign = face & 1 ? 1 : -1;
            int x = l.x + (face < 2 ? sign : 0);
            int y = l.y + (face / 2 == 1 ? sign : 0);
            int z = l.z + (face >= 4 ? sign : 0);
            key = world.read(position(x,y,z));
            if (key < 0) return Unloaded;
            if ((key & ~12) == wood && contains(x,y,z)) continue;
            if (!naturalFace(key,y)) return Interrupted;
        }
        return world.cut(p) ? Complete : Denied;
    }

    // World::read returns the native packed block key or -1 for a missing
    // chunk. World::cut performs a normal server harvest and tool wear.
    template<class World>
    Result advance(World &world)
    {
        if (checked < count) {
            SurveyCache cache = {};
            for (int n = 0; n < SURVEY_PER_TICK && checked < count; ++n) {
                Result result = survey(world,cache,logs[checked]);
                if (result != Pending) return result;
                ++checked;
            }
        }
        if (checked < count) return Pending;
        if (top < 2 || crown < top - 1) return NoCrown;
        for (int n = 0; n < CUTS_PER_TICK && next < count; ++n) {
            Result result = cut(world,logs[next]);
            if (result != Complete) return result;
            ++next;
        }
        return next == count ? Complete : Pending;
    }
};

static_assert(sizeof(Plan) <= 1800, "one bounded tree survey");
} // namespace tree
