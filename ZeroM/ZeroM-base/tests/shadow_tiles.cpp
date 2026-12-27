// Mob shadows: blocks under a mob, quads that cover the round shadow, fading with height.
#include "../include/shadow_tiles.h"
#include <cassert>
#include <cmath>
#include <cstdio>

static bool near(double a, double b) { return std::fabs(a - b) < 1e-4; }
int main()
{
    using namespace shadow;
    assert(down(2.9) == 2 && down(-0.1) == -1 && down(-3.0) == -3 && down(0) == 0);
    Box b = blocksUnder(-0.5, 71, 10.2, 0.7);
    assert(b.x0 == -2 && b.x1 == 0 && b.y0 == 70 && b.y1 == 71 && b.z0 == 9 && b.z1 == 10);

    // A mob at (-0.5, 71, 10.2) seen from a camera at (3, 72.6, 4).
    const double ex = -0.5, ey = 71, ez = 10.2, cx = 3, cy = 72.6, cz = 4;
    const Ground full = {1, 0, 0, 1, 1, 0};
    double area = 0;
    for (int x = b.x0; x <= b.x1; ++x)
        for (int z = b.z0; z <= b.z1; ++z) {
            Quad q;
            assert(quadOn(full, x, 71, z, ex - cx, ey - cy, ez - cz, -cx, -cy, -cz, 0.7f, 1, q));
            assert(near(q.alpha, 0.5) && near(q.y, 71 - cy + 1.0 / 64));
            assert(near(q.x0, x - cx) && near(q.x1, x + 1 - cx) && near(q.z0, z - cz) && near(q.z1, z + 1 - cz));
            // The texture spans 2 x radius around the mob, whatever block the quad belongs to.
            assert(near(q.u0, (ex - x) / 1.4 + 0.5) && near(q.u0 - q.u1, 1 / 1.4) && near(q.v0 - q.v1, 1 / 1.4));
            auto part = [](double hi, double lo) { return std::fmin(hi, 1) - std::fmax(lo, 0); };
            area += part(q.u0, q.u1) * part(q.v0, q.v1);
        }
    assert(near(area, 1));   // together they show the whole texture once

    Quad q;
    assert(quadOn(full, 0, 71, 0, 0, 1, 0, 0, -71, 0, 0.7f, 1, q) && near(q.alpha, 0.25));   // one block up: half as strong
    assert(!quadOn(full, 0, 71, 0, 0, 2.1, 0, 0, -71, 0, 0.7f, 1, q));                      // two blocks up: gone
    const Ground dim = {0.4f, 0, 0, 1, 1, 0};
    assert(quadOn(dim, 0, 71, 0, 0, 0, 0, 0, -71, 0, 0.7f, 1, q) && near(q.alpha, 0.2));
    puts("shadow tiles: blocks, quads, fading ok");
}
