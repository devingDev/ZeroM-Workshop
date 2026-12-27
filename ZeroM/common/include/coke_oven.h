#pragma once
#include "zerom_blocks.h"

// The big Coke Oven: 27 Coke Oven Bricks as a solid 3x3x3. Once whole, the middle of its front is the mouth, a
// machine of block 283 whose data is the way it faces, and the 26 others are parts that find it by looking around.
// No game calls, so pipes, labels, textures and the PC tests share these rules. Any thread.
// A wand pays for the whole layer before any brick may turn into a machine.
// Server thread, same placement check as a hand-placed brick.
#define COKE_PLACEMENT_SERVICE "workshop.ovenBrick.v1"
namespace coke {
typedef bool (*FinishBrick)(void *level, void *player, int x, int y, int z);
enum { BRICK = ZM_BLOCK_ORES << 4 | 6, PART = BRICK + 1, GLOW = BRICK + 2 /* the part below a burning mouth */, COMPACT = ZM_BLOCK_WORKSHOP << 4 };
static const signed char EAST[] = {0,0,0,0,-1,1}, SOUTH[] = {0,0,-1,1,0,0};     // by face: down, up, north, south, west, east
struct Spot { int x, y, z, face; };                                              // the mouth and the way it looks

static inline bool part(int code) { return code == PART || code == GLOW; }
static inline int facing(int code) { return code > COMPACT && code <= COMPACT + 4 ? code - COMPACT + 1 : 0; }      // 2..5, 0: no mouth
static inline int mouth(int face) { return COMPACT + face - 1; }
static inline bool near(int a, int b) { return a - b <= 1 && b - a <= 1; }
static inline bool covers(const Spot &m, int x, int y, int z)
{
    return near(x,m.x - EAST[m.face]) && near(y,m.y) && near(z,m.z - SOUTH[m.face]);
}
// The oven a part belongs to. read(x,y,z) gives id << 4 | data.
template<class Read> static bool find(Read read, int x, int y, int z, Spot &out)
{
    for (int dy = -1; dy <= 1; ++dy) for (int dx = -2; dx <= 2; ++dx) for (int dz = -2; dz <= 2; ++dz) {
        if (dx * dx + dz * dz == 8) continue;
        const Spot m = {x + dx,y + dy,z + dz,facing(read(x + dx,y + dy,z + dz))};
        if (m.face && covers(m,x,y,z)) { out = m; return true; }
    }
    return false;
}
template<class Each> static bool cube(const Spot &m, Each each)                  // false as soon as each() is
{
    const int cx = m.x - EAST[m.face], cz = m.z - SOUTH[m.face];
    for (int y = m.y - 1; y <= m.y + 1; ++y) for (int x = cx - 1; x <= cx + 1; ++x) for (int z = cz - 1; z <= cz + 1; ++z)
        if ((x != m.x || y != m.y || z != m.z) && !each(x,y,z)) return false;
    return true;
}
template<class Read> static bool whole(Read read, const Spot &m)
{
    return cube(m,[&](int x, int y, int z) { return part(read(x,y,z)); });
}
// Where a new oven stands once the brick at x, y, z is there. face: the side towards the builder.
template<class Read> static bool plan(Read read, int x, int y, int z, int face, Spot &out)
{
    auto loose = [&](int a, int b, int c) {
        const int code = read(a,b,c);
        Spot other;
        return code == BRICK || (part(code) && !find(read,a,b,c,other));         // left over from an oven that is gone
    };
    if (face < 2 || face > 5 || !loose(x,y,z)) return false;
    for (int cy = y - 1; cy <= y + 1; ++cy) for (int cx = x - 1; cx <= x + 1; ++cx) for (int cz = z - 1; cz <= z + 1; ++cz) {
        const Spot m = {cx + EAST[face],cy,cz + SOUTH[face],face};
        if (loose(m.x,m.y,m.z) && cube(m,loose)) { out = m; return true; }
    }
    return false;
}

// Pictures: the four sides and the top are 48 x 48, cut into 3 x 3 tiles. The mouth fills two tiles of the front.
enum { SIDE = 0, TOP = 9, FRONT = 18 /* mouth, below it */, FIRE = 20, PLAIN = 22, TILES };
static inline int tile(const Spot &m, int x, int y, int z, int face, bool lit)
{
    const int dx = x - (m.x - EAST[m.face]), dz = z - (m.z - SOUTH[m.face]), row = m.y + 1 - y;
    if (face == 1) return TOP + 3 * (dz + 1) + dx + 1;
    if (face < 2) return PLAIN;
    const int col = 1 + (face == 2 ? -dx : face == 3 ? dx : face == 4 ? dz : -dz);       // from the left, looking at it
    if (face == m.face && col == 1 && row) return (lit ? FIRE : FRONT) + row - 1;
    return SIDE + 3 * row + col;
}
} // namespace coke
