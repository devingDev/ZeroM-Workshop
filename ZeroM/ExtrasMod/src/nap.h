#pragma once
#include <stdint.h>
// Sleep through the day. Pure rules, used by nap.inc and the PC tests.
namespace nap {
enum { DAY = 24000, SLEEP_FROM = 12542, SLEEP_TO = 23459,   // the game's own hours for a bed, in clear weather
       DUSK = 12700, NIGHT = 14000, LONG_ENOUGH = 98 };     // it wakes a player after 100 ticks

static inline int hour(int64_t now) { int64_t h = now % DAY; return int(h < 0 ? h + DAY : h); }
static inline bool dark(int64_t now) { return hour(now) >= SLEEP_FROM && hour(now) <= SLEEP_TO; }
// A day starts at sunrise. The first light before it already belongs to the next one.
static inline int64_t dayOf(int64_t now) { return now - hour(now) + (hour(now) > SLEEP_TO ? DAY : 0); }

struct Times {
    int64_t before, day;
    int64_t dusk() const { return day + DUSK; }
    // Where the clock belongs when the player gets up: the evening, or back to where it was.
    bool rested(int64_t now, int slept) const { return now >= day + DAY || slept >= LONG_ENOUGH; }
    int64_t after(int64_t now, int slept) const { return rested(now,slept) ? day + NIGHT : before + slept; }
};
static inline Times from(int64_t now) { return Times{now,dayOf(now)}; }
} // namespace nap
