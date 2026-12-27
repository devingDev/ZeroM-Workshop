// The minimap's scrolling, colours, time limit and marker against a made-up world.
#include "../include/minimap.h"
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <memory>
using namespace minimap;

static Column world(int x, int z)
{
    int h = 60 + ((x * 7 + z * 13) & 15);
    return {1 + ((x * 31 ^ z * 17) & 0x7fffffff) % (COLORS - 1), h};
}
static uint32_t expected(const Map &m, int x, int z)
{
    int h = world(x, z).height, n = z == m.z - HALF ? h : world(x, z - 1).height;
    return paint(world(x, z).color, h == n ? FLAT : h > n ? HIGH : LOW);
}
static void whole(const Map &m)
{
    for (int z = m.z - HALF; z < m.z + HALF; ++z)
        for (int x = m.x - HALF; x < m.x + HALF; ++x) assert(m.cell[index(x, z)] == expected(m, x, z));
}
static int unknown(const Map &m)
{
    int n = 0;
    for (uint32_t c : m.cell) n += c == UNKNOWN;
    return n;
}
static int run(Map &m, int limit)
{
    return m.update([&](int x, int z) {
        assert(x >= m.x - HALF && x < m.x + HALF && z >= m.z - HALF && z < m.z + HALF);
        return world(x, z);
    }, [=](int done) { return done < limit; });
}

static void markers()
{
    // Always inside the frame, never on the wrong side, exact while in view.
    for (int x = -900; x <= 900; x += 7)
        for (int z = -900; z <= 900; z += 11) {
            int dx = x, dz = z;
            place(dx, dz);
            assert(dx >= -MARK_REACH && dx <= MARK_REACH && dz >= -MARK_REACH && dz <= MARK_REACH);
            assert(dx * x >= 0 && dz * z >= 0);
            const bool seen = abs(x) <= MARK_REACH && abs(z) <= MARK_REACH;
            assert(seen ? dx == x && dz == z : abs(dx) == MARK_REACH || abs(dz) == MARK_REACH);
            assert(seen || std::abs((long)dx * z - (long)dz * x) <= std::max(abs(x), abs(z)));   // same direction
        }
    std::unique_ptr<Map> m(new Map());
    m->centre(5, -9, 0, false);
    m->update([](int, int) { return Column{1, 64}; }, [](int) { return true; });
    uint32_t plain[BOX], row[BOX + 2];
    for (int at : {-MARK_REACH, 0, 11, (int)MARK_REACH}) {
        Mark marks[MARKS] = {{1, at, -at}, {1, -at, at}};
        int gold = 0, red = 0, changed = 0;
        for (int line = 1; line < SIZE - 1; ++line) {
            row[0] = row[BOX + 1] = 0x12345678;
            paintLine(*m, m->x, m->z, line, 0, plain);
            paintLine(*m, m->x, m->z, line, 0, row + 1, marks);
            assert(row[0] == 0x12345678 && row[BOX + 1] == 0x12345678 && row[1] == FRAME && row[BOX] == FRAME);
            for (int i = 0; i < BOX; ++i) {
                gold += row[i + 1] == 0xff4fd6ffu;
                red += row[i + 1] == 0xff4040ffu;
                changed += row[i + 1] != plain[i];
            }
        }
        assert(changed && red && (gold || !at));   // both at your feet: the newer matter, the death, is on top
        marks[HOME].on = marks[DEATH].on = 0;
        paintLine(*m, m->x, m->z, HALF - at, 0, plain);
        paintLine(*m, m->x, m->z, HALF - at, 0, row, marks);
        assert(!std::memcmp(plain, row, sizeof plain));
    }
    assert(reached(3, 0, 0) && reached(-2, 4, 2) && !reached(3, 0, 1) && !reached(0, 5, 0));
    puts("PASS  minimap: home and death markers in view, at the edge, hidden and reached");
}

int main()
{
    markers();
    std::unique_ptr<Map> store(new Map());
    Map &m = *store;
    const int starts[][2] = {{0, 0}, {111, 257}, {-1, -1}, {-30000, 29999}};
    for (auto &s : starts) {
        m.ready = false;
        m.centre(s[0], s[1], 0, false);
        assert(unknown(m) == CELLS);
        for (int t = 0; t < 2 * SIZE; ++t) assert(run(m, SIZE) == SIZE);
        whole(m);
        // Walking: only the new line is unknown, and one tick fills it.
        const int steps[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, -1}, {3, -2}};
        for (auto &d : steps) {
            m.centre(m.x + d[0], m.z + d[1], 0, false);
            int ax = d[0] < 0 ? -d[0] : d[0], az = d[1] < 0 ? -d[1] : d[1];
            assert(unknown(m) == (ax + az) * SIZE - ax * az);
            run(m, (ax + az) * SIZE);
            assert(!unknown(m));
            for (int t = 0; t < 2 * SIZE; ++t) run(m, SIZE);
            whole(m);
        }
    }
    // A jump, another dimension and the cave view all start over.
    m.centre(m.x + SIZE, m.z, 0, false);
    assert(unknown(m) == CELLS);
    run(m, CELLS);
    m.centre(m.x, m.z, -1, false);
    assert(unknown(m) == CELLS);
    run(m, CELLS);
    m.centre(m.x, m.z, -1, true);
    assert(unknown(m) == CELLS);
    // Stopping early loses nothing, and a stopped tick does no work.
    assert(run(m, 0) == 0 && unknown(m) == CELLS);
    for (int left = CELLS; left > 0; left -= 24) assert(unknown(m) == left), run(m, 24);
    assert(!unknown(m));
    assert(run(m, 2 * CELLS) == CELLS);

    // Missing chunks and colours outside the table never read past it.
    m.put(m.x, m.z, {-1, 0});
    assert(m.cell[index(m.x, m.z)] == UNLOADED);
    m.put(m.x, m.z, {999, 9999});
    assert(m.cell[index(m.x, m.z)] == 0xff000000u && m.height[index(m.x, m.z)] == 255);
    assert(paint(4, HIGH) == 0xff0000ffu && paint(8, HIGH) == 0xffffffffu);
    std::puts("PASS  minimap: scrolling, negative positions, sweep, early stop and missing chunks");

    assert(octant(0) == 0 && octant(90) == 2 && octant(180) == 4 && octant(-180) == 4 && octant(270) == 6 &&
           octant(-90) == 6 && octant(359) == 0 && octant(-23) == 7 && octant(3600 + 45) == 1);
    assert(marker(0, -3, octant(180)) == NOSE && marker(0, 3, octant(180)) == 0 && marker(3, 0, octant(270)) == NOSE);
    m.centre(m.x + 5, m.z - 9, -1, true);   // the picture starts in the middle of a stored line
    run(m, CELLS);
    uint32_t row[BOX + 2];
    int noses = 0, players = 0;
    for (int line = 0; line < SIZE; ++line) {
        row[0] = row[BOX + 1] = 0x12345678;
        paintLine(m, m.x, m.z, line, 3, row + 1);
        assert(row[0] == 0x12345678 && row[BOX + 1] == 0x12345678 && row[1] == FRAME && row[BOX] == FRAME);
        for (int i = 0; i < BOX; ++i) {
            assert(row[i + 1] >> 24 == 255);
            noses += row[i + 1] == NOSE;
        }
        for (int x = 1; x < SIZE - 1; ++x)
            if (!marker(x - HALF, line - HALF, 3)) {
                uint32_t c = m.cell[index(m.x - HALF + x, m.z - HALF + line)];
                assert(row[1 + 2 * x] == c && row[2 + 2 * x] == c);
            }
        for (int dx = -1; dx <= 1; ++dx) players += row[1 + 2 * (HALF + dx)] == PLAYER && line >= HALF - 1 && line <= HALF + 1;
    }
    assert(noses == 4 && players == 9);
    std::puts("PASS  minimap: north up, player marker in eight directions, frame and row guards");
}
