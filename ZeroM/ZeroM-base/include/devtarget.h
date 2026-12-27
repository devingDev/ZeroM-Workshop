#pragma once
#include <stdint.h>
#include <string.h>

// EU 1.84. Minecraft::tick picks at 817D34F8 before ticking the local
// entities at 817D440A. The hit belongs to that client thread and can be
// replaced on the next render. Never retain the hit or publish its pointer.
namespace devtarget {

template<class T> inline T field(const void *p, unsigned offset)
{
    T value;
    memcpy(&value, static_cast<const unsigned char *>(p) + offset, sizeof value);
    return value;
}

inline bool object(const void *p)
{
    uintptr_t a = reinterpret_cast<uintptr_t>(p);
    return a && !(a & 3) && (sizeof a > 4 || (a >= 0x81000000u && a < 0xa0000000u));
}

typedef void *(*StateAt)(void *, int *);
inline int selectedBlock(const void *player, void *level, const void *game, StateAt stateAt,
                         int *where = nullptr, const void **face = nullptr)
{
    // LocalPlayer constructor 817C8676. Check both owners so a player
    // replacement or dimension change cannot apply an old hit to a new level.
    if (!object(player) || !object(level) || !object(game) || !stateAt ||
        field<const void *>(player, 0x8FC) != game ||
        field<const void *>(game, 0x34) != player || field<void *>(game, 0x2C) != level)
        return 0;

    // Minecraft::tick 817D398A and 817D54C4 use this same selection for
    // interaction. HitResult starts with BlockPos, followed by its type.
    const void *hit = field<const void *>(game, 0x104);
    if (!object(hit) || field<int>(hit, 0x0C) != 1) return 0;  // miss or entity
    int cell[3];
    memcpy(cell, hit, sizeof cell);
    if (unsigned(cell[1]) >= 256) return 0;
    void *state = stateAt(level, cell);
    if (!object(state)) return 0;
    int code = field<int>(state, 8);
    if (code <= 0 || code > 0xffff) return 0;
    if (where) memcpy(where, cell, sizeof cell);
    // The Direction * passed to useItemOn at 817D54E8.
    if (face) *face = field<const void *>(hit, 0x10);

    // The top of a double plant stores facing, not species. Only for this
    // hit, read the root in the same column. Keep the actual hit in the low
    // word for diagnostics and carry a verified root along in the high word.
    constexpr int plant = 175 << 4;
    if ((code & ~7) == (plant | 8) && cell[1] > 0) {
        --cell[1];
        void *below = stateAt(level, cell);
        if (object(below)) {
            int root = field<int>(below, 8);
            if (root >= plant && root < plant + 6) return code | (root << 16);
        }
    }
    return code;
}

inline int labelCode(int pick)
{
    return pick >> 16 ? pick >> 16 : pick;
}
} // namespace devtarget
