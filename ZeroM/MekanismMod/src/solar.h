#pragma once
// What a solar panel makes, in joules per tick. Pure rules, shared with the PC tests.
#include "../../BeyondMod/src/places.h"
namespace solar {
enum { BASIC, ADVANCED, ELITE, TITAN, STAR, TIERS };              // two of a tier and a part make the next, four times as strong
static const int JOULES[TIERS] = {20,80,320,1280,2560};           // 8, 32, 128, 512 and 1,024 FE/t
static inline int tierOf(int data)                               // of the workshop block, -1: no panel
{
    return data == 8 ? int(BASIC) : data == 11 ? int(ADVANCED) : data == 12 ? int(ELITE) : data == 13 ? int(TITAN) : data == 9 ? int(STAR) : -1;
}
enum { RECHECK = 8, STAND_HEIGHT = 6, TOP = 8 };
enum Say { MAKING, FULL, NIGHT, COVERED, NO_SUN, NO_WIRE };
enum Sky { UNKNOWN, OPEN, ROOF };
// dim: -1 Nether, 0 Overworld, 1 End, where the Moon and Mars are.
static inline int output(int tier, int dim, int x, int z, int dayTime, bool rain, Say &why)
{
    const int place = dim == 1 ? beyond::placeAt(x,z) : int(beyond::NOWHERE), base = JOULES[tier];
    why = MAKING;
    if (place == beyond::MOON) return base * 2;                  // no air, no clouds, no night
    if (tier == STAR || place == beyond::MARS) return base;
    if (dim) { why = NO_SUN; return 0; }
    int t = dayTime % 24000;
    if (t < 0) t += 24000;
    if (t >= 13000 && t < 23000) { why = NIGHT; return 0; }
    return t >= 12000 || rain ? base / 2 : base;
}
static inline bool clear(int id)                                 // lets the sun through
{
    return id == 0 || id == 20 || id == 95 || id == 102 || id == 160 || id == 6 || id == 31 || id == 32 || id == 37 || id == 38 || id == 39 || id == 40 ||
           id == 50 || id == 65 || id == 78 || id == 106 || id == 175 || id == 217;
}
}
