// Crop table, state keys, growth time and drops.
#include "../src/growth.h"
#include "../../common/include/block_labels.h"
#include <assert.h>
#include <math.h>
#include <random>
#include <set>
#include <stdio.h>
#include <string>

int main()
{
    std::set<int> keys, items;
    std::set<std::string> names;
    for (int c = 0; c < farm::CROPS; ++c) {
        const farm::Crop &crop = farm::LIST[c];
        for (int s = 0; s < farm::STAGES; ++s) {
            const int key = farm::keyOf(c,s);
            assert(farm::isCrop(key) && farm::cropOf(key) == c && farm::stageOf(key) == s && keys.insert(key).second);
            assert(blockLabel(key) == crop.name);
        }
        assert(names.insert(crop.name).second && items.insert(farm::produceOf(c)).second);
        if (crop.seeds) assert(names.insert(crop.seeds).second && items.insert(farm::plantedOf(c)).second);
        assert(farm::cropPlanted(farm::plantedOf(c)) == c);
        assert(!crop.seeds || farm::cropPlanted(farm::produceOf(c)) == -1);
        assert(!crop.seeds || crop.hunger);                 // a crop with seeds must be good for something else
        assert(crop.look == farm::CROSS || crop.look == farm::ROW);
        assert(std::u16string(crop.id).size() < 24);
        assert(crop.hunger <= 4 && crop.saturation < 1);    // raw food stays below bread
    }
    assert(keys.size() == 64 && *keys.begin() == ZM_BLOCK_CROPS_A << 4 && *keys.rbegin() == (ZM_BLOCK_CROPS_D << 4 | 15));
    assert(!farm::isCrop(-1) && !farm::isCrop(0) && !farm::isCrop(*keys.begin() - 1) && !farm::isCrop(*keys.rbegin() + 1));
    assert(farm::cropPlanted(295) == -1 && *items.begin() >= 1087 && *items.rbegin() <= 2254);

    std::mt19937 rng(5);
    auto roll = [&](int n) { assert(n > 0); return int(rng() % n); };
    int total[farm::CROPS] = {}, best = 0;
    for (int round = 0; round < 20000; ++round) for (int c = 0; c < farm::CROPS; ++c) {
        const bool seeds = farm::LIST[c].seeds != nullptr;
        const growth::Drops young = growth::drops(c,round % 3,round % 4,roll), ripe = growth::drops(c,farm::RIPE,round % 4,roll);
        assert(young.produce + young.seeds == 1 && (young.seeds == 1) == seeds);
        assert(ripe.produce >= 1 && ripe.produce <= 7 && (seeds ? ripe.seeds >= 1 && ripe.seeds <= 2 : !ripe.seeds && ripe.produce >= 2));
        total[c] += ripe.produce + ripe.seeds;
        best = ripe.produce > best ? ripe.produce : best;
    }
    assert(best == 7);
    for (int c = 1; c < farm::CROPS; ++c) assert(fabs(total[c] - total[0]) < total[0] * .2);   // no crop is the best one

    // From seed to ripe takes about as long as wheat at the same growth speed.
    for (float speed : {1.0f,3.0f,5.0f,10.0f}) {
        const double wheat = 7.0 * (int(12 / speed) < 1 ? 1 : int(12 / speed)), ours = 3.0 * growth::rollOf(speed);
        assert(ours > wheat * .6 && ours < wheat * 1.7);
    }
    assert(growth::rollOf(0) == 28 && growth::rollOf(1000) == 1);
    for (int s = 0; s < 4; ++s) for (int n = 1; n <= 2; ++n) assert(growth::fed(s,n) >= s && growth::fed(s,n) <= farm::RIPE);
    printf("PASS  16 crops, 64 stages, %d items, growth like wheat, 640000 plants dropped the right things\n",int(items.size()));
}
