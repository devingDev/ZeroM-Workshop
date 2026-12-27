// Sorts the draw lists of the land by distance (land_order.cpp, tests/land_sort.cpp).
#pragma once
#include <stdint.h>

namespace land_sort {
enum { MAX = 1024, STEPS = 128 };
// Where the section with a given number stands in the game's array of 1,600. Numbers run up to about 40,000 and only
// change with the world, so a small table filled once does; every hit is checked against the array itself.
struct Places {
    enum { SLOTS = 4096 };
    uint16_t slot[SLOTS];       // place + 1, 0 = free
    template<class Section> int find(const Section *s, int count, int id) const
    {
        for (int k = 0, at = id & (SLOTS - 1); k < SLOTS && slot[at]; ++k, at = (at + 1) & (SLOTS - 1)) {
            const int place = slot[at] - 1;
            if (place < count && s[place].id == id) return place;
        }
        return -1;
    }
    template<class Section> void fill(const Section *s, int count)
    {
        for (int k = 0; k < SLOTS; ++k) slot[k] = 0;
        for (int i = 0; i < count && i < SLOTS - 1; ++i) {
            int at = s[i].id & (SLOTS - 1);
            while (slot[at]) at = (at + 1) & (SLOTS - 1);
            slot[at] = uint16_t(i + 1);
        }
    }
};
// One pass over 128 rings, each as thick as a section's half. Lists in the same ring keep the game's order, so the
// picture cannot flicker between frames.
struct Buckets {
    float distance[MAX];        // squared, in blocks; filled in by the caller
    uint32_t copy[MAX];
    uint8_t ring[MAX];
    uint16_t start[STEPS + 1];
    void sort(uint32_t *lists, int count, bool farthestFirst)
    {
        if (count < 2 || count > MAX) return;
        for (int k = 0; k <= STEPS; ++k) start[k] = 0;
        for (int i = 0; i < count; ++i) {
            const float d = __builtin_sqrtf(distance[i]) * 0.125f;
            int r = d < STEPS - 1 ? int(d) : STEPS - 1;
            if (farthestFirst) r = STEPS - 1 - r;
            ring[i] = uint8_t(r);
            copy[i] = lists[i];
            ++start[r + 1];
        }
        for (int k = 0; k < STEPS; ++k) start[k + 1] = uint16_t(start[k + 1] + start[k]);
        for (int i = 0; i < count; ++i) lists[start[ring[i]]++] = copy[i];
    }
};
} // namespace land_sort
