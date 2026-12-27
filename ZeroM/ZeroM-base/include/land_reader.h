// Reads blocks of the client's land (EU 1.84). Shared by terrain.cpp and sight.cpp.
#pragma once
#include <stdint.h>

namespace land_reader {
template<class T> T &field(void *o, unsigned off) { return *reinterpret_cast<T *>(static_cast<char *>(o) + off); }
template<class F> F vslot(void *o, int slot) { return reinterpret_cast<F>((*static_cast<void ***>(o))[slot]); }
struct Pos { int x, y, z; };
const unsigned LEVEL_CHUNKS = 0x148, COLOR_ID = 4;
const int CACHE_GET_CHUNK = 11, CHUNK_HEIGHT = 20, CHUNK_STATE = 28, CHUNK_IS_EMPTY = 63, STATE_MAP_COLOR = 8,
          STATE_GET_BLOCK = 46, BLOCK_IS_SOLID_RENDER = 56, LEAVES = 7;

struct Blocks {
    void *level, *cache;

    void *chunk(int cx, int cz)
    {
        void *c = vslot<void *(*)(void *, int, int)>(cache, CACHE_GET_CHUNK)(cache, cx, cz);
        return !c || (vslot<int (*)(void *)>(c, CHUNK_IS_EMPTY)(c) & 255) ? nullptr : c;
    }
    // A full opaque cube. Leaves count as open even when the game draws them solid.
    bool solid(void *c, const Pos &p) { return solidState(vslot<void *(*)(void *, const Pos *)>(c, CHUNK_STATE)(c, &p), p); }
    bool solidState(void *state, const Pos &p)
    {
        void *block = state ? vslot<void *(*)(void *)>(state, STATE_GET_BLOCK)(state) : nullptr;
        if (!block || !vslot<bool (*)(void *, void *)>(block, BLOCK_IS_SOLID_RENDER)(block, state)) return false;
        void *color = vslot<void *(*)(void *, void *, const Pos *)>(state, STATE_MAP_COLOR)(state, level, &p);
        return color && field<int>(color, COLOR_ID) != LEAVES;
    }
};
} // namespace land_reader
