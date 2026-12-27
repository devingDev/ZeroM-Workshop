#pragma once
// What is finished and still lies in a station, until somebody takes it. Kept with the player, as the parts were paid from their bag. No game calls.
#include "dishes.h"
namespace dish {
struct Tray { int x, y, z, dim, item, count; };                 // count: how many items lie there, 0 for a free place
struct Trays {
    enum { MOST_TRAYS = 24, FULL = 64, WORDS = 4 };
    Tray list[MOST_TRAYS];
    void clear() { for (Tray &t : list) t = {}; }
    Tray *at(int x, int y, int z, int dim)
    {
        for (Tray &t : list) if (t.count > 0 && t.x == x && t.y == y && t.z == z && t.dim == dim) return &t;
        return nullptr;
    }
    // How many more of this item fit into the station. 0 with something else in it.
    int room(int x, int y, int z, int dim, int item)
    {
        if (const Tray *t = at(x,y,z,dim)) return t->item == item ? FULL - t->count : 0;
        for (const Tray &t : list) if (t.count <= 0) return FULL;
        return 0;
    }
    bool add(int x, int y, int z, int dim, int item, int count)
    {
        if (count <= 0 || room(x,y,z,dim,item) < count) return false;
        if (Tray *t = at(x,y,z,dim)) { t->count += count; return true; }
        for (Tray &t : list) if (t.count <= 0) { t = {x,y,z,dim,item,count}; return true; }
        return false;
    }
    int pack(int (&out)[MOST_TRAYS * WORDS]) const              // the numbers in the save
    {
        int n = 0;
        for (const Tray &t : list) if (t.count > 0) { out[n++] = t.x; out[n++] = t.z; out[n++] = t.y | (t.dim + 8) << 8 | t.count << 16; out[n++] = t.item; }
        return n;
    }
    void unpack(const int *in, int n)
    {
        clear();
        for (int i = 0, k = 0; in && i + WORDS <= n && k < MOST_TRAYS; i += WORDS) {
            const Tray t = {in[i],in[i + 2] & 255,in[i + 1],(in[i + 2] >> 8 & 255) - 8,in[i + 3],in[i + 2] >> 16};
            const int d = indexOf(t.item);
            if (t.count > 0 && t.count <= FULL && d >= 0 && LIST[d].station != NONE && !at(t.x,t.y,t.z,t.dim)) list[k++] = t;
        }
    }
};
}
