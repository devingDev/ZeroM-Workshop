// Rays: the blaster (green), the aliens (green) and the Warden (red) fire them on the server, the player's side draws them.
#include "ray.h"
namespace beyond {
static const uint32_t PLAYER_SOURCE = 0x8112002C, MOB_SOURCE = 0x8111FCB8, SOUND_SHOT = 0x81DA6BD4, DUST = 0x81DD14F4;     // a Shulker's voice, red dust
enum { ENTITY_RISE = 0x138, ENTITY_BOX = 0x158, ENTITY_HURT = 69, SELF_CTRL = 8 };
enum RayLook { GREEN, RED, WARNING, BLUE };
struct Ray { float from[3], d[3], start, far; int look; };
enum { RAYS = 32 };                       // a ring of twelve, its warning and some more
static Ray rays[RAYS];
static volatile unsigned rayIn;
static unsigned rayOut;
static float rootOf(float v) { float r; __asm__("vsqrt.f32 %0, %1" : "=t"(r) : "t"(v)); return r; }      // no maths library here
static float wallAt(void *level, const float (&eye)[3], const float (&d)[3], float far)      // walls stop it, plants and water do not
{
    for (float t = 0.5f; t < far; t += 0.25f) {
        const int key = blockAt(level,floorOf(eye[0] + d[0] * t),floorOf(eye[1] + d[1] * t),floorOf(eye[2] + d[2] * t));
        if (key && !gives(key) && key >> 4 != 8 && key >> 4 != 9) return t;
    }
    return far;
}
static void fireRay(const Ray &r)                               // server thread only
{
    const unsigned n = rayIn;
    rays[n % RAYS] = r;
    __atomic_store_n(&rayIn,n + 1,__ATOMIC_RELEASE);
}
static void showRays(void *level)                               // green lines, on the player's own side
{
    const unsigned in = __atomic_load_n(&rayIn,__ATOMIC_ACQUIRE);
    if (rayOut == in) return;
    if (in - rayOut > RAYS) rayOut = in - RAYS;
    void *kind = *static_cast<void **>(gameData(DUST));
    if (!kind) { rayOut = in; return; }
    for (; rayOut != in; ++rayOut) {
        const Ray r = rays[rayOut % RAYS];
        static const struct { float dots, r, g, b; } LOOK[4] = {{24,0.2f,1,0.3f},{13,1,0.1f,0.05f},{5,1,0.75f,0.1f},{24,0.3f,0.7f,1}};
        const auto &k = LOOK[r.look & 3];
        const float step = r.far > k.dots ? r.far / k.dots : 1;
        for (float t = r.start; t < r.far; t += step)
            gameFn<void (*)(void *, void *, int, int, double, double, double, double, double, double, int, int)>(ADD_PARTICLE)(level,kind,0,0,r.from[0] + r.d[0] * t,r.from[1] + r.d[1] * t,r.from[2] + r.d[2] * t,k.r,k.g,k.b,0,0);
    }
}
static Shared shareOf(void *e)                                  // one more owner. Give it back with releaseStack
{
    void *ctrl = e ? field<void *>(e,SELF_CTRL) : nullptr;
    if (!ctrl || __atomic_load_n(&field<int>(ctrl,4),__ATOMIC_ACQUIRE) <= 0) return {nullptr,nullptr,{0,0}};
    __atomic_add_fetch(&field<int>(ctrl,4),1,__ATOMIC_ACQ_REL);
    return {e,ctrl,{0,0}};
}
static void strike(void *by, void *target, uint32_t kind, float damage)      // kind: the game's maker of the damage source
{
    Shared me = shareOf(by), it = shareOf(target);
    if (me.ptr && it.ptr)
        if (void *source = gameFn<void *(*)(Shared *)>(kind)(&me)) {
            method<bool (*)(void *, void *, float)>(target,ENTITY_HURT)(target,source,damage);
            method<void (*)(void *)>(source,1)(source);
            double &rise = field<double>(target,ENTITY_RISE);   // the usual push of a hit throws one six blocks up on the Moon
            if (rise > 0.1) rise = 0.1;
        }
    releaseStack(it);
    releaseStack(me);
}
}
