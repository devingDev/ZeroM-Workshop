#pragma once
// Where a gravestone goes and how it gives its items back. Pure rules, used by grave.inc and the PC tests.
namespace grave {
enum { SLOTS = 41, BAG = 36, REACH = 4 };      // bag and hotbar 0..35, armour 36..39, off hand 40
struct Pos { int x, y, z; };

static bool lava(int id) { return id == 10 || id == 11; }
static bool water(int id) { return id == 8 || id == 9; }
static bool soft(int id)     // blocks a gravestone may replace. -1 (not loaded) is not one of them
{
    return id == 0 || lava(id) || water(id) || id == 31 || id == 32 || id == 37 || id == 38 || id == 51 || id == 78 || id == 106;
}
// A death in the void or in lava belongs to the last place the player stood.
template <class Id> static Pos origin(Pos died, const Pos *stood, Id id)
{
    return stood && (died.y < 1 || lava(id(died))) ? *stood : died;
}
// The nearest free place, on the ground and out of the lava if there is one.
template <class Id> static bool spot(Pos from, Id id, Pos &out)
{
    if (from.y < 1) from.y = 1;
    if (from.y > 254) from.y = 254;
    int best = 1 << 30;
    for (int dy = -REACH; dy <= REACH; ++dy) for (int dz = -REACH; dz <= REACH; ++dz) for (int dx = -REACH; dx <= REACH; ++dx) {
        const Pos p = {from.x+dx,from.y+dy,from.z+dz};
        if (p.y < 1 || p.y > 254) continue;
        int cost = dx*dx + dy*dy + dz*dz;
        if (cost >= best) continue;
        const int here = id(p);
        if (!soft(here)) continue;
        if (lava(here)) cost += 400;
        if (cost < best && soft(id({p.x,p.y-1,p.z}))) cost += 200;
        if (cost < best) { best = cost; out = p; }
    }
    return best != 1 << 30;
}
// Every stack goes to its old slot. If that is taken it goes to a free one of the bag.
// `move(from,to)` moves a whole stack into an empty slot. Returns the stacks that found no room.
template <class Full, class Taken, class Move> static int giveBack(int size, Full full, Taken taken, Move move)
{
    for (int i = 0; i < size && i < SLOTS; ++i) if (full(i) && !taken(i)) move(i,i);
    int left = 0, to = 0;
    for (int i = 0; i < SLOTS; ++i) {
        if (!full(i)) continue;
        while (to < BAG && to < size && taken(to)) ++to;
        if (to < BAG && to < size) move(i,to);
        else ++left;
    }
    return left;
}
} // namespace grave
