#pragma once
// Shots of the blaster and of the aliens. Pure rules, shared with the PC tests.
namespace beyond {
enum { ALIEN_DAMAGE = 4, ALIEN_HOLD = 14, ALIEN_REACH = 20, ALIEN_LOCK = 8, ALIEN_FIRST = 16, ALIEN_PACE = 30, ALIEN_MORE = 20, ALIEN_LOOK = 4 };
// Where a line from `eye` along `d` enters a box (low corner, high corner). False if it misses, or if the box is farther than `far`.
static inline bool hitBox(const float (&eye)[3], const float (&d)[3], const double *box, float grow, float far, float &at)
{
    float low = 0, high = far;
    for (int i = 0; i < 3; ++i) {
        const float a = float(box[i]) - grow - eye[i], b = float(box[i + 3]) + grow - eye[i];
        if (d[i] > -1e-4f && d[i] < 1e-4f) { if (a > 0 || b < 0) return false; continue; }
        float t0 = a / d[i], t1 = b / d[i];
        if (t0 > t1) { const float t = t0; t0 = t1; t1 = t; }
        if (t0 > low) low = t0;
        if (t1 < high) high = t1;
    }
    at = low;
    return low <= high;
}
struct Watch {                          // keeping an eye on a target
    int beat;                           // ticks altogether
    bool sees;
    float was[3], speed[3];             // position at the last look, blocks per tick
    void watch(const float (&p)[3]) { beat = 0; sees = false; for (int i = 0; i < 3; ++i) { was[i] = p[i]; speed[i] = 0; } }
    bool due() { return ++beat % ALIEN_LOOK == 0; }              // once a tick: time for another look?
    void look(bool clear, const float (&p)[3])
    {
        sees = clear;
        for (int i = 0; i < 3; ++i) {
            const float v = (p[i] - was[i]) / ALIEN_LOOK;
            speed[i] = v > 0.6f || v < -0.6f ? 0 : v;            // a teleport is no run
            was[i] = p[i];
        }
    }
};
// One alien with somebody to shoot at. It picks the spot ALIEN_LOCK ticks before it fires, so a change of direction dodges the shot.
// Half of the shots go where the target is, the others where it will be if it keeps running.
struct Gunner : Watch {
    void *mob;
    int seen, wait;                     // when it last had a target, ticks to the next shot
    float spot[3];                      // the spot picked
    enum Act { WALK, STAND, PICK, FIRE };
    void start(void *who, const float (&p)[3])
    {
        mob = who; wait = ALIEN_FIRST;
        watch(p);
    }
    Act step(float distance, const float (&p)[3], int luck, bool turn = true)      // every tick, luck: any number from 0, turn: no other one has just fired. Chance decides which of them is next
    {
        const bool stand = sees && distance < ALIEN_HOLD;
        if (wait > ALIEN_LOCK && (!sees || distance > ALIEN_REACH)) { if (wait < ALIEN_FIRST) wait = ALIEN_FIRST; return WALK; }
        if (wait == ALIEN_LOCK + 1 && (!turn || luck >> 6 & 3)) return stand ? STAND : WALK;
        --wait;
        if (wait == ALIEN_LOCK) {
            for (int i = 0; i < 3; ++i) spot[i] = p[i] + (luck & 1 ? speed[i] * ALIEN_LOCK : 0);
            return PICK;
        }
        if (wait > 0) return stand || wait < ALIEN_LOCK ? STAND : WALK;
        wait = ALIEN_PACE + (luck >> 1) % ALIEN_MORE;
        return FIRE;
    }
};
}
