#pragma once
#include <stdint.h>
// The Big Torch (block 260 data 9): no monster appears by itself within REACH chunks of it. Mekanism keeps the list with the
// world, Beyond owns the block and asks before the game places a monster. Server thread only. No game calls in here.
#define BIG_TORCH_SERVICE "zerom.torches.v1"

namespace bigTorch {
enum { DATA = 9, REACH = 4, LIMIT = 64, WIDTH = 4, VERSION = 1, SAVE_MAX = 1 + LIMIT * WIDTH, SIDE = 2 * REACH + 1 };
struct Torch { int dim, x, y, z; };
struct Table {
    int count;
    Torch list[LIMIT];

    int find(int dim, int x, int y, int z) const
    {
        for (int i = 0; i < count; ++i) if (list[i].x == x && list[i].z == z && list[i].y == y && list[i].dim == dim) return i;
        return -1;
    }
    bool add(int dim, int x, int y, int z)       // false: the list is full
    {
        if (find(dim,x,y,z) >= 0) return true;
        if (count >= LIMIT) return false;
        list[count++] = {dim,x,y,z};
        return true;
    }
    void drop(int i) { if (i >= 0 && i < count) list[i] = list[--count]; }
    // The next torch from i on that guards this place, or -1.
    int guard(int dim, int x, int z, int i = 0) const
    {
        for (; i < count; ++i) {
            const int dx = (x >> 4) - (list[i].x >> 4), dz = (z >> 4) - (list[i].z >> 4);
            if (list[i].dim == dim && dx >= -REACH && dx <= REACH && dz >= -REACH && dz <= REACH) return i;
        }
        return -1;
    }
    unsigned save(int (&d)[SAVE_MAX]) const
    {
        unsigned k = 0;
        d[k++] = VERSION;
        for (int i = 0; i < count; ++i) { d[k++] = list[i].dim; d[k++] = list[i].x; d[k++] = list[i].y; d[k++] = list[i].z; }
        return k;
    }
    void load(const int *d, unsigned n)          // a damaged record is left out. Using a torch puts it back on the list
    {
        count = 0;
        if (!d || n < 1 || n > SAVE_MAX || d[0] != VERSION || (n - 1) % WIDTH) return;
        const int EDGE = 30000000;
        for (unsigned k = 1; k < n; k += WIDTH) {
            const int *p = d + k;
            if (p[0] >= -1 && p[0] <= 1 && p[1] >= -EDGE && p[1] <= EDGE && p[2] >= 0 && p[2] <= 255 && p[3] >= -EDGE && p[3] <= EDGE) add(p[0],p[1],p[2],p[3]);
        }
    }
};
typedef Table *(*Service)(void *level, int *dim);   // null outside a server world
} // namespace bigTorch
