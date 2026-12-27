// Which blocks a mob's round shadow falls on and the quad for each: the arithmetic of EntityRenderer::renderShadow
// 81770D86 and renderTileShadow 8177130A, apart from the game so that it can be tested on the PC.
#ifndef SHADOW_TILES_H
#define SHADOW_TILES_H
namespace shadow {
struct Box { int x0, y0, z0, x1, y1, z1; };
struct Ground { float brightness, x0, z0, x1, z1, y; };   // of one block: light at it, the top it shows the shadow on
struct Quad { float x0, x1, z0, z1, y, u0, u1, v0, v1, alpha; };

inline int down(double v)
{
    const int i = static_cast<int>(v);
    return v < i ? i - 1 : i;
}
inline Box blocksUnder(double ex, double ey, double ez, double radius)
{
    return {down(ex - radius), down(ey - radius), down(ez - radius), down(ex + radius), down(ey), down(ez + radius)};
}
// x, y, z: the mob seen from the camera. ox, oy, oz: from world to camera. False: nothing to draw.
inline bool quadOn(const Ground &g, int bx, int by, int bz, double x, double y, double z, double ox, double oy, double oz,
                   float radius, float strength, Quad &q)
{
    double alpha = (strength - (y - (by + oy)) * 0.5) * 0.5 * g.brightness;
    if (alpha < 0) return false;
    if (alpha > 1) alpha = 1;
    const double x0 = bx + double(g.x0) + ox, x1 = bx + double(g.x1) + ox;
    const double z0 = bz + double(g.z0) + oz, z1 = bz + double(g.z1) + oz;
    const double r = radius;
    q = {float(x0), float(x1), float(z0), float(z1), float(by + double(g.y) + oy + 1.0 / 64),
         float((x - x0) * 0.5 / r + 0.5), float((x - x1) * 0.5 / r + 0.5),
         float((z - z0) * 0.5 / r + 0.5), float((z - z1) * 0.5 / r + 0.5), float(alpha)};
    return true;
}
} // namespace shadow
#endif
