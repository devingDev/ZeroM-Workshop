#pragma once
// The Mars Warden: what it fires, when, and in which directions. Pure rules, shared with the PC tests.
#include "ray.h"
namespace beyond {
enum { WARDEN_HEALTH = 200, WARDEN_HELP = 100 /* below this, aliens come again */, WARDEN_GUARDS = 2, WARDEN_DAMAGE = 6, WARDEN_BLOW = 9, WARDEN_REACH = 24, WARDEN_SIGHT = 40, WARDEN_FIRST = 60, WARDEN_WARN = 14, WARDEN_PRICE = 4, WARDEN_LOST = 100, WARDEN_WAKE = 60, RING_RAYS = 12 };
struct Warden : Watch {
    enum Act { WALK, STAND, WARN, FIRE };
    enum Kind { FAN, WIDE, BURST, RING };
    int wait, lead, left, turn;         // ticks to the next shot, how long before it the spot is picked, shots left of this salvo, salvos so far
    Kind kind;
    float spot[3];
    static int phaseOf(float part) { return part > 0.66f ? 0 : part > 0.33f ? 1 : 2; }
    static int shots(Kind k, int phase) { return k == BURST ? 3 + (phase > 1) : k == RING ? 2 : 1; }
    void wake(const float (&p)[3]) { watch(p); wait = WARDEN_FIRST; lead = WARDEN_WARN; left = turn = 0; kind = FAN; for (int i = 0; i < 3; ++i) spot[i] = p[i]; }
    Kind choose(int phase, int luck) const
    {
        if (phase == 0) return luck >> 3 & 3 ? FAN : BURST;
        if (phase == 1) return turn & 1 ? BURST : WIDE;
        return turn % 3 == 0 ? RING : turn % 3 == 1 ? BURST : WIDE;
    }
    // Every tick. part: health left, 0 to 1. A salvo that has begun is finished, but none begins without sight.
    Act step(float distance, const float (&p)[3], float part, int luck)
    {
        static const unsigned char PAUSE[3] = {52,40,30};
        const int phase = phaseOf(part);
        if (!left && wait <= WARDEN_WARN + 1 && (!sees || distance > WARDEN_REACH)) { wait = WARDEN_WARN + 1; return WALK; }
        --wait;
        if (wait == lead) {
            if (!left) { kind = choose(phase,luck); left = shots(kind,phase); ++turn; }
            for (int i = 0; i < 3; ++i) spot[i] = p[i] + (luck & 1 ? speed[i] * lead : 0);
            return WARN;
        }
        if (wait > 0) return left ? STAND : WALK;
        if (--left > 0) { wait = kind == RING ? 13 : 10; lead = wait - 1; }
        else { left = 0; wait = PAUSE[phase]; lead = WARDEN_WARN; }
        return FIRE;
    }
};
static inline int salvoRays(Warden::Kind k) { return k == Warden::FAN ? 3 : k == Warden::WIDE ? 5 : k == Warden::RING ? int(RING_RAYS) : 1; }
static inline void turned(const float (&d)[3], float c, float s, float (&out)[3]) { const float x = d[0] * c - d[2] * s, z = d[0] * s + d[2] * c; out[0] = x; out[1] = d[1]; out[2] = z; }
// All directions of one shot. A fan lies 12 degrees apart, a ring 30, and the second ring goes through the gaps of the first.
static inline int salvo(Warden::Kind k, bool second, const float (&d)[3], float (&out)[RING_RAYS][3])
{
    const int n = salvoRays(k);
    if (k == Warden::RING && second) turned(d,0.9659258f,0.2588190f,out[0]);
    else for (int i = 0; i < 3; ++i) out[0][i] = d[i];
    if (k == Warden::RING) { for (int i = 1; i < n; ++i) turned(out[i - 1],0.8660254f,0.5f,out[i]); return n; }
    for (int i = 1; i < n; ++i) { const float s = i & 1 ? 0.2079117f : -0.2079117f; if (i < 3) turned(d,0.9781476f,s,out[i]); else turned(out[i - 2],0.9781476f,s,out[i]); }
    return n;
}
} // namespace beyond
