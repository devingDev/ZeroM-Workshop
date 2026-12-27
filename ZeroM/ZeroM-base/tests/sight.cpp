// Sight: every section a line of sight passes through must be found, in caves, houses and open land.
#include "../include/sight.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <memory>
#include <random>
#include <vector>

using namespace sight;
enum { S = 6, SIZE = S * 16 };                          // sections each way
struct World {
    std::vector<uint8_t> solid = std::vector<uint8_t>(SIZE * SIZE * SIZE);
    uint8_t &at(int x, int y, int z) { return solid[size_t((y * SIZE + z) * SIZE + x)]; }
    bool in(int x, int y, int z) const { return x >= 0 && y >= 0 && z >= 0 && x < SIZE && y < SIZE && z < SIZE; }
    void box(int x, int y, int z, int w, int h, int d, int v)
    {
        for (int j = y; j < y + h; ++j) for (int k = z; k < z + d; ++k) for (int i = x; i < x + w; ++i) if (in(i, j, k)) at(i, j, k) = uint8_t(v);
    }
    void cells(int cx, int cy, int cz, Cells &c)
    {
        c.clear();
        for (int y = 0; y < 16; ++y) for (int z = 0; z < 16; ++z) for (int x = 0; x < 16; ++x)
            if (at(cx * 16 + x, cy * 16 + y, cz * 16 + z)) c.set(x, y, z);
    }
};

int main()
{
    std::mt19937 rng(57);
    auto roll = [&](int n) { return int(rng() % unsigned(n)); };
    static Stack todo;
    for (int a = 0; a < 6; ++a) for (int b = 0; b < 6; ++b) if (a != b) assert(link(a, b) == link(b, a));
    unsigned pairs = 0;
    for (int a = 0; a < 6; ++a) for (int b = a + 1; b < 6; ++b) pairs |= 1u << link(a, b);
    assert(pairs == ALL_LINKS);

    // One wall across a section parts west from east and nothing else.
    Cells c;
    c.clear();
    for (int y = 0; y < 16; ++y) for (int z = 0; z < 16; ++z) c.set(7, y, z);
    assert(links(c, todo) == (ALL_LINKS & ~(1u << link(WEST, EAST))));
    for (auto &a : c.row) for (auto &r : a) r = 0xFFFF;
    assert(links(c, todo) == 0);

    std::unique_ptr<Map> map(new Map);
    std::unique_ptr<Reach> reach(new Reach);
    map->clear();
    assert(map->get(3, 4, 5, 0) == ALL_LINKS && !map->put(3, 4, 5, 0, ALL_LINKS) && map->put(3, 4, 5, 0, 5) && map->get(3, 4, 5, 0) == 5);
    assert(map->get(35, 4, 5, 0) == ALL_LINKS && map->get(3, 4, 37, 0) == ALL_LINKS && map->get(3, 4, 5, 1) == ALL_LINKS && map->get(-29, 4, 5, 0) == ALL_LINKS);

    long lines = 0, passed = 0, hidden = 0, all = 0;
    for (int run = 0; run < 120; ++run) {
        World w;
        const int kind = run % 4;
        if (kind != 3) w.box(0, 0, 0, SIZE, kind == 1 ? SIZE / 2 : SIZE, SIZE, 1);
        for (int n = kind == 3 ? 60 : 90; n; --n) {     // rooms, tunnels and shafts, or blocks and walls in the open
            const int t = roll(4), len = 5 + roll(40);
            w.box(roll(SIZE), roll(SIZE), roll(SIZE), t == 0 ? len : 1 + roll(9), t == 1 ? len : 1 + roll(5), t == 2 ? len : 1 + roll(9), kind == 3);
        }
        // Some sections are unknown, as while the land is still being built.
        map->clear();
        const int ox = roll(400) - 200, oz = roll(400) - 200, dim = roll(3) - 1;
        for (int cy = 0; cy < S; ++cy) for (int cz = 0; cz < S; ++cz) for (int cx = 0; cx < S; ++cx) {
            if (run % 5 == 0 && !roll(6)) continue;
            w.cells(cx, cy, cz, c);
            map->put(ox + cx, cy, oz + cz, dim, links(c, todo));
        }
        for (int stand = 0; stand < 6; ++stand) {
            int x, y, z, tries = 0;
            do { x = roll(SIZE); y = roll(SIZE); z = roll(SIZE); } while (w.at(x, y, z) && ++tries < 5000);
            if (w.at(x, y, z)) continue;
            w.cells(x >> 4, y >> 4, z >> 4, c);
            const unsigned exits = flood(c, x & 15, y & 15, z & 15, todo);
            reach->find(*map, dim, ox + (x >> 4), y >> 4, oz + (z >> 4), exits);
            for (int k = 0; k < S * S * S; ++k) { ++all; hidden += !reach->has(ox + k % S, k / S % S, oz + k / S / S); }
            std::uniform_real_distribution<double> unit(0, 1), dir(-1, 1);
            const double ex = x + unit(rng), ey = y + unit(rng), ez = z + unit(rng);
            for (int n = 0; n < 3000; ++n, ++lines) {
                const double d[3] = {dir(rng), dir(rng) * (n & 1 ? 1 : 0.1), dir(rng)}, e[3] = {ex, ey, ez};
                int p[3] = {x, y, z};
                double next[3], step[3];
                for (int i = 0; i < 3; ++i) {
                    step[i] = std::fabs(1 / d[i]);
                    next[i] = ((d[i] > 0 ? p[i] + 1 : p[i]) - e[i]) / d[i];
                }
                for (;;) {
                    if (!reach->has(ox + (p[0] >> 4), p[1] >> 4, oz + (p[2] >> 4))) {
                        std::printf("run %d: section %d %d %d is missing\n", run, p[0] >> 4, p[1] >> 4, p[2] >> 4);
                        return 1;
                    }
                    ++passed;
                    if (w.at(p[0], p[1], p[2])) break;  // the block that stops the line is seen as well
                    const int i = next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : (next[1] < next[2] ? 1 : 2);
                    p[i] += d[i] > 0 ? 1 : -1;
                    next[i] += step[i];
                    if (!w.in(p[0], p[1], p[2])) break;
                }
            }
        }
    }
    assert(hidden > all / 4);
    std::printf("Sight: %ld lines through %ld blocks, no section missing, %ld%% of the sections hidden\n", lines, passed, hidden * 100 / all);
}
