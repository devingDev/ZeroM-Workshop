#pragma once
#include <stdint.h>

namespace zitems {
// The game stores item IDs as indices. Keep only an index hint. Reading
// the live registry at that index handles collisions and stale hints, even
// after an item was removed, replaced or the vector was reallocated.
static inline unsigned itemBucket(const void *item)
{
    uintptr_t p = reinterpret_cast<uintptr_t>(item);
    return unsigned((p >> 2) ^ (p >> 9) ^ (p >> 16)) & 127u;
}

struct ItemIdIndex {
    uint16_t hint[128];

    int find(void *item, void *const *first, void *const *last)
    {
        if (!item || !first || !last || last <= first) return -1;
        uint16_t *cell = &hint[itemBucket(item)];
        unsigned id = __atomic_load_n(cell,__ATOMIC_RELAXED);
        if (id < unsigned(last-first) && first[id] == item) return int(id);
        for (auto p = first; p < last; ++p) {
            if (*p != item) continue;
            int found = int(p-first);
            if (found <= UINT16_MAX)
                __atomic_store_n(cell,uint16_t(found),__ATOMIC_RELAXED);
            return found;
        }
        return -1;
    }
};
}
