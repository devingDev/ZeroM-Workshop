#pragma once
// The Kitchen's four fruit trees. Shared by Kitchen (blocks), Extras (tree felling), Mekanism and the labels.
// One block: data = tree << 2 | stage. IDs and the order are save data. The trunk is the game's own wood. No game calls.
#include "farm_crops.h"

namespace fruits {
enum { BLOCK = ZM_BLOCK_TREES, KINDS = 4, FIRST_FRUIT = farm::FIRST_PRODUCE + farm::CROPS };
enum Stage { SAPLING, LEAVES, BLOSSOM, FRUIT, STAGES };
struct Kind {
    const char *id, *name, *fruit, *fruitId;
    unsigned char hunger; float saturation;
    unsigned char wood;        // data of log 17 and leaves 18, whose leaves also drop the sapling
};
static constexpr Kind LIST[KINDS] = {
    {"orange_tree","Orange","Orange",  "orange", 4,.4f,0},      // oak
    {"lemon_tree", "Lemon", "Lemon",   "lemon",  2,.3f,2},      // birch
    {"banana_tree","Banana","Banana",  "banana", 4,.5f,3},      // jungle
    {"cherry_tree","Cherry","Cherries","cherry", 3,.4f,1},      // spruce
};
static inline bool is(int key) { return key > 0 && key >> 4 == BLOCK; }
static inline int kindOf(int key) { return key >> 2 & 3; }
static inline int stageOf(int key) { return key & 3; }
static inline int keyOf(int kind, int stage) { return BLOCK << 4 | kind << 2 | stage; }
static inline int fruitOf(int kind) { return FIRST_FRUIT + kind; }
static inline int fromLeaves(int wood) { for (int k = 0; k < KINDS; ++k) if (LIST[k].wood == (wood & 3)) return k; return 0; }
// What the game would have there: tree felling knows only its own leaves and saplings.
static inline int asGame(int key) { return !is(key) ? key : stageOf(key) == SAPLING ? 6 << 4 : 18 << 4 | LIST[kindOf(key)].wood; }
}
