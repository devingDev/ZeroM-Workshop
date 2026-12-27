// Item wheel: hold D-pad left or right, point the right stick at a slot, let go. Input half, no drawing.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "../../common/include/hand_view.h"
enum { WHEEL_SLOTS = 9, WHEEL_HOLD = 250000, WHEEL_REST = 60, WHEEL_GRACE = 700000 };
// Slot 1 is at the top, then clockwise. Hundredths, y down like the stick.
static const signed char wheelSpot[WHEEL_SLOTS][2] = {
    {0,-100},{64,-77},{98,-17},{87,50},{34,94},{-34,94},{-87,50},{-98,-17},{-64,-77}
};
typedef struct Wheel {
    uint64_t since;     // 0: no lone D-pad press is running
    uint32_t key;
    int slot;           // pointed at last, -1 for none yet
    bool open;
    uint64_t seen;      // last time the player was in the world. A long frame must not close the wheel.
} Wheel;
static int wheelPoint(int rx, int ry)
{
    int x = rx - 127, y = ry - 127, best = -1, reach = 0;
    if (x * x + y * y < WHEEL_REST * WHEEL_REST) return -1;
    for (int i = 0; i < WHEEL_SLOTS; ++i) {
        int along = x * wheelSpot[i][0] + y * wheelSpot[i][1];
        if (along > reach) { reach = along; best = i; }
    }
    return best;
}
// Returns the slot to take when the key is let go, or -1.
static int wheelStep(Wheel *w, uint32_t raw, uint32_t pressed, int rx, int ry, uint64_t now, bool on, bool hud)
{
    int chosen = -1;
    if (hud) w->seen = now;
    if (!on || (!hud && now - w->seen >= (w->since || w->open ? WHEEL_GRACE : 0))) *w = (Wheel){0, 0, -1, false, 0};
    else if (w->open) {
        if (raw & w->key) {
            int at = wheelPoint(rx, ry);
            if (at >= 0) w->slot = at;
        } else {
            chosen = w->slot;
            *w = (Wheel){0, 0, -1, false, 0};
        }
    } else if (raw != SCE_CTRL_LEFT && raw != SCE_CTRL_RIGHT) w->since = 0;
    else if (pressed == raw) *w = (Wheel){now, raw, -1, false, now};
    else if (w->since && raw == w->key && now - w->since >= WHEEL_HOLD) w->open = true;
    return chosen;
}
