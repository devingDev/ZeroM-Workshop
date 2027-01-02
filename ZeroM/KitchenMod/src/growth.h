#pragma once
#include "../../common/include/zerom_crops.h"
#include "../../common/include/farm_crops.h"

namespace growth {
using zgrow::rollOf;
using zgrow::fed;
using zgrow::Drops;
inline ZeroMGrowth rules(const farm::Crop &c)
{
    auto g = zgrow::defaults(c.seeds != nullptr);
    g.hunger = c.hunger;
    g.saturation = uint8_t(c.saturation*10 + .5f);
    g.shape = c.look;
    return g;
}
template<class Roll> static Drops drops(int crop, int stage, int fortune, Roll roll)
{
    const auto &c = farm::LIST[crop];
    return zgrow::drops(rules(c),c.seeds != nullptr,stage == farm::RIPE ? ZC_RIPE : ZC_EARLY,fortune,roll);
}
} // namespace growth
