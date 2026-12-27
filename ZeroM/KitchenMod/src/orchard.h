#pragma once
// How a fruit tree is built, bears and dies. No game calls.
#include "../../common/include/fruit_trees.h"

namespace orchard {
enum { LIGHT = 9, GROW = 7, BLOOM = 6, SET = 3, WILD = 50, SAPLING_BACK = 14 };     // one in so many random ticks or leaves
enum { SPREAD = 3, DOWN = 5, UP = 1, MOST = 80 };
struct Cell { signed char x, y, z; bool log; };

// A round crown, or arms like a palm for the banana. The first cells are the trunk, from the sapling up.
template<class Roll> static int build(int kind, Roll roll, Cell (&out)[MOST])
{
    const bool palm = kind == 2;
    const int trunk = palm ? 5 + roll(3) : 4 + roll(2);
    int n = 0;
    for (int y = 0; y < trunk; ++y) out[n++] = {0,(signed char)y,0,true};
    auto leaf = [&](int x, int y, int z) { out[n++] = {(signed char)x,(signed char)y,(signed char)z,false}; };
    if (palm) {
        leaf(0,trunk,0);
        for (int d = 0; d < 4; ++d) {
            const int dx = d == 0 ? 1 : d == 1 ? -1 : 0, dz = d == 2 ? 1 : d == 3 ? -1 : 0;
            leaf(dx,trunk,dz); leaf(2 * dx,trunk,2 * dz); leaf(3 * dx,trunk,3 * dz); leaf(3 * dx,trunk - 1,3 * dz); leaf(dx,trunk - 1,dz);
            leaf(dx - dz,trunk,dz + dx);
        }
        return n;
    }
    for (int y = trunk - 2; y <= trunk + 1; ++y) {
        const int r = y < trunk ? 2 : 1;
        for (int x = -r; x <= r; ++x) for (int z = -r; z <= r; ++z) {
            if (!x && !z && y < trunk) continue;
            const bool corner = (x == r || x == -r) && (z == r || z == -r);
            if (corner && (y > trunk || r == 2 || roll(2))) continue;
            leaf(x,y,z);
        }
    }
    return n;
}
static inline bool passes(int id) { return id == 0 || id == 6 || id == 18 || id == 161 || id == 31 || id == 78 || id == 106 || id == 175 || id == fruits::BLOCK; }
static inline bool soil(int id) { return id == 2 || id == 3 || id == 60; }
static inline bool log(int id) { return id == 17 || id == 162; }
// Only every fourth leaf bears, always the same ones, and only with air beside or below it.
static inline bool bears(int x, int y, int z) { return ((unsigned(x) * 73856093u ^ unsigned(y) * 19349663u ^ unsigned(z) * 83492791u) >> 7 & 3) == 0; }
// Is a trunk close enough? The nearest cells first, a healthy tree answers after a few.
template<class Read> static bool held(Read read)
{
    for (int r = 0; r <= SPREAD; ++r)
        for (int y = UP; y >= -DOWN; --y)
            for (int x = -r; x <= r; ++x) for (int z = -r; z <= r; ++z)
                if ((x == r || x == -r || z == r || z == -r) && log(read(x,y,z))) return true;
    return false;
}
}
