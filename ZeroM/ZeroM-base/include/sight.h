// Which 16-block sections can be seen from where the player stands. Pure rules, used by sight.cpp and the PC tests.
// A line of sight enters a section through one side and leaves it through another, and both must be joined by blocks
// one can look through. So each section keeps which of its six sides are joined. A line also never turns round: in each
// of the eight directions of space it moves the same way along every axis. Whatever is not known counts as open.
#pragma once
#include <stdint.h>

namespace sight {
enum Side { WEST, EAST, DOWN, UP, NORTH, SOUTH };       // the opposite side is side ^ 1
enum { ALL_SIDES = 63, ALL_LINKS = 0x7FFF, HEIGHT = 16, FAR = 11 };

inline int link(int a, int b)                           // bit of the pair {a, b}, 0 to 14
{
    static const int8_t bit[6][6] = {{0, 0, 1, 2, 3, 4}, {0, 0, 5, 6, 7, 8}, {1, 5, 0, 9, 10, 11},
                                     {2, 6, 9, 0, 12, 13}, {3, 7, 10, 12, 0, 14}, {4, 8, 11, 13, 14, 0}};
    return bit[a][b];
}

// One bit for each block, set = one cannot look through, or already visited.
struct Cells {
    uint16_t row[16][16];                               // [y][z], bit x
    bool get(int x, int y, int z) const { return row[y][z] >> x & 1; }
    void set(int x, int y, int z) { row[y][z] = uint16_t(row[y][z] | 1 << x); }
    void clear() { for (auto &a : row) for (auto &r : a) r = 0; }
    int count() const
    {
        int n = 0;
        for (const auto &a : row) for (uint16_t r : a) n += __builtin_popcount(r);
        return n;
    }
};
typedef uint16_t Stack[4096];

// Fills the open space round a block and marks it as visited. Returns the sides it touches.
inline unsigned flood(Cells &c, int x, int y, int z, Stack &todo)
{
    if (c.get(x, y, z)) return 0;
    unsigned sides = 0;
    int n = 0;
    c.set(x, y, z);
    todo[n++] = uint16_t(x | y << 4 | z << 8);
    while (n) {
        const int at = todo[--n], i = at & 15, j = at >> 4 & 15, k = at >> 8;
        if (i == 0) sides |= 1 << WEST;
        else if (!c.get(i - 1, j, k)) { c.set(i - 1, j, k); todo[n++] = uint16_t(at - 1); }
        if (i == 15) sides |= 1 << EAST;
        else if (!c.get(i + 1, j, k)) { c.set(i + 1, j, k); todo[n++] = uint16_t(at + 1); }
        if (j == 0) sides |= 1 << DOWN;
        else if (!c.get(i, j - 1, k)) { c.set(i, j - 1, k); todo[n++] = uint16_t(at - 16); }
        if (j == 15) sides |= 1 << UP;
        else if (!c.get(i, j + 1, k)) { c.set(i, j + 1, k); todo[n++] = uint16_t(at + 16); }
        if (k == 0) sides |= 1 << NORTH;
        else if (!c.get(i, j, k - 1)) { c.set(i, j, k - 1); todo[n++] = uint16_t(at - 256); }
        if (k == 15) sides |= 1 << SOUTH;
        else if (!c.get(i, j, k + 1)) { c.set(i, j, k + 1); todo[n++] = uint16_t(at + 256); }
    }
    return sides;
}

// Which sides are joined. Uses up the cells.
inline unsigned links(Cells &c, Stack &todo)
{
    if (c.count() < 256) return ALL_LINKS;              // too few blocks for a wall
    unsigned out = 0;
    for (int a = 0; a < 16; ++a)
        for (int b = 0; b < 16; ++b) {
            const int8_t start[6][3] = {{0, int8_t(a), int8_t(b)}, {15, int8_t(a), int8_t(b)}, {int8_t(a), 0, int8_t(b)},
                                        {int8_t(a), 15, int8_t(b)}, {int8_t(a), int8_t(b), 0}, {int8_t(a), int8_t(b), 15}};
            for (const auto &s : start) {
                const unsigned sides = flood(c, s[0], s[1], s[2], todo);
                for (int p = 0; p < 6; ++p)
                    for (int q = p + 1; q < 6; ++q)
                        if ((sides >> p & 1) && (sides >> q & 1)) out |= 1u << link(p, q);
            }
            if (out == ALL_LINKS) return out;
        }
    return out;
}

// The links of all sections near the player. Written while sections are built, read on the game thread.
struct Map {
    enum { WIDE = 32 };
    uint32_t entry[WIDE * WIDE * HEIGHT];               // links, and above them the section they belong to
    static int index(int cx, int cy, int cz) { return ((cz & (WIDE - 1)) * WIDE + (cx & (WIDE - 1))) * HEIGHT + cy; }
    static uint32_t tag(int cx, int cz, int dimension)
    {
        return (1u << 12 | uint32_t(dimension & 3) << 10 | uint32_t(cx >> 5 & 31) << 5 | uint32_t(cz >> 5 & 31)) << 15;
    }
    void clear() { for (auto &e : entry) __atomic_store_n(&e, 0, __ATOMIC_RELAXED); }
    unsigned get(int cx, int cy, int cz, int dimension) const
    {
        const uint32_t e = __atomic_load_n(&entry[index(cx, cy, cz)], __ATOMIC_RELAXED);
        return (e & ~uint32_t(ALL_LINKS)) == tag(cx, cz, dimension) ? e & ALL_LINKS : unsigned(ALL_LINKS);
    }
    bool put(int cx, int cy, int cz, int dimension, unsigned l)     // true if it changed what get returns
    {
        const bool changed = get(cx, cy, cz, dimension) != l;
        __atomic_store_n(&entry[index(cx, cy, cz)], tag(cx, cz, dimension) | l, __ATOMIC_RELAXED);
        return changed;
    }
};

struct Reach {
    enum { WIDE = 2 * FAR + 1 };
    uint8_t seen[WIDE][WIDE][HEIGHT];                   // [z][x][y] round the player's section
    uint8_t in[FAR + 2][FAR + 2][HEIGHT + 1];           // sides a line can come in by: 1 x, 2 y, 4 z
    int cx, cy, cz;

    bool has(int x, int y, int z) const
    {
        const int dx = x - cx + FAR, dz = z - cz + FAR;
        return dx < 0 || dz < 0 || dx >= WIDE || dz >= WIDE || y < 0 || y >= HEIGHT || seen[dz][dx][y];
    }
    void find(const Map &map, int dimension, int x, int y, int z, unsigned exits)
    {
        cx = x; cy = y; cz = z;
        __builtin_memset(seen, 0, sizeof seen);
        for (int way = 0; way < 8; ++way) {
            const int sx = way & 1 ? 1 : -1, sy = way & 2 ? 1 : -1, sz = way & 4 ? 1 : -1;
            const int to[3] = {way & 1 ? EAST : WEST, way & 2 ? UP : DOWN, way & 4 ? SOUTH : NORTH};
            unsigned need[3][3];
            for (int e = 0; e < 3; ++e) for (int f = 0; f < 3; ++f) need[e][f] = 1u << link(to[e] ^ 1, to[f]);
            const int tall = sy > 0 ? HEIGHT - y : y + 1;
            __builtin_memset(in, 0, sizeof in);
            for (int a = 0; a <= FAR; ++a)
                for (int c = 0; c <= FAR; ++c)
                    for (int b = 0; b < tall; ++b) {
                        unsigned out = 0;
                        if (!(a | b | c)) {
                            for (int f = 0; f < 3; ++f) out |= (exits >> to[f] & 1) << f;
                        } else {
                            const unsigned from = in[a][c][b];
                            if (!from) continue;
                            const unsigned l = map.get(x + a * sx, y + b * sy, z + c * sz, dimension);
                            if (l == ALL_LINKS) out = 7;
                            else
                                for (int e = 0; e < 3; ++e)
                                    if (from >> e & 1)
                                        for (int f = 0; f < 3; ++f) if (l & need[e][f]) out |= 1u << f;
                        }
                        seen[c * sz + FAR][a * sx + FAR][y + b * sy] = 1;
                        if (out & 1) in[a + 1][c][b] |= 1;
                        if (out & 2) in[a][c][b + 1] |= 2;
                        if (out & 4) in[a][c + 1][b] |= 4;
                    }
        }
    }
};
} // namespace sight
