#pragma once
// How crops grow and what they give. No game calls.
#include "../../common/include/farm_crops.h"

namespace growth {
enum { LIGHT = 9, GRASS_CHANCE = 9 };
// Wheat rolls nextInt(12 / speed) seven times. Three longer steps take the same time on average.
static inline int rollOf(float speed) { const int n = speed > 0 ? int(28.0f / speed) : 28; return n < 1 ? 1 : n; }

struct Drops { int produce, seeds; };
// roll(n) is 0..n-1. A young plant gives back what was planted. Fortune only adds to the crop.
template<class Roll> static Drops drops(int crop, int stage, int fortune, Roll roll)
{
    const bool seeds = farm::LIST[crop].seeds != nullptr;
    if (stage < farm::RIPE) return seeds ? Drops{0,1} : Drops{1,0};
    const int extra = fortune > 0 ? roll(fortune + 1) : 0;
    return seeds ? Drops{1 + roll(2) + extra,1 + roll(2)} : Drops{2 + roll(3) + extra,0};
}
// Bone meal: one or two stages, never past ripe.
static inline int fed(int stage, int steps) { const int s = stage + steps; return s > farm::RIPE ? int(farm::RIPE) : s; }
} // namespace growth
