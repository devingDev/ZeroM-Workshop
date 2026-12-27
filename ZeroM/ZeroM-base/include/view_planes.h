// The six sides of the view, relative to the player's feet. A point p is inside if a*x + b*y + c*z + d > 0 for all.
#pragma once

namespace view {
struct Planes {
    float side[6][4];
    // False only if the whole box lies behind one side. Its corner farthest along that side decides.
    bool sees(const float (&low)[3], const float (&high)[3]) const
    {
        for (const auto &p : side) {
            const float far = p[0] * (p[0] > 0 ? high[0] : low[0]) + p[1] * (p[1] > 0 ? high[1] : low[1]) +
                              p[2] * (p[2] > 0 ? high[2] : low[2]) + p[3];
            if (!(far > 0)) return false;
        }
        return true;
    }
};
// A column of rain or snow. The game draws them one wide, at most nine blocks above or below the player's.
const float RAIN_BESIDE = 0.75f, RAIN_TALL = 12;
inline bool seesColumn(const Planes &v, const double (&feet)[3], int x, int z)
{
    const float dx = float(x - feet[0]), dz = float(z - feet[2]);
    const float low[3] = {dx - RAIN_BESIDE, -RAIN_TALL, dz - RAIN_BESIDE};
    const float high[3] = {dx + 1 + RAIN_BESIDE, RAIN_TALL, dz + 1 + RAIN_BESIDE};
    return v.sees(low, high);
}
}
