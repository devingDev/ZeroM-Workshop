// Leaves out land that is buried under solid ground. Pure rules, used by terrain.cpp and the PC tests.
// Whatever is not known for certain is drawn.
#pragma once
#include <stdint.h>

namespace terrain {
enum { SPAN = 64, MISSING = -1, UNKNOWN = -2 };   // chunks from -32 to 31 cover the largest Vita world
enum { NEAR = 40, FAR = 112 };                    // blocks from the eye to the middle of a section
enum Side { WEST, EAST, NORTH, SOUTH };           // x = 0, x = 15, z = 0, z = 15

// Heights of the highest solid block: the lowest of all 256 columns, and of the 16 along each side.
struct Ground {
    int16_t low, side[4];
    void fill(int v) { low = side[0] = side[1] = side[2] = side[3] = (int16_t)v; }
};
struct Eye { double x, y, z; };

struct Land {
    Ground ground[SPAN * SPAN];
    uint8_t stale[SPAN * SPAN];     // set by a block change on any thread, cleared before the chunk is read again

    static int index(int cx, int cz)
    {
        cx += SPAN / 2;
        cz += SPAN / 2;
        return cx < 0 || cz < 0 || cx >= SPAN || cz >= SPAN ? -1 : cz * SPAN + cx;
    }
    void clear()
    {
        for (int i = 0; i < SPAN * SPAN; ++i) {
            ground[i].fill(UNKNOWN);
            __atomic_store_n(&stale[i], 0, __ATOMIC_RELAXED);
        }
    }
    bool settled(int i) const { return ground[i].low != UNKNOWN && !__atomic_load_n(&stale[i], __ATOMIC_ACQUIRE); }

    // A block changed somewhere in this box. Below the lowest roof it cannot open anything to the sky.
    void changed(int x0, int z0, int x1, int y1, int z1)
    {
        for (int cz = z0 >> 4; cz <= z1 >> 4; ++cz)
            for (int cx = x0 >> 4; cx <= x1 >> 4; ++cx) {
                const int i = index(cx, cz);
                if (i >= 0 && y1 >= __atomic_load_n(&ground[i].low, __ATOMIC_RELAXED))
                    __atomic_store_n(&stale[i], 1, __ATOMIC_RELEASE);
            }
    }
    // top(x, z) gives the highest solid block of a column.
    template<class Top> void read(int i, Top top)
    {
        __atomic_store_n(&stale[i], 0, __ATOMIC_RELEASE);
        Ground g;
        g.fill(255);
        for (int z = 0; z < 16; ++z)
            for (int x = 0; x < 16; ++x) {
                const int16_t h = (int16_t)top(x, z);
                if (h < g.low) g.low = h;
                if (x == 0 && h < g.side[WEST]) g.side[WEST] = h;
                if (x == 15 && h < g.side[EAST]) g.side[EAST] = h;
                if (z == 0 && h < g.side[NORTH]) g.side[NORTH] = h;
                if (z == 15 && h < g.side[SOUTH]) g.side[SOUTH] = h;
            }
        ground[i] = g;
    }

    // Nothing is left out for an eye with ground higher than itself on several sides: a ravine or a pit
    // looks straight into the caves around it.
    template<class Need> bool sunk(const Eye &eye, int cx, int cz, Need need)
    {
        int higher = 0;
        for (int dz = -1; dz <= 1; ++dz)
            for (int dx = -1; dx <= 1; ++dx) {
                const Ground *g = dx || dz ? need(cx + dx, cz + dz) : nullptr;
                if (g && g->low > eye.y) ++higher;
            }
        return higher >= 3;
    }
    // need(cx, cz) returns a settled chunk, or null when it is not there or not read yet.
    template<class Need> bool buried(const Eye &eye, int x, int y, int z, Need need)
    {
        const double dx = x + 8 - eye.x, dy = y + 8 - eye.y, dz = z + 8 - eye.z, d = dx * dx + dy * dy + dz * dz;
        if (d < NEAR * NEAR) return false;
        const int cx = x >> 4, cz = z >> 4, above = y + 16;
        const Ground *g = need(cx, cz);
        if (!g || g->low < above) return false;
        static const struct { int8_t x, z; Side faces; } next[] = {{-1, 0, EAST}, {1, 0, WEST}, {0, -1, SOUTH}, {0, 1, NORTH}};
        const bool far = d >= FAR * FAR;
        for (const auto &n : next) {
            g = need(cx + n.x, cz + n.z);
            if (!g || (far ? g->side[n.faces] : g->low) < above) return false;
        }
        for (int k = 0; !far && k < 4; ++k) {
            g = need(cx + (k & 1 ? 1 : -1), cz + (k & 2 ? 1 : -1));
            if (!g || g->low < above) return false;
        }
        return true;
    }
};
} // namespace terrain
