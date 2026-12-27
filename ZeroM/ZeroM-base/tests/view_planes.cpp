// Rain columns outside the view: none that shows a single drop may be left out, and most of the others are.
#include "../include/view_planes.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

const double PI = 3.14159265358979;

int main()
{
    int drawn = 0, all = 0, seen = 0;
    srand(7);
    for (int yaw = 0; yaw < 360; yaw += 15)
        for (int pitch = -90; pitch <= 90; pitch += 10)
            for (int fov = 30; fov <= 110; fov += 40) {
                const double y = yaw * PI / 180, p = pitch * PI / 180, t = tan(fov * PI / 360), wide = t * 960 / 544;
                const double feet[3] = {-220.5 + (rand() % 100) / 100.0, 63.4, 190.5 + (rand() % 100) / 100.0}, eye = 1.62;
                const double f[3] = {-sin(y) * cos(p), -sin(p), cos(y) * cos(p)}, r[3] = {-cos(y), 0, -sin(y)};
                const double u[3] = {r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0]};
                view::Planes v;
                for (int i = 0; i < 6; ++i) {
                    double n[3];
                    for (int k = 0; k < 3; ++k)
                        n[k] = i < 2 ? f[k] * wide + (i ? r[k] : -r[k]) : i < 4 ? f[k] * t + (i & 1 ? u[k] : -u[k]) : i == 4 ? f[k] : -f[k];
                    for (int k = 0; k < 3; ++k) v.side[i][k] = float(n[k]);
                    v.side[i][3] = float(-n[1] * eye + (i == 4 ? -0.05 : i == 5 ? 200 : 0));
                }
                for (int a = -9; a <= 9; ++a)
                    for (int b = -9; b <= 9; ++b) {
                        const int x = int(floor(feet[0])) + a, z = int(floor(feet[2])) + b;
                        const bool kept = view::seesColumn(v, feet, x, z);
                        bool shows = false;
                        for (int k = 0; k < 9 * 5 && !shows; ++k)
                            for (int h = -36; h <= 40 && !shows; ++h) {     // points on it, with the drawn half block
                                const double q[3] = {x + (k % 3) * 0.5 - feet[0], h * 0.25 - eye, z + (k / 3 % 3) * 0.5 - feet[2]};
                                const double ahead = q[0] * f[0] + q[1] * f[1] + q[2] * f[2];
                                shows = ahead > 0.06 && fabs(q[0] * r[0] + q[2] * r[2]) < ahead * wide &&
                                        fabs(q[0] * u[0] + q[1] * u[1] + q[2] * u[2]) < ahead * t;
                            }
                        assert(!shows || kept);
                        ++all; drawn += kept; seen += shows;
                    }
            }
    assert(drawn < all * 7 / 10);
    printf("rain columns ok: %d of %d kept, %d show something, none of those left out\n", drawn, all, seen);
}
