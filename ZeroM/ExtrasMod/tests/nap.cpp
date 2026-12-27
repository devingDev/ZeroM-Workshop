// Sleeping through the day: which hours, and where the clock goes afterwards.
#include "../src/nap.h"
#include <assert.h>
#include <initializer_list>
#include <stdio.h>

int main()
{
    for (int64_t day : {int64_t(0), int64_t(24000) * 3, int64_t(24000) * 100000})
        for (int h = 0; h < nap::DAY; ++h) {
            const int64_t now = day + h;
            assert(nap::dark(now) == (h >= 12542 && h <= 23459));
            if (nap::dark(now)) continue;
            const nap::Times t = nap::from(now);
            // The game must accept the bed at dusk, and the evening is dark but not yet over.
            assert(nap::dark(t.dusk()) && nap::dark(t.dusk() + 150) && nap::dark(t.after(t.day + nap::DAY,100)));
            // Never back in time, never more than a day ahead.
            assert(t.after(t.day + nap::DAY,100) > now && t.after(t.day + nap::DAY,100) - now <= nap::DAY);
            // The game has set the next morning.
            assert(t.rested(t.day + nap::DAY,100) && t.after(t.day + nap::DAY,100) == t.day + nap::NIGHT);
            // Without a daylight cycle it wakes the player and leaves the clock.
            assert(t.after(t.dusk(),100) == t.day + nap::NIGHT);
            // Up again early: as if nothing happened.
            for (int slept : {0, 1, 50, 97}) assert(!t.rested(t.dusk() + slept,slept) && t.after(t.dusk() + slept,slept) == now + slept);
        }
    puts("PASS  a bed by day from every minute: evening after a full sleep, unchanged after a short one");
}
