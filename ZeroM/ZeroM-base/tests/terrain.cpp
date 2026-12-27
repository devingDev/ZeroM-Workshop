// Terrain skipping against made-up land: nothing that touches an open column may ever be left out.
#include "../include/terrain.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
using namespace terrain;

enum { CHUNKS = 24, SIZE = CHUNKS * 16 };
struct World {
    std::vector<int> top = std::vector<int>(SIZE * SIZE, 64);
    int &at(int x, int z) { return top[(z + SIZE / 2) * SIZE + x + SIZE / 2]; }
    static bool inside(int x, int z) { return x >= -SIZE / 2 && z >= -SIZE / 2 && x < SIZE / 2 && z < SIZE / 2; }
    void box(int x0, int z0, int x1, int z1, int h)
    {
        for (int z = z0; z <= z1; ++z)
            for (int x = x0; x <= x1; ++x) if (inside(x, z)) at(x, z) = h;
    }
};
struct Need {
    Land &land;
    World &world;
    const Ground *operator()(int cx, int cz)
    {
        const int i = Land::index(cx, cz);
        if (i < 0) return nullptr;
        if (!land.settled(i)) {
            if (World::inside(cx * 16, cz * 16)) land.read(i, [&](int x, int z) { return world.at(cx * 16 + x, cz * 16 + z); });
            else land.read(i, [](int, int) { return (int)MISSING; });
        }
        return land.ground[i].low < 0 ? nullptr : &land.ground[i];
    }
};
static double distance2(const Eye &e, int x, int y, int z)
{
    const double a = x + 8 - e.x, b = y + 8 - e.y, c = z + 8 - e.z;
    return a * a + b * b + c * c;
}
// Every column of the section and the ones it touches must have solid ground above it.
static void check(World &w, const Eye &eye, int x, int y, int z)
{
    const double d = distance2(eye, x, y, z);
    assert(d >= NEAR * NEAR);
    const int reach = d < FAR * FAR ? 16 : 1;
    for (int k = z - reach; k < z + 16 + reach; ++k)
        for (int i = x - reach; i < x + 16 + reach; ++i) {
            const bool corner = (i < x || i > x + 15) && (k < z || k > z + 15);
            if (reach == 1 && corner) continue;      // a corner shares no face
            assert(World::inside(i, k) && w.at(i, k) >= y + 16);
        }
}
static int sweep(Land &land, World &w, const Eye &eye)
{
    Need need = {land, w};
    int skipped = 0;
    for (int cz = -CHUNKS / 2 - 1; cz <= CHUNKS / 2; ++cz)
        for (int cx = -CHUNKS / 2 - 1; cx <= CHUNKS / 2; ++cx)
            for (int y = 0; y < 256; y += 16)
                if (land.buried(eye, cx * 16, y, cz * 16, need)) { check(w, eye, cx * 16, y, cz * 16); ++skipped; }
    return skipped;
}

int main()
{
    std::unique_ptr<Land> land(new Land);
    srand(1);
    int skipped = 0, sections = 0;
    for (int round = 0; round < 60; ++round) {
        World w;
        for (int k = 0; k < 40; ++k) {      // plateaus, cliffs on and off chunk borders, pits and single shafts
            const int x = rand() % SIZE - SIZE / 2, z = rand() % SIZE - SIZE / 2, a = k & 3 ? rand() % 60 : 0, b = k & 3 ? rand() % 60 : 0;
            const int sx = k & 4 ? x & ~15 : x, sz = k & 4 ? z & ~15 : z;
            w.box(sx, sz, sx + (k & 4 ? a | 15 : a), sz + (k & 4 ? b | 15 : b), 5 + rand() % 120);
        }
        land->clear();
        for (int e = 0; e < 4; ++e) {
            const Eye eye = {double(rand() % SIZE - SIZE / 2), double(40 + rand() % 180), double(rand() % SIZE - SIZE / 2)};
            skipped += sweep(*land, w, eye);
            sections += CHUNKS * CHUNKS * 5;
        }
        // Dig and build, tell the land, look again.
        const Eye high = {0, 200, 0};
        for (int k = 0; k < 30; ++k) {
            const int x = rand() % SIZE - SIZE / 2, z = rand() % SIZE - SIZE / 2, before = w.at(x, z), now = rand() % 130;
            w.at(x, z) = now;
            land->changed(x - 1, z - 1, x + 1, (before > now ? before : now) + 1, z + 1);
        }
        sweep(*land, w, high);
    }
    assert(skipped > sections / 20);

    // Flat land seen from high up: everything below the top section goes, except at the edge of the world.
    World flat;
    land->clear();
    Need need = {*land, flat};
    const Eye up = {0, 200, 0};
    assert(land->buried(up, 0, 32, 0, need) && land->buried(up, 0, 0, 0, need));
    assert(land->buried(up, 0, 48, 0, need) && !land->buried(up, 0, 64, 0, need));
    assert(!land->buried(up, SIZE / 2 - 16, 0, 0, need));               // its neighbour is not loaded
    assert(!land->buried({8, 66, 8}, 0, 32, 0, need));                  // close to the eye
    // One open shaft in the chunk shows the section, and so does one along the touching edge.
    flat.at(5, 5) = 10;
    land->changed(4, 4, 6, 65, 6);
    assert(!land->buried(up, 0, 32, 0, need) && land->buried(up, 0, 32, 32, need));
    flat.at(16, 37) = 10;
    land->changed(15, 36, 17, 65, 38);
    assert(!land->buried(up, 0, 32, 32, need));
    // A change under the lowest roof does not cost a new reading. Unknown chunks are always drawn.
    const int i = Land::index(-3, -3);
    need(-3, -3);
    land->changed(-48, -48, -40, 60, -40);
    assert(land->settled(i));
    land->changed(-48, -48, -40, 64, -40);
    assert(!land->settled(i));
    assert(!land->buried(up, -48, 0, -48, [](int, int) -> const Ground * { return nullptr; }));
    land->changed(-100000, -5, -99990, 300, 5);                          // outside the table
    assert(!land->buried(up, 16 * 40, 0, 0, need) && !land->buried(up, -16 * 33, 0, 0, need));
    // Hills on two sides are a valley. More is a pit or ravine.
    World pit;
    land->clear();
    Need around = {*land, pit};
    pit.box(-16, -16, 31, -1, 90);
    assert(land->sunk({8, 66, 8}, 0, 0, around) && !land->sunk({8, 95, 8}, 0, 0, around));
    land->clear();
    pit.box(-16, -16, 15, -1, 64);
    assert(!land->sunk({8, 66, 8}, 0, 0, around));
    std::printf("PASS  terrain skipping: %d of %d buried sections left out, no open column touched, digging, borders, pits\n", skipped, sections);
}
