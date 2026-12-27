// Mobs outside the view: which of them rest on a tick. Pure rules, used by unseen_mobs.cpp and the PC tests.
#ifndef UNSEEN_MOBS_H
#define UNSEEN_MOBS_H
#include <stdint.h>
namespace unseen {
enum { SLOTS = 512, MOST = 256, CLOSE = 6, FAR = 24 };   // blocks

// Closer than CLOSE a mob can push the player, so it never rests. The rest ticks every second time, far ones every fourth.
inline int every(double distanceSq) { return distanceSq < CLOSE * CLOSE ? 1 : distanceSq < FAR * FAR ? 2 : 4; }
// Spread by address, so that a crowd does not tick all at once.
inline bool rests(uint32_t mob, unsigned tick, int each) { return ((mob >> 4) + (mob >> 9) + tick) % unsigned(each) != 0; }

// The mobs out of view in the last frame, with their rate.
struct List {
    uint32_t mob[SLOTS];
    uint8_t each[SLOTS];
    int count;
    static unsigned slot(uint32_t m) { return (m >> 4) * 2654435761u >> 23; }
    void clear()
    {
        if (count)
            for (int i = 0; i < SLOTS; ++i) mob[i] = 0;
        count = 0;
    }
    void add(uint32_t m, int rate)
    {
        if (count >= MOST) return;
        unsigned k = slot(m);
        while (mob[k] && mob[k] != m) k = (k + 1) % SLOTS;
        if (!mob[k]) ++count;
        each[k] = uint8_t(rate);
        mob[k] = m;
    }
    int rate(uint32_t m) const   // 1: not in the list
    {
        unsigned k = slot(m);
        for (int n = 0; n < SLOTS && mob[k]; ++n, k = (k + 1) % SLOTS)
            if (mob[k] == m) return each[k];
        return 1;
    }
};
} // namespace unseen
#endif
