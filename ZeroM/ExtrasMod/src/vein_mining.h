#pragma once
#include <stdint.h>
#include "tree_felling.h"

// The player has already mined one ore normally with D-pad Down held. Follow
// touching ore of the same kind, nearest first, within a small box.
namespace vein {
using tree::Pos;
using tree::Result;

enum { MAX_ORES = 64, RADIUS = 6, WIDTH = 2 * RADIUS + 1, SURVEY_PER_TICK = 8, CUTS_PER_TICK = 4 };

// Zero for anything that is not an ore. Mining redstone lights it up.
static inline int kind(int key)
{
    switch (key >> 4) {
    case 14: case 15: case 16: case 21: case 56: case 129: case 153: return key & ~15;
    case 73: case 74: return 73 * 16;
    case 253: return key & ~15;                                 // Ancient Debris
    case 280: return (key & 15) == 0 || (key & 15) == 3 ? key : 0;  // Osmium, Uranium
    default: return 0;
    }
}

struct Plan {
    Pos root;
    int ore, count, checked, next;
    struct { int8_t x, y, z; } ores[MAX_ORES];
    uint32_t seen[(WIDTH * WIDTH * WIDTH + 31) / 32];

    bool visit(int x, int y, int z)
    {
        if (x < -RADIUS || x > RADIUS || y < -RADIUS || y > RADIUS || z < -RADIUS || z > RADIUS) return false;
        int i = ((y + RADIUS) * WIDTH + x + RADIUS) * WIDTH + z + RADIUS;
        uint32_t bit = 1u << (i & 31);
        if (seen[i >> 5] & bit) return false;
        seen[i >> 5] |= bit;
        return true;
    }

    void start(const Pos &p, int key)
    {
        for (uint32_t &word : seen) word = 0;
        root = p;
        ore = kind(key);
        count = next = 1;  // the first block is the player's own cut
        checked = 0;
        ores[0] = {0,0,0};
        visit(0,0,0);
    }

    Pos position(int i) const { return {root.x + ores[i].x,root.y + ores[i].y,root.z + ores[i].z}; }

    template<class World> Result advance(World &world)
    {
        for (int n = 0; n < SURVEY_PER_TICK && checked < count; ++n, ++checked)
            for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) for (int dz = -1; dz <= 1; ++dz) {
                int x = ores[checked].x + dx, y = ores[checked].y + dy, z = ores[checked].z + dz;
                if (count == MAX_ORES || !visit(x,y,z)) continue;
                int key = world.read({root.x + x,root.y + y,root.z + z});
                if (key > 0 && kind(key) == ore) ores[count++] = {int8_t(x),int8_t(y),int8_t(z)};
            }
        if (checked < count) return tree::Pending;
        for (int n = 0; n < CUTS_PER_TICK && next < count; ++n, ++next) {
            // Read the live block again. It may have changed since the survey.
            if (!world.ready()) return tree::Interrupted;
            Pos p = position(next);
            int key = world.read(p);
            if (key < 0) return tree::Unloaded;
            if (kind(key) != ore) continue;
            if (!world.cut(p)) return tree::Denied;
        }
        return next == count ? tree::Complete : tree::Pending;
    }
};
} // namespace vein
