#pragma once
#include <stdint.h>
#include <string.h>
#include "../../common/include/block_status.h"
#include "../../common/include/reactor_shell.h"

// The client picks a block, the server describes it, the display draws it.
// Only plain values cross between the three threads.
namespace devlook {

// One writer. It fills the inactive copy, then swaps it in. A reader that is
// overtaken retries a few times and then skips this frame. It never waits.
template<class T> struct Latest {
    static_assert(sizeof(T) % 4 == 0, "copied as aligned words");
    enum { WORDS = sizeof(T) / 4 };
    uint32_t generation, words[2][WORDS];

    void write(const T &value)
    {
        uint32_t copy[WORDS];
        memcpy(copy, &value, sizeof copy);
        uint32_t next = __atomic_load_n(&generation, __ATOMIC_RELAXED) + 1;
        if (!next) next = 2;  // zero means nothing published yet
        uint32_t *slot = words[next & 1];
        __atomic_thread_fence(__ATOMIC_RELEASE);
        for (int i = 0; i < WORDS; ++i) __atomic_store_n(slot + i, copy[i], __ATOMIC_RELAXED);
        __atomic_store_n(&generation, next, __ATOMIC_RELEASE);
    }

    bool read(T &value) const
    {
        for (int attempt = 0; attempt < 4; ++attempt) {
            uint32_t copy[WORDS], now = __atomic_load_n(&generation, __ATOMIC_ACQUIRE);
            if (!now) return false;
            for (int i = 0; i < WORDS; ++i) copy[i] = __atomic_load_n(words[now & 1] + i, __ATOMIC_RELAXED);
            __atomic_thread_fence(__ATOMIC_ACQUIRE);
            if (__atomic_load_n(&generation, __ATOMIC_RELAXED) != now) continue;
            memcpy(&value, copy, sizeof value);
            return true;
        }
        return false;
    }
};

// A new id for every change of target. An answer for the previous block can
// arrive after the player has turned away and must not label the next one.
struct Pick {
    uint32_t id;
    int code, dim, x, y, z, face;
    bool same(const Pick &p) const
    {
        return code == p.code && dim == p.dim && x == p.x && y == p.y && z == p.z && face == p.face;
    }
};
struct Status {
    uint32_t id;
    int tone;
    char text[BLOCK_STATUS_SIZE];
};

struct Picker {
    Pick last;
    void update(Latest<Pick> &board, Pick now)
    {
        if (now.code <= 0) now = {0, 0, 0, 0, 0, 0, 0};
        if (last.id && last.same(now)) return;
        now.id = last.id + 1 ? last.id + 1 : 1;
        last = now;
        board.write(now);
    }
};

// Everything else has no live state and costs nothing on the server.
inline bool described(int code)
{
    switch (code >> 4) {
    case ZM_BLOCK_MACHINES: case ZM_BLOCK_INDUSTRY: case ZM_BLOCK_WORKSHOP: case ZM_BLOCK_KITCHEN: case ZM_BLOCK_FORGE: return true;
    default: return bigMachine::part(code) || code == (ZM_BLOCK_PIPEZ << 4 | 8);  // Storage Controller
    }
}

// The block may be in a chunk the player has just left. Never ask the server
// for a block outside the reach of its own copy of the player.
inline bool near(const Pick &p, int dim, double x, double y, double z)
{
    double dx = p.x + 0.5 - x, dy = p.y + 0.5 - y, dz = p.z + 0.5 - z;
    return p.dim == dim && dx * dx + dy * dy + dz * dz <= 100.0;
}

// Crops keep their age in the block data. No server visit needed.
inline int growth(int code)
{
    int data = code & 15, age, ripe;
    switch (code >> 4) {
    case 59: case 104: case 105: case 141: case 142: age = data & 7; ripe = 7; break;
    case 115: case 207: age = data & 3; ripe = 3; break;  // nether wart, beetroots
    case 127: age = data >> 2; ripe = 2; break;          // cocoa, low bits face the log
    default: return -1;
    }
    return age >= ripe ? 100 : age * 100 / ripe;
}
} // namespace devlook
