#pragma once
// The Kitchen's 16 crops. Shared by Kitchen (blocks, items), Extras (harvest) and Mekanism (Cloche, Bio Fuel).
// IDs and the order are save data: never change them. No game calls.
#include "zerom_blocks.h"

namespace farm {
enum { FIRST_BLOCK = ZM_BLOCK_CROPS_A, BLOCKS = 4, PER_BLOCK = 4, STAGES = 4, CROPS = BLOCKS * PER_BLOCK, RIPE = STAGES - 1 };
enum { FIRST_PRODUCE = 1200, FIRST_SEED = 1220 };          // items, + crop
enum Look { CROSS = 1, ROW = 6 };                          // the game's plant shapes: an X, or four rows like wheat

struct Crop {
    const char16_t *id;        // picture and registry name
    const char *name, *seeds;  // seeds: null when the crop itself is planted
    unsigned char hunger;      // half drumsticks when eaten raw, 0 not food
    float saturation;
    Look look;
};
static constexpr Crop LIST[CROPS] = {
    {u"tomato",      "Tomato",       "Tomato Seeds",      2, 0.3f, CROSS},
    {u"onion",       "Onion",        nullptr,             1, 0.3f, ROW},
    {u"garlic",      "Garlic",       nullptr,             1, 0.2f, ROW},
    {u"cabbage",     "Cabbage",      "Cabbage Seeds",     2, 0.3f, ROW},
    {u"spinach",     "Spinach",      "Spinach Seeds",     1, 0.6f, ROW},
    {u"corn",        "Corn",         "Corn Kernels",      2, 0.4f, CROSS},
    {u"rice",        "Rice",         nullptr,             0, 0,    ROW},
    {u"beans",       "Beans",        nullptr,             0, 0,    CROSS},
    {u"cucumber",    "Cucumber",     "Cucumber Seeds",    2, 0.3f, CROSS},
    {u"eggplant",    "Eggplant",     "Eggplant Seeds",    1, 0.3f, CROSS},
    {u"bell_pepper", "Bell Pepper",  "Bell Pepper Seeds", 2, 0.4f, CROSS},
    {u"chili",       "Chili",        "Chili Seeds",       1, 0.2f, CROSS},
    {u"strawberry",  "Strawberries", nullptr,             2, 0.3f, ROW},
    {u"blueberry",   "Blueberries",  nullptr,             2, 0.3f, CROSS},
    {u"grape",       "Grapes",       nullptr,             2, 0.4f, CROSS},
    {u"pineapple",   "Pineapple",    nullptr,             3, 0.4f, CROSS},
};

static constexpr int produceOf(int crop) { return FIRST_PRODUCE + crop; }
static constexpr int plantedOf(int crop) { return LIST[crop].seeds ? FIRST_SEED + crop : FIRST_PRODUCE + crop; }
// The crop that grows from an item, or -1.
static inline int cropPlanted(int item)
{
    for (int c = 0; c < CROPS; ++c) if (plantedOf(c) == item) return c;
    return -1;
}
// A block state key is block ID << 4 | data. The data is place in the block << 2 | stage.
static inline bool isCrop(int key) { const int b = (key >> 4) - FIRST_BLOCK; return key > 0 && b >= 0 && b < BLOCKS; }
static inline int cropOf(int key) { return ((key >> 4) - FIRST_BLOCK) * PER_BLOCK + (key >> 2 & 3); }
static inline int stageOf(int key) { return key & 3; }
static inline int keyOf(int crop, int stage) { return (FIRST_BLOCK + crop / PER_BLOCK) << 4 | (crop % PER_BLOCK) << 2 | stage; }
} // namespace farm
