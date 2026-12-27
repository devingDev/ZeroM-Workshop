#pragma once
#include "coke_oven.h"

// The Big Smeltery: 26 Smeltery Bricks and the smeltery block in the middle of a side, a solid 3x3x3. Once whole its
// bricks turn into parts, which find the block by looking around. No game calls, any thread. Code name: foundry.
namespace foundry {
enum { BRICK = ZM_BLOCK_ORES << 4 | 11, PART, GLOW /* a window over molten metal */, GLOW_TOO /* the same, so that a new colour is a change */,
       HEART = ZM_BLOCK_WORKSHOP << 4 | 14 };
using coke::EAST; using coke::SOUTH; using coke::Spot;

static inline bool lit(int code) { return code == GLOW || code == GLOW_TOO; }
static inline bool part(int code) { return code == PART || lit(code); }
static inline bool wall(int code) { return code == BRICK || part(code); }
// Is the cube around a smeltery block complete? 0 or the way it looks.
template<class Read> static int whole(Read read, int x, int y, int z)
{
    if (y < 1 || y > 254) return 0;
    for (int face = 2; face < 6; ++face)
        if (coke::cube({x,y,z,face},[&](int a, int b, int c) { return wall(read(a,b,c)); })) return face;
    return 0;
}
// How many bricks are missing on the side that has the most of them.
template<class Read> static int missing(Read read, int x, int y, int z)
{
    int least = 26;
    for (int face = 2; face < 6; ++face) {
        int n = 0;
        coke::cube({x,y,z,face},[&](int a, int b, int c) { n += !wall(read(a,b,c)); return true; });
        if (n < least) least = n;
    }
    return least;
}
// Cheap: the way it looks if the middles of its cube are parts. For pictures and lookups.
template<class Read> static int facing(Read read, int x, int y, int z)
{
    for (int face = 2; face < 6; ++face) {
        const int e = EAST[face], s = SOUTH[face], cx = x - e, cz = z - s;
        if (part(read(cx,y + 1,cz)) && part(read(cx,y - 1,cz)) && part(read(cx,y,cz)) && part(read(cx - e,y,cz - s)) &&
            part(read(cx + s,y,cz + e)) && part(read(cx - s,y,cz - e))) return face;
    }
    return 0;
}
template<class Read, class Each> static bool hearts(Read read, int x, int y, int z, Each each)    // until each(x,y,z) is true
{
    for (int cy = y - 1; cy <= y + 1; ++cy) for (int cx = x - 2; cx <= x + 2; ++cx) for (int cz = z - 2; cz <= z + 2; ++cz)
        if (read(cx,cy,cz) == HEART && each(cx,cy,cz)) return true;
    return false;
}
template<class Read> static bool find(Read read, int x, int y, int z, Spot &out)
{
    return hearts(read,x,y,z,[&](int cx, int cy, int cz) {
        const Spot m = {cx,cy,cz,facing(read,cx,cy,cz)};
        if (!m.face || !coke::covers(m,x,y,z)) return false;
        out = m;
        return true;
    });
}
static inline bool window(const Spot &m, int x, int y, int z)                    // these glow: the roof and the middles of the other three sides
{
    const int dx = x - (m.x - EAST[m.face]), dz = z - (m.z - SOUTH[m.face]);
    return y == m.y + 1 ? !dx && !dz : y == m.y && !dx != !dz && (x != m.x || z != m.z);
}

// Pictures, 48 x 48 a side, in 3 x 3 tiles. The middle row is a window all around, the middle of the roof is open.
// For each colour of metal: the three window tiles, the pool on the roof, the smeltery block.
enum { SIDE = 0, TOP = 9, FRONT = 18, HOT = 19, HOT_EACH = 5, HOT_POOL = 3, HOT_FRONT = 4, COLORS = 9, TILES = HOT + HOT_EACH * COLORS, PLAIN = -1 };
static inline int tile(const Spot &m, int x, int y, int z, int face, int color /* -1: cold */)
{
    const int dx = x - (m.x - EAST[m.face]), dz = z - (m.z - SOUTH[m.face]), row = m.y + 1 - y, hot = HOT + HOT_EACH * color;
    if (color >= COLORS) color = -1;
    if (face == 1) return row ? int(PLAIN) : !dx && !dz && color >= 0 ? hot + HOT_POOL : TOP + 3 * (dz + 1) + dx + 1;
    if (face < 2 || dx * EAST[face] + dz * SOUTH[face] != 1) return PLAIN;
    const int col = 1 + (face == 2 ? -dx : face == 3 ? dx : face == 4 ? dz : -dz);
    if (row != 1) return SIDE + 3 * row + col;
    if (face == m.face && col == 1) return color < 0 ? int(FRONT) : hot + HOT_FRONT;
    return color < 0 ? SIDE + 3 + col : hot + col;
}
// The part that tells whether a side is lit. The front asks the roof.
static inline void signal(const Spot &m, int face, int &x, int &y, int &z)
{
    const bool roof = face < 2 || face == m.face;
    x = m.x - EAST[m.face] + (roof ? 0 : EAST[face]), z = m.z - SOUTH[m.face] + (roof ? 0 : SOUTH[face]), y = m.y + roof;
}
} // namespace foundry
