#pragma once
// When a night becomes a dream and which one. Pure rules, shared with the PC tests.
#include "places.h"
namespace beyond {
enum { DREAM_IN = 4, DREAM_TICKS = 20 * 240, WAKE_WARNING = 20 * 20, LAUNCH_TICKS = 80, LIFT_TICKS = 24 };
// One night in four, more likely the longer there was none. The first night always: otherwise nobody finds them.
static inline bool dreams(uint32_t luck, int nightsWithout, bool never) { return never || nightsWithout >= 6 || luck % DREAM_IN == 0; }
static inline int nextDream(int last) { return last < MEADOW || last >= HALLWAY ? int(MEADOW) : last + 1; }     // in turn, so all are seen
struct Memory {                          // saved with the player: where home is, and the nights
    enum { WORDS = 10 };
    int x, y, z, dim, nights, at;          // nights: bits 0-7 without a dream, 8-15 the last dream, 16 ever dreamt, 17-23 gifts taken. at: the place the player was in when the world was saved
    Site crash, ruin;                      // what waits out there
    int found;                            // bits 0-5 finds, 8-15 crates opened, 16 the rocket has its heat shield
    Site lair;                             // the arena of the Mars Warden, the same one for good
    bool away() const { return y >= 0; }
    void clear() { *this = {0,-1,0,0,0,0,{0},{0},0,{0}}; }
    int without() const { return nights & 255; }
    int last() const { return nights >> 8 & 255; }
    bool ever() const { return nights >> 16 & 1; }
    bool took(int place) const { return nights >> (17 + place) & 1; }
    void take(int place) { nights |= 1 << (17 + place); }
    void night(int dream)
    {
        const int kept = nights & ~0xFFFF, n = without() < 255 ? without() + 1 : 255;
        nights = dream ? kept | 1 << 16 | dream << 8 : kept | last() << 8 | n;
    }
};
} // namespace beyond
