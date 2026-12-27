#pragma once
// A 64 x 64 map around the player, one cell per block. Independent of the game and the SDK so
// that the PC tests run the same code. The client tick writes it and the display hook reads it.
//
// Cells are addressed by world position modulo 64. Walking only replaces the line that came into
// view. Every cell is one aligned word, so a reader sees either the old or the new colour.
#include <stdint.h>
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

namespace minimap {

enum { SIZE = 64, MASK = SIZE - 1, HALF = SIZE / 2, CELLS = SIZE * SIZE, COLORS = 52 };
// ABGR. Both look the same on screen, UNKNOWN still has to be sampled.
enum : uint32_t { UNKNOWN = 0xff241a15u, UNLOADED = 0xff241a14u };

// Map colours by the game's own colour number (MaterialColor +4). The game itself only stores an
// index into a texture pack table next to it.
static const uint32_t PALETTE[COLORS] = {   // RGB
    0x000000, 0x7fb238, 0xf7e9a3, 0xc7c7c7, 0xff0000, 0xa0a0ff, 0xa7a7a7, 0x007c00, 0xffffff, 0xa4a8b8,
    0x976d4d, 0x707070, 0x4040ff, 0x8f7748, 0xfffcf5, 0xd87f33, 0xb24cd8, 0x6699d8, 0xe5e533, 0x7fcc19,
    0xf27fa5, 0x4c4c4c, 0x999999, 0x4c7f99, 0x7f3fb2, 0x334cb2, 0x664c33, 0x667f33, 0x993333, 0x191919,
    0xfaee4d, 0x5cdbd5, 0x4a80ff, 0x00d93a, 0x815631, 0x700200, 0xd1b1a1, 0x9f5224, 0x95576c, 0x706c8a,
    0xba8524, 0x677535, 0xa04d4e, 0x392923, 0x876b62, 0x575c5c, 0x7a4958, 0x4c3e5c, 0x4c3223, 0x4c522a,
    0x8e3c2e, 0x251610
};
enum Shade { LOW = 180, FLAT = 220, HIGH = 255 };

inline uint32_t paint(int id, int shade)
{
    uint32_t rgb = PALETTE[id > 0 && id < COLORS ? id : 0];
    uint32_t r = (rgb >> 16) * shade / 255, g = (rgb >> 8 & 255) * shade / 255, b = (rgb & 255) * shade / 255;
    return 0xff000000u | b << 16 | g << 8 | r;
}

inline int index(int x, int z) { return (z & MASK) * SIZE + (x & MASK); }

struct Column { int color, height; };   // color 0: nothing to show, below 0: not loaded

struct Map {
    uint32_t cell[CELLS];
    uint8_t height[CELLS];
    int x, z, dim, sweep;
    bool ready, cave, fresh;   // fresh: some visible cells were never sampled

    void clear()
    {
        for (uint32_t &c : cell) __atomic_store_n(&c, uint32_t(UNKNOWN), __ATOMIC_RELAXED);
        for (uint8_t &h : height) h = 0;
        sweep = 0;
        fresh = true;
    }
    void forget(int cx, int cz)
    {
        int i = index(cx, cz);
        __atomic_store_n(&cell[i], uint32_t(UNKNOWN), __ATOMIC_RELAXED);
        height[i] = 0;
        fresh = true;
    }
    // Centre the map. Only lines that were out of view are cleared.
    void centre(int nx, int nz, int nd, bool under)
    {
        int dx = nx - x, dz = nz - z;
        if (!ready || nd != dim || under != cave || dx <= -SIZE || dx >= SIZE || dz <= -SIZE || dz >= SIZE) {
            clear();
        } else {
            for (int i = 0; i < (dx < 0 ? -dx : dx); ++i) {
                int column = dx > 0 ? nx + HALF - 1 - i : nx - HALF + i;
                for (int k = 0; k < SIZE; ++k) forget(column, nz - HALF + k);
            }
            for (int i = 0; i < (dz < 0 ? -dz : dz); ++i) {
                int row = dz > 0 ? nz + HALF - 1 - i : nz - HALF + i;
                for (int k = 0; k < SIZE; ++k) forget(nx - HALF + k, row);
            }
        }
        __atomic_store_n(&x, nx, __ATOMIC_RELAXED);
        __atomic_store_n(&z, nz, __ATOMIC_RELAXED);
        dim = nd;
        cave = under;
        ready = true;
    }
    void put(int cx, int cz, const Column &c)
    {
        int i = index(cx, cz);
        uint32_t color = UNLOADED;
        if (c.color >= 0) {
            // The line north of the top edge is out of view, its slot belongs to the bottom line.
            int north = cz == z - HALF ? 0 : height[index(cx, cz - 1)], h = c.height;
            color = paint(c.color, !north || h == north ? FLAT : h > north ? HIGH : LOW);
        }
        height[i] = c.color < 0 || c.height < 0 ? 0 : c.height > 255 ? 255 : c.height;
        __atomic_store_n(&cell[i], color, __ATOMIC_RELAXED);
    }
    // World position of cell number n, counted from the north-west corner.
    void at(int n, int &cx, int &cz) const { cx = x - HALF + (n & MASK); cz = z - HALF + (n >> 6 & MASK); }

    // New cells first, then a steady sweep from north to south. Sample until `more` says stop. Returns the number of columns read.
    template<class Sample, class More> int update(Sample sample, More more)
    {
        int done = 0, cx, cz;
        if (fresh) {
            for (int n = 0; n < CELLS; ++n) {
                at(n, cx, cz);
                if (cell[index(cx, cz)] != UNKNOWN) continue;
                if (!more(done)) return done;
                put(cx, cz, sample(cx, cz));
                ++done;
            }
            fresh = false;
        }
        while (done < CELLS && more(done)) {
            at(sweep, cx, cz);
            sweep = (sweep + 1) % CELLS;
            put(cx, cz, sample(cx, cz));
            ++done;
        }
        return done;
    }
};

// ---- picture ----
// The frame covers the outermost cells, so a line is exactly eight 64-byte cache lines.
enum { SCALE = 2, BOX = SIZE * SCALE, EDGE = SCALE, MARGIN = 16 };
enum : uint32_t { FRAME = 0xff6b4a35u, PLAYER = 0xffffffffu, NOSE = 0xff3030ffu };

// Game yaw: 0 looks south (+Z), 90 west. North is up on the map.
inline int octant(float yaw)
{
    float turns = yaw / 45 + 0.5f;
    int n = (int)turns;
    if (turns < n) --n;
    return n & 7;
}
// The player's own cells, 0 elsewhere. dx, dz from the centre.
inline uint32_t marker(int dx, int dz, int facing)
{
    static const signed char way[8][2] = {{0,1},{-1,1},{-1,0},{-1,-1},{0,-1},{1,-1},{1,0},{1,1}};
    if (dx >= -1 && dx <= 1 && dz >= -1 && dz <= 1) return PLAYER;
    for (int n = 2; n <= 3; ++n)
        if (dx == way[facing & 7][0] * n && dz == way[facing & 7][1] * n) return NOSE;
    return 0;
}
// ---- markers: where you respawn and where you last died ----
enum { HOME, DEATH, MARKS, MARK_REACH = HALF - 5 };   // a marker never touches the frame
struct Mark { int on, x, z; };
// Cell of a marker from the centre. Out of view it sits near the edge, in the right direction.
inline void place(int &dx, int &dz)
{
    const int ax = dx < 0 ? -dx : dx, az = dz < 0 ? -dz : dz, far = ax > az ? ax : az;
    if (far <= MARK_REACH) return;
    dx = (int)((int64_t)dx * MARK_REACH / far);
    dz = (int)((int64_t)dz * MARK_REACH / far);
}
// 7 x 7 cells: 1 outline, 2 body.
inline uint32_t markColor(int kind, int dx, int dz)
{
    static const char art[MARKS][7][8] = {
        {"..111..", ".11211.", "1122211", "1222221", "1121211", ".12121.", ".11111."},
        {"11...11", "1211121", "1122211", ".11211.", "1122211", "1211121", "11...11"}};
    static const uint32_t body[MARKS] = {0xff4fd6ffu, 0xff4040ffu};   // gold, red
    if (dx < -3 || dx > 3 || dz < -3 || dz > 3) return 0;
    const char c = art[kind][dz + 3][dx + 3];
    return c == '2' ? body[kind] : c == '1' ? 0xff100c0au : 0;
}
// The death marker has done its job once you are back at that place.
inline bool reached(int dx, int dy, int dz) { return dx * dx + dz * dz <= 9 && dy >= -4 && dy <= 4; }

// Double count cells. Runs on every frame, so it goes four at a time on the Vita.
inline void widen(const uint32_t *src, uint32_t *out, int count)
{
#ifdef __ARM_NEON
    for (; count >= 4; count -= 4, src += 4, out += 8) {
        uint32x4_t c = vld1q_u32(src);
        vst2q_u32(out, (uint32x4x2_t{{c, c}}));
    }
#endif
    for (; count > 0; --count, ++src, out += 2) out[0] = out[1] = *src;
}
// One line of the finished map, BOX pixels wide with the frame.
inline void paintLine(const Map &map, int cx, int cz, int line, int facing, uint32_t *row, const Mark *marks = nullptr)
{
    const uint32_t *src = map.cell + ((cz - HALF + line) & MASK) * SIZE;
    const int first = (cx - HALF) & MASK;
    widen(src + first, row, SIZE - first);
    widen(src, row + 2 * (SIZE - first), first);
    for (int i = 0; i < EDGE; ++i) row[i] = row[BOX - 1 - i] = FRAME;
    int dz = line - HALF;
    for (int kind = 0; marks && kind < MARKS; ++kind) {
        if (!marks[kind].on) continue;
        int mx = marks[kind].x, mz = marks[kind].z;   // already from the centre
        if (dz < mz - 3 || dz > mz + 3) continue;
        for (int dx = -3; dx <= 3; ++dx)
            if (uint32_t c = markColor(kind, dx, dz - mz)) row[2 * (HALF + mx + dx)] = row[2 * (HALF + mx + dx) + 1] = c;
    }
    if (dz < -3 || dz > 3) return;
    for (int dx = -3; dx <= 3; ++dx)
        if (uint32_t c = marker(dx, dz, facing)) row[2 * (HALF + dx)] = row[2 * (HALF + dx) + 1] = c;
}
} // namespace minimap
