#include "../src/grave.h"
#include <random>
static void testGrave()
{
    using namespace grave;
    std::map<std::tuple<int,int,int>,int> world;
    int ground = 63;
    auto id = [&](Pos p) {
        auto it = world.find(std::make_tuple(p.x,p.y,p.z));
        return it != world.end() ? it->second : p.y <= ground ? 1 : 0;
    };
    Pos out = {};
    assert(spot({5,64,5},id,out) && out.x == 5 && out.y == 64 && out.z == 5);       // on the grass
    assert(spot({5,67,5},id,out) && out.y == 64 && out.x == 5 && out.z == 5);       // killed in a jump
    assert(spot({5,62,5},id,out) && out.y == 64);                                   // inside the ground
    assert(spot({5,200,5},id,out) && out.y == 200);                                 // high in the air
    assert(spot({5,300,5},id,out) && out.y <= 254);
    for (int x = 0; x < 11; ++x) for (int z = 0; z < 11; ++z) world[std::make_tuple(x,64,z)] = 54;   // chests are kept
    assert(spot({5,64,5},id,out) && out.y == 65);
    world.clear();
    for (int x = 3; x < 8; ++x) for (int z = 3; z < 8; ++z) world[std::make_tuple(x,63,z)] = 11;     // a small lava pool
    assert(spot({5,63,5},id,out) && !lava(id(out)) && !soft(id({out.x,out.y-1,out.z})));
    const Pos shore = {20,64,20};
    Pos from = origin({5,63,5},&shore,id);
    assert(from.x == 20 && from.z == 20);
    from = origin({5,-30,5},&shore,id);
    assert(from.x == 20 && from.y == 64);
    from = origin({5,63,5},nullptr,id);
    assert(from.x == 5);
    from = origin({9,64,9},&shore,id);
    assert(from.x == 9);
    auto solid = [](Pos) { return 1; };
    auto unloaded = [](Pos) { return -1; };
    assert(!spot({5,64,5},solid,out) && !spot({5,64,5},unloaded,out));

    // Every stack is in the bag or still in the stone, in its old slot whenever that was free.
    std::mt19937 rng(54);
    for (int run = 0; run < 20000; ++run) {
        int stone[SLOTS] = {}, bag[SLOTS] = {}, before[SLOTS], mine[SLOTS];
        const int size = run % 7 ? SLOTS : 40;
        const unsigned a = rng() % 9, b = rng() % 9;
        int stacks = 0;
        for (int i = 0; i < SLOTS; ++i) {
            if (rng() % 8 < a) { stone[i] = 100+i; ++stacks; }
            if (i < size && rng() % 8 < b) bag[i] = 1000+i;
            before[i] = stone[i]; mine[i] = bag[i];
        }
        const int left = giveBack(size,[&](int i) { return stone[i] != 0; },[&](int i) { return bag[i] != 0; },
            [&](int i, int k) { assert(stone[i] && k < size && !bag[k]); bag[k] = stone[i]; stone[i] = 0; });
        int seen = 0, waiting = 0;
        for (int i = 0; i < SLOTS; ++i) {
            if (mine[i]) assert(bag[i] == mine[i]);
            else if (bag[i]) ++seen;
            if (stone[i]) { assert(stone[i] == before[i]); ++waiting; }
            if (i < size && before[i] && !mine[i]) assert(bag[i] == before[i]);
            if (left && i < BAG) assert(bag[i]);
            assert(i < BAG || !bag[i] || bag[i] == mine[i] || bag[i] == before[i]);
        }
        assert(seen + waiting == stacks && waiting == left);
    }
    puts("PASS  gravestone: ground, air, void, lava and full rooms, 20,000 bags given back without a loss");
}
