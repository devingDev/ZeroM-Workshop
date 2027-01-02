#pragma once
#include "zerom_crops.h"
#include "content_ids.h"

namespace plants {
// Only allocate the two indexes when a provider registers its first family.
// The state lookup is used on random ticks and while the game builds meshes.
// Seed lookup also stays constant time for cloches and use-on-block handlers.
enum { ITEMS = 8192 };
struct Family {
    ZeroMPlant plants[4];
    void *object, *sprites[16];
    Family *next;
};
struct Book {
    Family *blocks[CONTENT_END], *head;
    uint16_t states[ITEMS];
    int wild;
    const ZeroMPlant *at(int state) const
    {
        if (unsigned(state) >= CONTENT_END * 16u) return nullptr;
        auto family = blocks[state >> 4];
        if (!family) return nullptr;
        const auto &p = family->plants[(state >> 2) & 3];
        return p.state ? &p : nullptr;
    }
    const ZeroMPlant *seed(int id) const
    {
        return unsigned(id) < ITEMS && states[id] ? at(states[id]) : nullptr;
    }
    const char *check(int block, const ZeroMPlant *four, int limit) const
    {
        if (!four || block <= 0 || block >= limit || block >= CONTENT_END || blocks[block])
            return "Block family unavailable";
        int filled = 0;
        for (int i=0; i<4; ++i) {
            const auto &p = four[i];
            if (!p.state) {
                if (p.plant || p.produce || p.name || p.growth.flags) return "Missing sprout state";
                continue;
            }
            ++filled;
            if (p.state != block*16 + i*4 || !p.name || !*p.name) return "Invalid plant or stage group";
            for (auto icon : p.icons) if (!icon || !*icon) return "Missing crop stage art";
            if (p.growth.flags == ZC_MISSING && !p.plant && !p.produce) continue;
            if (p.plant <= 0 || p.plant >= ITEMS || p.produce <= 0 || p.produce >= ITEMS) return "Missing plant item";
            if (seed(p.plant)) return "Planting item already in use";
            for (int k=0; k<i; ++k) if (four[k].plant == p.plant) return "Two crops share a planting item";
            if (auto reason = zgrow::check(p.growth,p.plant != p.produce)) return reason;
        }
        return filled ? nullptr : "Empty crop family";
    }
    void add(int block,Family *f)
    {
        f->next = head;
        head = blocks[block] = f;
        for (auto &p : f->plants) if (p.state && p.plant) {
            states[p.plant] = uint16_t(p.state);
            if (p.growth.flags & ZC_GRASS) ++wild;
        }
    }
    const ZeroMPlant *grass(int index) const
    {
        // Called only after both vanilla and the extra grass roll select a seed.
        if (unsigned(index) >= unsigned(wild)) return nullptr;
        for (auto f=head; f; f=f->next) for (auto &p : f->plants)
            if ((p.growth.flags & ZC_GRASS) && index-- == 0) return &p;
        return nullptr;
    }
};
} // namespace plants
