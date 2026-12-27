#pragma once
#include <stdint.h>

// Waystones (block 254, data 15 below, data 14 above). Mekanism owns the saved table beside the
// pipe rules. Pipez places, lists and travels. Server thread only. This file
// has no game calls, so PipezMod/tests/waystones.cpp runs all of it.
#define WAYSTONE_SERVICE "zerom.waystones.v1"

namespace waystone {
enum { DATA = 15, TOP = 14, LIMIT = 32, VERSION = 1, WIDTH = 6, SAVE_MAX = 1 + LIMIT * WIDTH };
enum { HOME = 1 };

// The saved name is the word in the low byte and the copy above it: "Mine 2"
// is word 2, copy 1. Only ever append words. The order is in every save.
static const char *const NAMES[] = {
    "Waystone", "Home", "Mine", "Farm", "Village", "Storage", "Workshop", "Portal",
    "Reactor", "Quarry", "Tower", "Camp", "Cave", "Forest", "Jungle", "Desert",
    "Mountain", "Snow", "Swamp", "River", "Beach", "Island", "Harbor", "Ruins", "Temple"
};
enum { WORDS = sizeof NAMES / sizeof *NAMES };

struct Stone { int dim, x, y, z, name, spare; };   // spare is saved as zero
static_assert(sizeof(Stone) == WIDTH * sizeof(int), "waystone record size");

static inline int word(int name) { return name & 255; }
static inline int copyOf(int name) { return name >> 8; }
static inline bool validName(int name) { return name >= 0 && word(name) < WORDS && copyOf(name) < LIMIT; }

struct Table {
    int count;
    Stone stones[LIMIT];

    int find(int dim, int x, int y, int z) const
    {
        for (int i = 0; i < count; ++i) {
            const Stone &s = stones[i];
            if (s.x == x && s.z == z && s.y == y && s.dim == dim) return i;
        }
        return -1;
    }
    // Lowest free copy. A full table still leaves one, since LIMIT names
    // cannot fill LIMIT copies while entry `self` is being renamed.
    int freeName(int w, int self) const
    {
        for (int copy = 0; copy < LIMIT; ++copy) {
            int name = w | copy << 8, i = 0;
            while (i < count && (i == self || stones[i].name != name)) ++i;
            if (i == count) return name;
        }
        return w;
    }
    // The index, also for a stone already listed. -1 when the table is full.
    int add(int dim, int x, int y, int z)
    {
        int i = find(dim,x,y,z);
        if (i >= 0) return i;
        if (count >= LIMIT) return -1;
        stones[count] = {dim, x, y, z, freeName(0,-1), 0};
        return count++;
    }
    bool remove(int dim, int x, int y, int z)
    {
        int i = find(dim,x,y,z);
        if (i < 0) return false;
        stones[i] = stones[--count];
        return true;
    }
    void rename(int i, int step)
    {
        if (i < 0 || i >= count) return;
        stones[i].name = freeName((word(stones[i].name) + step + WORDS) % WORDS, i);
    }
    unsigned save(int (&d)[SAVE_MAX]) const
    {
        unsigned k = 0;
        d[k++] = VERSION;
        for (int i = 0; i < count; ++i) {
            const Stone &s = stones[i];
            d[k++] = s.dim; d[k++] = s.x; d[k++] = s.y; d[k++] = s.z; d[k++] = s.name; d[k++] = s.spare;
        }
        return k;
    }
    // Skip a damaged record, keep the rest. An unlisted waystone returns to
    // the table when a player uses it.
    void load(const int *d, unsigned n)
    {
        count = 0;
        if (!d || n < 1 || n > SAVE_MAX || d[0] != VERSION || (n - 1) % WIDTH) return;
        for (unsigned k = 1; k < n; k += WIDTH) {
            const int *p = d + k;
            const int EDGE = 30000000;   // no world reaches this far
            if (p[1] < -EDGE || p[1] > EDGE || p[3] < -EDGE || p[3] > EDGE) continue;
            if (p[0] < -1 || p[0] > 1 || p[2] < 0 || p[2] > 255 || find(p[0],p[1],p[2],p[3]) >= 0) continue;
            Stone s = {p[0], p[1], p[2], p[3], p[4], 0};
            bool taken = !validName(s.name);
            for (int i = 0; i < count; ++i) taken |= stones[i].name == s.name;
            if (taken) s.name = freeName(validName(s.name) ? word(s.name) : 0, -1);
            stones[count++] = s;
        }
    }
};
typedef Table *(*Service)(void *level, int *dim);   // null outside a server world

// ---- the list ----
static inline int distance(int dx, int dz)
{
    uint64_t n = uint64_t(int64_t(dx) * dx) + uint64_t(int64_t(dz) * dz), root = 0;
    for (uint64_t bit = UINT64_C(1) << 62; bit; bit >>= 2) {
        if (n >= root + bit) {
            n -= root + bit;
            root = (root >> 1) + bit;
        } else root >>= 1;
    }
    return root < 0x7fffffffu ? int(root) : 0x7fffffff;
}
// North is -z. A sector is a diagonal once the short side passes about 0.41
// of the long one.
static inline const char *heading(int dx, int dz)
{
    int64_t ax = dx < 0 ? -int64_t(dx) : dx, az = dz < 0 ? -int64_t(dz) : dz;
    if (!ax && !az) return "";
    bool ew = ax * 1000 > az * 414, ns = az * 1000 > ax * 414;
    if (ew && ns) return dz < 0 ? dx < 0 ? "NW" : "NE" : dx < 0 ? "SW" : "SE";
    return ew ? dx < 0 ? "W" : "E" : dz < 0 ? "N" : "S";
}
static inline const char *dimension(int dim) { return dim < 0 ? "Nether" : dim > 0 ? "The End" : "Overworld"; }

// Everything but entry `self`: this dimension first, Home at its top, then
// the nearest. Ties keep a fixed order so the list never flickers.
static inline int listFrom(const Table &t, int self, Stone (&out)[LIMIT])
{
    if (self < 0 || self >= t.count) return 0;
    const Stone at = t.stones[self];
    auto before = [&](const Stone &a, const Stone &b) {
        bool ha = a.dim == at.dim, hb = b.dim == at.dim;
        if (ha != hb) return ha;
        if (!ha && a.dim != b.dim) return a.dim > b.dim;
        bool wa = word(a.name) == HOME, wb = word(b.name) == HOME;
        if (wa != wb) return wa;
        if (ha) {
            int da = distance(a.x - at.x, a.z - at.z), db = distance(b.x - at.x, b.z - at.z);
            if (da != db) return da < db;
        }
        return a.name < b.name;
    };
    int n = 0;
    for (int i = 0; i < t.count; ++i) {
        if (i == self) continue;
        int k = n++;
        for (; k > 0 && before(t.stones[i],out[k-1]); --k) out[k] = out[k-1];
        out[k] = t.stones[i];
    }
    return n;
}

// ---- arrival ----
// Blocks a player can stand in: air, plants, torches, rails, a thin layer
// of snow and carpet. No liquids, fire, webs, portals or pressure plates.
static inline bool passable(int code)
{
    switch (code >> 4) {
    case 0: case 6: case 27: case 28: case 31: case 32: case 37: case 38: case 39: case 40: case 50:
    case 59: case 66: case 75: case 76: case 83: case 106: case 157: case 171: case 175: return true;
    case 78: return (code & 7) < 2;
    default: return false;
    }
}
struct Spot { int x, y, z; };
// What the top half may replace: air, grass, ferns, vines and thin snow.
static inline bool replaceable(int code)
{
    int id = code >> 4;
    return id == 0 || id == 31 || id == 32 || id == 106 || (id == 78 && passable(code));
}
// Stand on firm ground on one of the eight sides, level with the base or one
// step off. The tip of the pillar is the last resort. Never change a block. code(x,y,z) is -1 outside the world, firm(x,y,z) is a full
// block that does not hurt.
template<class Code, class Firm> static bool landing(const Stone &s, Code code, Firm firm, Spot &out)
{
    static const int8_t near[][2] = {{0,1},{1,0},{0,-1},{-1,0},{1,1},{1,-1},{-1,-1},{-1,1}};
    static const int8_t step[] = {0,1,-1};
    for (int i = 0; i <= 24; ++i) {
        Spot p = {s.x, s.y + 2, s.z};
        if (i < 24) p = {s.x + near[i%8][0], s.y + step[i/8], s.z + near[i%8][1]};
        if (i < 24 && !firm(p.x,p.y-1,p.z)) continue;
        int feet = code(p.x,p.y,p.z), head = code(p.x,p.y+1,p.z);
        if (feet < 0 || head < 0 || !passable(feet) || !passable(head)) continue;
        out = p;
        return true;
    }
    return false;
}
} // namespace waystone
