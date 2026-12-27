#pragma once
#include "coke_oven.h"
#include "foundry_shell.h"

// The Fission Reactor as one machine: 3 wide, 4 high, 3 deep, hollow. The reactor block is the middle of a side, second
// row from below. Once the shell is whole its casings turn into parts, which find the reactor by looking around.
// No game calls, so pipes, labels, textures and the PC tests share these rules. Any thread.
namespace fission {
enum { CASING = ZM_BLOCK_ORES << 4 | 2, PART = ZM_BLOCK_ORES << 4 | 9, GLOW = PART + 1 /* a window over burning fuel */, CORE = ZM_BLOCK_INDUSTRY << 4 | 1 };
using coke::EAST; using coke::SOUTH; using coke::Spot; using coke::near;       // Spot: the reactor block and the way it looks

static inline bool part(int code) { return code == PART || code == GLOW; }
static inline bool wall(int code) { return code == CASING || part(code); }
static inline bool port(int code) { return code == (ZM_BLOCK_PIPEZ << 4 | 5) || code == (ZM_BLOCK_PIPEZ << 4 | 9); }  // below the reactor block a pipe or cable may be built in
static inline bool still(int code) { return code == (8 << 4) || code == (9 << 4); }
static inline bool covers(const Spot &m, int x, int y, int z)
{
    return near(x,m.x - EAST[m.face]) && near(z,m.z - SOUTH[m.face]) && y >= m.y - 1 && y <= m.y + 2;
}
template<class Each> static bool box(const Spot &m, Each each)                   // all 33 cells of the shell but the reactor. false as soon as each() is
{
    const int cx = m.x - EAST[m.face], cz = m.z - SOUTH[m.face];
    for (int y = m.y - 1; y <= m.y + 2; ++y) for (int x = cx - 1; x <= cx + 1; ++x) for (int z = cz - 1; z <= cz + 1; ++z) {
        if ((x == m.x && y == m.y && z == m.z) || (x == cx && z == cz && (y == m.y || y == m.y + 1))) continue;
        if (!each(x,y,z)) return false;
    }
    return true;
}
// Is there a complete shell around a reactor block at x, y, z? 0 or the way it looks. read(x,y,z) gives id << 4 | data, negative if unloaded.
template<class Read> static int whole(Read read, int x, int y, int z, bool *wet = nullptr)
{
    if (y < 1 || y > 253) return 0;
    for (int face = 2; face < 6; ++face) {
        const Spot m = {x,y,z,face};
        const int low = read(x - EAST[face],y,z - SOUTH[face]), high = read(x - EAST[face],y + 1,z - SOUTH[face]);
        auto inner = [](int code) { return code == 0 || code >> 4 == 8 || code >> 4 == 9; };
        if (!inner(low) || !inner(high)) continue;
        if (!box(m,[&](int a, int b, int c) { const int code = read(a,b,c); return wall(code) || (a == x && c == z && b == y - 1 && port(code)); })) continue;
        if (wet) *wet = still(low) || still(high);
        return face;
    }
    return 0;
}
// Cheap: the way a reactor block looks if the middles of its shell are parts. For pictures and lookups.
template<class Read> static int facing(Read read, int x, int y, int z)
{
    for (int face = 2; face < 6; ++face) {
        const int e = EAST[face], s = SOUTH[face], cx = x - e, cz = z - s;
        if (part(read(cx,y + 2,cz)) && part(read(cx,y - 1,cz)) && part(read(cx - e,y,cz - s)) && part(read(x + s,y,z + e)) && part(read(x - s,y,z - e))) return face;
    }
    return 0;
}
// Asks each(spot) for every reactor block whose shell could hold x, y, z, until it says true.
template<class Read, class Each> static bool cores(Read read, int x, int y, int z, Each each)
{
    for (int cy = y - 2; cy <= y + 1; ++cy) for (int cx = x - 2; cx <= x + 2; ++cx) for (int cz = z - 2; cz <= z + 2; ++cz)
        if (read(cx,cy,cz) == CORE && each(cx,cy,cz)) return true;
    return false;
}
template<class Read> static bool find(Read read, int x, int y, int z, Spot &out) // the reactor a part belongs to
{
    return cores(read,x,y,z,[&](int cx, int cy, int cz) {
        const Spot m = {cx,cy,cz,facing(read,cx,cy,cz)};
        if (!m.face || !fission::covers(m,x,y,z)) return false;
        out = m;
        return true;
    });
}
static inline bool window(const Spot &m, int x, int y, int z)                    // these glow: the middles of the sides and of the roof
{
    const int dx = x - (m.x - EAST[m.face]), dz = z - (m.z - SOUTH[m.face]);
    return y == m.y + 2 ? !dx && !dz : y >= m.y && !dx != !dz;
}

// Pictures: 48 x 64 a side and 48 x 48 the roof, cut into tiles. Only the two middle rows have windows.
enum { SIDE = 0, SIDE_LIT = 12, FRONT = 18, FRONT_LIT = 24, TOP = 30, TOP_LIT = 39, TILES = 40, PLAIN = -1 };
static inline int tile(const Spot &m, int x, int y, int z, int face, bool lit)
{
    const int dx = x - (m.x - EAST[m.face]), dz = z - (m.z - SOUTH[m.face]), row = m.y + 2 - y;
    if (face == 1) return !row ? !dx && !dz && lit ? int(TOP_LIT) : TOP + 3 * (dz + 1) + dx + 1 : int(PLAIN);
    if (face < 2 || dx * EAST[face] + dz * SOUTH[face] != 1) return PLAIN;       // the floor, and what looks into the core
    const int col = 1 + (face == 2 ? -dx : face == 3 ? dx : face == 4 ? dz : -dz);
    if (row < 1 || row > 2) return SIDE + 3 * row + col;
    if (face == m.face) return (lit ? FRONT_LIT : FRONT) + 3 * (row - 1) + col;
    return lit ? SIDE_LIT + 3 * (row - 1) + col : SIDE + 3 * row + col;
}
// The part that tells whether the windows of a side are lit.
static inline void signal(const Spot &m, int face, int &x, int &y, int &z)
{
    x = m.x - EAST[m.face] + (face > 1 ? EAST[face] : 0), z = m.z - SOUTH[m.face] + (face > 1 ? SOUTH[face] : 0), y = m.y + (face > 1 ? 1 : 2);
}
} // namespace fission

// Machines larger than a block. Pipes start at every outer place of them.
namespace bigMachine {
static inline bool part(int code) { return coke::part(code) || fission::part(code) || foundry::part(code); }
struct Outline { int x, y, z, high; };                                           // lowest north-west corner. high 0: a single block
template<class Read> static Outline outline(Read read, int x, int y, int z)
{
    const int code = read(x,y,z);
    if (const int face = coke::facing(code)) return {x - coke::EAST[face] - 1,y - 1,z - coke::SOUTH[face] - 1,3};
    if (const int side = code == foundry::HEART ? foundry::facing(read,x,y,z) : 0) return {x - coke::EAST[side] - 1,y - 1,z - coke::SOUTH[side] - 1,3};
    const int face = code == fission::CORE ? fission::facing(read,x,y,z) : 0;
    return face ? Outline{x - coke::EAST[face] - 1,y - 1,z - coke::SOUTH[face] - 1,4} : Outline{x,y,z,0};
}
static inline int places(const Outline &o) { return o.high ? 18 + 12 * o.high : 0; }
static inline void place(const Outline &o, int at, int &side, int &x, int &y, int &z)
{
    if (at < 18) { side = at / 9; x = o.x + at % 3; z = o.z + at / 3 % 3; y = side ? o.y + o.high : o.y - 1; return; }
    at -= 18;
    side = 2 + at / (3 * o.high);
    at %= 3 * o.high;
    y = o.y + at / 3;
    const int u = at % 3;
    x = side < 4 ? o.x + u : side == 4 ? o.x - 1 : o.x + 3;
    z = side > 3 ? o.z + u : side == 2 ? o.z - 1 : o.z + 3;
}
// The block that holds what the machine at x, y, z holds.
template<class Read> static bool heart(Read read, int &x, int &y, int &z)
{
    const int code = read(x,y,z);
    coke::Spot m;
    if (coke::part(code) ? !coke::find(read,x,y,z,m) : foundry::part(code) ? !foundry::find(read,x,y,z,m) : !fission::part(code) || !fission::find(read,x,y,z,m)) return false;
    x = m.x, y = m.y, z = m.z;
    return true;
}
} // namespace bigMachine
