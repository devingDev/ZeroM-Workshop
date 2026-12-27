// Fruit trees: every tree that can grow stands, holds all its leaves, bears, and falls to the axe like the game's own.
#include "../src/orchard.h"
#include "../../common/include/block_labels.h"
#include "../../ExtrasMod/src/tree_felling.h"
#include <assert.h>
#include <map>
#include <random>
#include <set>
#include <stdio.h>
#include <string>
#include <tuple>

typedef std::tuple<int,int,int> At;
int main()
{
    std::mt19937 rng(5);
    auto roll = [&](int n) { return int(rng() % n); };
    long leaves = 0, fruit = 0, looks = 0; int least = 99, most = 0;
    for (int round = 0; round < 4000; ++round) {
        const int kind = round % fruits::KINDS;
        orchard::Cell c[orchard::MOST];
        const int n = orchard::build(kind,roll,c);
        assert(n > 10 && n <= orchard::MOST);
        std::map<At,int> world;
        int trunk = 0;
        for (int i = 0; i < n; ++i) {
            if (c[i].log) { assert(!c[i].x && !c[i].z && c[i].y == trunk && i == trunk); ++trunk; }
            assert(world.emplace(At(c[i].x,c[i].y,c[i].z),c[i].log ? 17 << 4 | fruits::LIST[kind].wood : fruits::keyOf(kind,fruits::LEAVES)).second);   // no cell twice
            assert(c[i].x >= -orchard::SPREAD && c[i].x <= orchard::SPREAD && c[i].z >= -orchard::SPREAD && c[i].z <= orchard::SPREAD);
        }
        auto at = [&](int x, int y, int z) { auto f = world.find(At(x,y,z)); return f == world.end() ? 0 : f->second; };
        const int ox = roll(4000) - 2000, oy = 64 + roll(60), oz = roll(4000) - 2000;
        int bearing = 0;
        for (int i = 0; i < n; ++i) if (!c[i].log) {
            ++leaves;
            assert(orchard::held([&](int x, int y, int z) { ++looks; return at(c[i].x + x,c[i].y + y,c[i].z + z) >> 4; }));
            const bool open = !at(c[i].x,c[i].y - 1,c[i].z) || !at(c[i].x + 1,c[i].y,c[i].z) || !at(c[i].x - 1,c[i].y,c[i].z) || !at(c[i].x,c[i].y,c[i].z + 1) || !at(c[i].x,c[i].y,c[i].z - 1);
            bearing += open && orchard::bears(ox + c[i].x,oy + c[i].y,oz + c[i].z);
            // touches another part of the tree, so nothing floats
            assert(at(c[i].x + 1,c[i].y,c[i].z) || at(c[i].x - 1,c[i].y,c[i].z) || at(c[i].x,c[i].y + 1,c[i].z) || at(c[i].x,c[i].y - 1,c[i].z) || at(c[i].x,c[i].y,c[i].z + 1) || at(c[i].x,c[i].y,c[i].z - 1));
        }
        fruit += bearing; if (bearing < least) least = bearing; if (bearing > most) most = bearing;
        // Cut the trunk: every leaf notices.
        for (int y = 0; y < trunk; ++y) world.erase(At(0,y,0));
        for (int i = 0; i < n; ++i) if (!c[i].log) assert(!orchard::held([&](int x, int y, int z) { return at(c[i].x + x,c[i].y + y,c[i].z + z) >> 4; }));
    }
    assert(fruit / 4000 >= 4);
    std::set<std::string> names;
    std::set<int> woods;
    for (int k = 0; k < fruits::KINDS; ++k) {
        assert(woods.insert(fruits::LIST[k].wood).second && fruits::fromLeaves(fruits::LIST[k].wood) == k && fruits::fromLeaves(fruits::LIST[k].wood | 12) == k);
        for (int s = 0; s < fruits::STAGES; ++s) {
            const int key = fruits::keyOf(k,s), game = fruits::asGame(key);
            assert(fruits::is(key) && !farm::isCrop(key) && fruits::kindOf(key) == k && fruits::stageOf(key) == s && blockLabel(key));
            names.insert(blockLabel(key));
            assert(tree::naturalFace(game,1) && (s == fruits::SAPLING || game == (18 << 4 | fruits::LIST[k].wood)));
        }
        assert(fruits::fruitOf(k) < farm::FIRST_SEED && fruits::fruitOf(k) >= farm::FIRST_PRODUCE + farm::CROPS);
    }
    assert(names.size() == 12 && fruits::asGame(17) == 17 && fruits::asGame(0) == 0 && fruits::asGame(-1) == -1);
    printf("PASS  4000 fruit trees, %ld leaves held by %.1f looks each, %d to %d of them bear, %.1f on average\n",leaves,double(looks) / leaves,least,most,fruit / 4000.0);
}
