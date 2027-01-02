#pragma once
#include "../../common/include/zerom_crops.h"
// Harvest and replant, the rules. No game calls. A key is block ID << 4 | data.
namespace harvest {
enum { USE_SLOT = 85, PROMPT_SLOT = 5, TABLE = 155 };      // of Block's table in EU 1.84, the longest crop table
enum { NETHERITE_HOE = 1006 };
struct Crop { int block, ageMask, ripe, seed, aux; };
static const Crop CROPS[] = {
    {59,7,7,295,0}, {141,7,7,391,0}, {142,7,7,392,0},      // wheat, carrots, potatoes
    {207,3,3,435,0}, {115,3,3,372,0},                      // beetroots, nether wart
    {127,12,8,351,3},                                      // cocoa: the low bits face the log
};
enum { BLOCKS = sizeof CROPS / sizeof *CROPS };
static int blockAt(int i) { return CROPS[i].block; }

static const Crop *ripe(int key)
{
    if (key > 0) for (const Crop &c : CROPS) if (key >> 4 == c.block) return (key & c.ageMask) >= c.ripe ? &c : nullptr;
    return nullptr;
}
static int young(int key, const Crop &c) { return key & ~c.ageMask; }
static bool hoe(int item) { return (item >= 290 && item <= 294) || item == NETHERITE_HOE; }

// The plant in view first. A hoe also takes the ripe ones around it on the same bed. Cocoa hangs on its own.
template<class World, class Pos> static int take(World &world, const Pos &at, bool wide)
{
    static const signed char AROUND[9][2] = {{0,0},{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}};
    int done = 0;
    for (int i = 0; i < 9; ++i) {
        const Pos p = {at.x + AROUND[i][0],at.y,at.z + AROUND[i][1]};
        const int key = world.read(p);
        const Crop *crop = ripe(key);
        if (!crop) {
            // The shared service already accounts for the replant cost.
            bool picked = key > 0 && world.shared(p,key);
            if (picked) ++done;
            if (!i && (!picked || !wide)) return done;
            continue;
        }
        if (!i || crop->block != 127) {
            if (world.cut(p,*crop) && world.read(p) == 0) {
                world.plant(p,young(key,*crop));
                ++done;
            } else if (!i) return 0;                       // not allowed to break blocks here
        }
        if (!i && (!wide || crop->block == 127)) break;
    }
    return done;
}
} // namespace harvest
