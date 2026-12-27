#pragma once
// Every dish: what goes in, where it is made and what it does. No game calls, tested on the PC.
// The order is save data, because it gives the item numbers. Add new dishes at the end.
#include <stdint.h>
#include "../../common/include/fruit_trees.h"
#include "../../common/include/zerom_blocks.h"
#include "metals.h"

namespace dish {
enum Station { NONE, BOARD, POT, STOVE, SMELTERY, FORGE };      // the cookbook shows the first three
enum Effect { NO_EFFECT, SPEED = 1, HASTE = 3, STRENGTH = 5, JUMPING = 8, REGENERATION = 10, RESISTANCE = 11, FIRE_PROOF = 12,
              WATER_BREATHING = 13, NIGHT_VISION = 16, EXTRA_HEARTS = 22 };
enum { FIRST = 1240, MOST = 5, UNITS = 9 };             // UNITS: storage pays for at most nine items at once

// Game items, our crops and earlier dishes. Below zero: any item of a group.
enum Item {
    NOTHING = 0, ANY_MEAT = -1, ANY_FISH = -2, ANY_MUSHROOM = -3,
    IRON = 265, GOLD = 266, SLIME = 341, BLAZE_POWDER = 377, GLISTERING_MELON = 382, OSMIUM = 1100, STEEL = 1104,
    EMBER_STEEL = 1283, ROSE_GOLD, SLIME_STEEL, TITANIUM = 1381, EMBER, MARS_STEEL = 1456,
    WHEAT = 296, BREAD = 297, BUCKET = 325, MILK = 335, EGG = 344, SUGAR = 353, CHICKEN = 365, BOTTLE = 374, CARROT = 391, POTATO = 392,
    TOMATO = farm::FIRST_PRODUCE, ONION, GARLIC, CABBAGE, SPINACH, CORN, RICE, BEANS, CUCUMBER, EGGPLANT, PEPPER, CHILI,
    STRAWBERRIES, BLUEBERRIES, GRAPES, PINEAPPLE, ORANGE, LEMON, BANANA, CHERRIES,
    DOUGH = FIRST, PASTA, MINCED, CHEESE, SAUCE,
    PIZZA, PINEAPPLE_PIZZA                              // these two are blocks, see itemOf
};
struct Part { short item; signed char count; };
struct Dish {
    const char *id, *name;
    signed char hunger; float saturation;               // hunger 0: only an ingredient
    signed char station, makes;
    Part in[MOST];
    signed char effect; short seconds;
    short back;                                         // what the cook gets back, such as the milk bucket
};
static constexpr Dish LIST[] = {
    {"dough",          "Dough",                   0, 0,    BOARD, 1, {{WHEAT,2}}, 0,0,0},
    {"pasta",          "Raw Pasta",               0, 0,    BOARD, 2, {{DOUGH,1}}, 0,0,0},
    {"minced_meat",    "Minced Meat",             0, 0,    BOARD, 2, {{ANY_MEAT,1}}, 0,0,0},
    {"cheese",         "Cheese",                  3, .5f,  POT,   3, {{MILK,1}}, 0,0,BUCKET},
    {"tomato_sauce",   "Tomato Sauce",            2, .4f,  POT,   2, {{TOMATO,2},{GARLIC,1}}, 0,0,0},
    {"pizza",          "Pizza",                   0, 0,    STOVE, 1, {{DOUGH,1},{SAUCE,1},{CHEESE,1}}, 0,0,0},
    {"pineapple_pizza","Pineapple Pizza",         0, 0,    STOVE, 1, {{DOUGH,1},{SAUCE,1},{CHEESE,1},{PINEAPPLE,1}}, 0,0,0},
    {"pizza_slice",    "Slice of Pizza",          5, .7f,  NONE,  0, {}, STRENGTH,90,0},
    {"pineapple_slice","Slice of Pineapple Pizza",6, .7f,  NONE,  0, {}, EXTRA_HEARTS,90,0},
    {"burger",         "Burger",                 14, .9f,  STOVE, 1, {{BREAD,1},{MINCED,1},{CHEESE,1},{CABBAGE,1},{TOMATO,1}}, RESISTANCE,120,0},
    {"veggie_burger",  "Veggie Burger",          12, .8f,  STOVE, 1, {{BREAD,1},{BEANS,2},{EGGPLANT,1},{CABBAGE,1}}, SPEED,120,0},
    {"fries",          "Fries",                   7, .5f,  STOVE, 1, {{POTATO,2}}, SPEED,60,0},
    {"garlic_bread",   "Garlic Bread",            8, .7f,  STOVE, 1, {{BREAD,1},{GARLIC,1}}, RESISTANCE,60,0},
    {"grilled_corn",   "Grilled Corn",            6, .7f,  STOVE, 1, {{CORN,1}}, HASTE,60,0},
    {"blueberry_pie",  "Blueberry Pie",          10, .6f,  STOVE, 1, {{DOUGH,1},{BLUEBERRIES,3},{SUGAR,1}}, NIGHT_VISION,180,0},
    {"stuffed_pepper", "Stuffed Pepper",         11, .8f,  STOVE, 1, {{PEPPER,1},{RICE,1},{MINCED,1}}, HASTE,120,0},
    {"fish_tacos",     "Fish Tacos",             12, .8f,  STOVE, 1, {{DOUGH,1},{ANY_FISH,1},{CABBAGE,1},{CHILI,1}}, WATER_BREATHING,120,0},
    {"roast_dinner",   "Roast Dinner",           14, 1.0f, STOVE, 1, {{ANY_MEAT,1},{POTATO,1},{CARROT,1},{GARLIC,1}}, STRENGTH,120,0},
    {"spaghetti",      "Spaghetti and Meatballs",16, 1.0f, POT,   1, {{PASTA,1},{SAUCE,1},{MINCED,1}}, STRENGTH,180,0},
    {"mac_cheese",     "Mac and Cheese",         12, .8f,  POT,   1, {{PASTA,1},{CHEESE,2}}, EXTRA_HEARTS,120,0},
    {"tomato_soup",    "Tomato Soup",            10, .7f,  POT,   1, {{TOMATO,3},{ONION,1},{GARLIC,1}}, REGENERATION,5,0},
    {"vegetable_soup", "Vegetable Soup",         11, .8f,  POT,   1, {{CARROT,1},{POTATO,1},{CABBAGE,1},{BEANS,1}}, SPEED,120,0},
    {"stew",           "Hearty Stew",            14, 1.0f, POT,   1, {{ANY_MEAT,1},{CARROT,1},{POTATO,1},{ONION,1}}, REGENERATION,10,0},
    {"chili_con_carne","Chili con Carne",        14, .9f,  POT,   1, {{MINCED,1},{BEANS,1},{CHILI,1},{TOMATO,1}}, FIRE_PROOF,180,0},
    {"fried_rice",     "Fried Rice",             12, .8f,  POT,   1, {{RICE,2},{EGG,1},{ONION,1},{CORN,1}}, HASTE,180,0},
    {"risotto",        "Mushroom Risotto",       12, .9f,  POT,   1, {{RICE,2},{ANY_MUSHROOM,1},{CHEESE,1}}, EXTRA_HEARTS,120,0},
    {"corn_chowder",   "Corn Chowder",           11, .8f,  POT,   1, {{CORN,2},{POTATO,1},{ONION,1}}, EXTRA_HEARTS,90,0},
    {"ratatouille",    "Ratatouille",            12, .8f,  POT,   1, {{EGGPLANT,1},{TOMATO,1},{PEPPER,1},{ONION,1}}, HASTE,120,0},
    {"noodle_soup",    "Noodle Soup",            13, .9f,  POT,   1, {{PASTA,1},{ANY_MEAT,1},{EGG,1},{SPINACH,1}}, RESISTANCE,120,0},
    {"grape_juice",    "Grape Juice",             4, .4f,  POT,   1, {{GRAPES,3},{BOTTLE,1}}, SPEED,120,0},
    {"pineapple_juice","Pineapple Juice",         5, .4f,  POT,   1, {{PINEAPPLE,1},{BOTTLE,1}}, JUMPING,120,0},
    {"salad",          "Garden Salad",            9, .6f,  BOARD, 1, {{CABBAGE,1},{TOMATO,1},{CUCUMBER,1}}, REGENERATION,3,0},
    {"fruit_salad",    "Fruit Salad",            10, .5f,  BOARD, 1, {{STRAWBERRIES,2},{BLUEBERRIES,1},{GRAPES,1},{PINEAPPLE,1}}, REGENERATION,5,0},
    {"sushi",          "Sushi",                   7, .7f,  BOARD, 2, {{RICE,2},{ANY_FISH,1},{CUCUMBER,1}}, WATER_BREATHING,90,0},
    {"sandwich",       "Cheese Sandwich",        10, .7f,  BOARD, 1, {{BREAD,1},{CHEESE,1},{TOMATO,1}}, STRENGTH,60,0},
    {"orange_juice",   "Orange Juice",            4, .4f,  POT,   1, {{ORANGE,2},{BOTTLE,1}}, HASTE,120,0},
    {"lemonade",       "Lemonade",                4, .4f,  POT,   1, {{LEMON,2},{SUGAR,1},{BOTTLE,1}}, SPEED,180,0},
    {"smoothie",       "Fruit Smoothie",          7, .5f,  BOARD, 1, {{BANANA,1},{STRAWBERRIES,2},{MILK,1},{BOTTLE,1}}, JUMPING,180,BUCKET},
    {"cherry_pie",     "Cherry Pie",             10, .6f,  STOVE, 1, {{DOUGH,1},{CHERRIES,3},{SUGAR,1}}, EXTRA_HEARTS,120,0},
    {"banana_bread",   "Banana Bread",           10, .7f,  STOVE, 1, {{DOUGH,1},{BANANA,2},{EGG,1}}, JUMPING,120,0},
    {"lemon_fish",     "Lemon Fish",             12, .8f,  STOVE, 1, {{ANY_FISH,1},{LEMON,1},{POTATO,1}}, WATER_BREATHING,180,0},
    {"orange_chicken", "Orange Chicken",         13, .9f,  STOVE, 1, {{CHICKEN,1},{ORANGE,1},{RICE,1}}, FIRE_PROOF,180,0},
    {"banana_split",   "Banana Split",            9, .6f,  BOARD, 1, {{BANANA,1},{CHERRIES,1},{STRAWBERRIES,1},{MILK,1}}, REGENERATION,8,BUCKET},
    // Tinkers': three alloys, then the four parts of each metal in the order of tinker::METALS (numbers from FIRST_PART on).
    {"ember_steel",    "Ember Steel Ingot",       0, 0,    SMELTERY, 1, {{STEEL,1},{BLAZE_POWDER,2}}, 0,0,0},
    {"rose_gold",      "Rose Gold Ingot",         0, 0,    SMELTERY, 2, {{IRON,1},{GOLD,1},{GLISTERING_MELON,1}}, 0,0,0},
    {"slime_steel",    "Slime Steel Ingot",       0, 0,    SMELTERY, 1, {{STEEL,1},{SLIME,2}}, 0,0,0},
#define METAL_PARTS(id,name,ingot) \
    {id "_pick_head",   name " Pickaxe Head", 0, 0, SMELTERY, 1, {{ingot,3}}, 0,0,0}, {id "_blade", name " Blade", 0, 0, SMELTERY, 1, {{ingot,2}}, 0,0,0}, \
    {id "_hammer_head", name " Hammer Head",  0, 0, SMELTERY, 1, {{ingot,5}}, 0,0,0}, {id "_rod",   name " Rod",   0, 0, SMELTERY, 1, {{ingot,1}}, 0,0,0},
    METAL_PARTS("iron","Iron",IRON)
    METAL_PARTS("gold","Gold",GOLD)
    METAL_PARTS("osmium","Osmium",OSMIUM)
    METAL_PARTS("steel","Steel",STEEL)
    METAL_PARTS("ember_steel","Ember Steel",EMBER_STEEL)
    METAL_PARTS("rose_gold","Rose Gold",ROSE_GOLD)
    METAL_PARTS("slime_steel","Slime Steel",SLIME_STEEL)
#undef METAL_PARTS
    // Heads for axes and shovels came later: numbers from tinker::LATE_PART on.
#define LATE_PARTS(id,name,ingot) \
    {id "_axe_head", name " Axe Head", 0, 0, SMELTERY, 1, {{ingot,3}}, 0,0,0}, {id "_shovel_head", name " Shovel Head", 0, 0, SMELTERY, 1, {{ingot,1}}, 0,0,0},
    LATE_PARTS("iron","Iron",IRON)
    LATE_PARTS("gold","Gold",GOLD)
    LATE_PARTS("osmium","Osmium",OSMIUM)
    LATE_PARTS("steel","Steel",STEEL)
    LATE_PARTS("ember_steel","Ember Steel",EMBER_STEEL)
    LATE_PARTS("rose_gold","Rose Gold",ROSE_GOLD)
    LATE_PARTS("slime_steel","Slime Steel",SLIME_STEEL)
#undef LATE_PARTS
    // The eighth metal and those after it: an alloy first, then its six parts (tinker::FIRST_NEW). Titanium is mined, so it has no alloy.
#define NEW_PARTS(id,name,ingot) \
    {id "_pick_head",   name " Pickaxe Head", 0, 0, SMELTERY, 1, {{ingot,3}}, 0,0,0}, {id "_blade", name " Blade", 0, 0, SMELTERY, 1, {{ingot,2}}, 0,0,0}, \
    {id "_hammer_head", name " Hammer Head",  0, 0, SMELTERY, 1, {{ingot,5}}, 0,0,0}, {id "_rod",   name " Rod",   0, 0, SMELTERY, 1, {{ingot,1}}, 0,0,0}, \
    {id "_axe_head",    name " Axe Head",     0, 0, SMELTERY, 1, {{ingot,3}}, 0,0,0}, {id "_shovel_head", name " Shovel Head", 0, 0, SMELTERY, 1, {{ingot,1}}, 0,0,0},
    NEW_PARTS("titanium","Titanium",TITANIUM)
    {"mars_steel",     "Mars Steel Ingot",        0, 0,    SMELTERY, 2, {{STEEL,2},{TITANIUM,1},{EMBER,1}}, 0,0,0},
    NEW_PARTS("mars_steel","Mars Steel",MARS_STEEL)
#undef NEW_PARTS
};
// The item numbers of the list: one run from FIRST, a second one behind the tools, then seven for each new metal.
enum { EARLY = 1314 - FIRST, LATE = 1348, THIRD = EARLY + 14, NEW_ROWS = 7 };
static int itemAt(int d)
{
    if (d >= THIRD) return tinker::FIRST_NEW + (d - THIRD + 1) / NEW_ROWS * tinker::NEW_EACH + (d - THIRD + 1) % NEW_ROWS;    // Titanium has no first row
    return d < EARLY ? FIRST + d : LATE + d - EARLY;
}
enum { COUNT = sizeof LIST / sizeof *LIST, PIZZA_SLICE = 7, PINEAPPLE_SLICE = 8 };      // the two slices are places in LIST

static int indexOf(int item)
{
    if (tinker::isNew(item)) return tinker::placeOf(item) < NEW_ROWS && item > tinker::FIRST_NEW ? THIRD - 1 + (tinker::metalOf(item) - tinker::OLD_METALS) * NEW_ROWS + tinker::placeOf(item) : -1;
    return item >= FIRST && item < FIRST + EARLY ? item - FIRST : item >= LATE && item < LATE + THIRD - EARLY ? item - LATE + EARLY : -1;
}

// The cookbook is an item too. It opens the list anywhere.
enum { COOKBOOK = 1236 };

// Block 288. Zero is the board, so a state the game makes up is harmless.
enum { V_BOARD = 0, V_POT = 1, V_POT_COOKING = 2, V_STOVE = 3 /* north, south, west, east */, V_PIZZA = 7 /* 4 to 1 slices */, V_PINEAPPLE = 11,
       V_COUNT = 15, SLICES = 4, BLOCK = ZM_BLOCK_KITCHEN };
// Block 290 goes on where 288 is full: these numbers less 16 are its data. The smeltery faces north, south, west or east.
enum { V_FORGE = 16, V_SMELTER = 17, V_SMELTER_LIT = 21, V_END = 25 };
static int dataOf(int key) { return key >> 4 == BLOCK ? key & 15 : key >> 4 == ZM_BLOCK_FORGE ? 16 + (key & 15) : -1; }
static int keyOfData(int data) { return data < 16 ? BLOCK << 4 | data : ZM_BLOCK_FORGE << 4 | (data - 16); }
static bool isSmelter(int data) { return data >= V_SMELTER && data < V_END; }
static bool isStove(int data) { return data >= V_STOVE && data < V_STOVE + 4; }
static bool isPizza(int data) { return data >= V_PIZZA && data < V_COUNT; }
static int slicesOf(int data) { return isPizza(data) ? SLICES - (data - V_PIZZA) % SLICES : 0; }
static int sliceItem(int data) { return FIRST + (data >= V_PINEAPPLE ? PINEAPPLE_SLICE : PIZZA_SLICE); }
static int stationOf(int data) { return data == V_BOARD ? BOARD : data == V_POT || data == V_POT_COOKING ? POT : isStove(data) ? STOVE : isSmelter(data) ? SMELTERY : data == V_FORGE ? FORGE : NONE; }
static int wholeOf(int data)            // what the block item says
{
    if (data >= V_FORGE) return isSmelter(data) ? V_SMELTER : V_FORGE;
    return data == V_POT_COOKING ? V_POT : isStove(data) ? V_STOVE : data >= V_PINEAPPLE ? V_PINEAPPLE : data >= V_PIZZA ? V_PIZZA : data;
}
static const char *stationName(int station) { return station == BOARD ? "Cutting Board" : station == POT ? "Cooking Pot" : station == STOVE ? "Stove" : station == SMELTERY ? "Smeltery" : station == FORGE ? "Tool Forge" : ""; }
static bool hotBelow(int id, int data)  // the pot stands on one of these
{
    return (id == BLOCK && isStove(data)) || id == 51 || id == 10 || id == 11 || id == 213 || id == 62;     // fire, lava, magma, lit furnace
}

static bool lavaBelow(int id) { return id == 10 || id == 11 || id == 213; }                                     // the smeltery is choosier
static bool heats(int station, int id, int data) { return station == POT ? hotBelow(id,data) : station != SMELTERY || lavaBelow(id); }
static const char *coldText(int station) { return station == POT ? "The pot is cold. Put it on a stove, a fire or lava." : "The smeltery is cold. Put it on lava or magma."; }

struct Key { int id, aux; };
static int blockItem(int block) { return block + 0x300; }
static Key itemOf(int item)             // for storage and the bag
{
    if (item == PIZZA) return {blockItem(BLOCK),V_PIZZA};
    if (item == PINEAPPLE_PIZZA) return {blockItem(BLOCK),V_PINEAPPLE};
    return {item,0};
}
static int choices(int item, Key (&out)[5])
{
    static constexpr Key MEAT[] = {{363,0},{319,0},{365,0},{423,0},{411,0}}, FISH[] = {{349,0},{349,1}}, MUSHROOM[] = {{39,0},{40,0}};
    const Key *from = item == ANY_MEAT ? MEAT : item == ANY_FISH ? FISH : item == ANY_MUSHROOM ? MUSHROOM : nullptr;
    const int n = item == ANY_MEAT ? 5 : 2;
    if (!from) { out[0] = itemOf(item); return 1; }
    for (int i = 0; i < n; ++i) out[i] = from[i];
    return n;
}
static const char *partName(int item)
{
    const int d = indexOf(item);
    if (d >= 0) return LIST[d].name;
    if (item >= farm::FIRST_PRODUCE && item < farm::FIRST_PRODUCE + farm::CROPS) return farm::LIST[item - farm::FIRST_PRODUCE].name;
    if (item >= fruits::FIRST_FRUIT && item < fruits::FIRST_FRUIT + fruits::KINDS) return fruits::LIST[item - fruits::FIRST_FRUIT].fruit;
    switch (item) {
    case CHICKEN: return "Raw Chicken";    case IRON: return "Iron Ingot";    case GOLD: return "Gold Ingot";
    case OSMIUM: return "Osmium Ingot";    case STEEL: return "Steel Ingot";  case SLIME: return "Slimeball";
    case TITANIUM: return "Titanium";      case EMBER: return "Ember";
    case BLAZE_POWDER: return "Blaze Powder";                                 case GLISTERING_MELON: return "Glistering Melon";
    case ANY_MEAT: return "Raw Meat";      case ANY_FISH: return "Raw Fish";  case ANY_MUSHROOM: return "Mushroom";
    case WHEAT: return "Wheat";            case BREAD: return "Bread";        case BUCKET: return "Bucket";
    case MILK: return "Milk Bucket";       case EGG: return "Egg";            case SUGAR: return "Sugar";
    case BOTTLE: return "Glass Bottle";    case CARROT: return "Carrot";      case POTATO: return "Potato";
    }
    return "";
}
static const char *effectName(int effect)
{
    switch (effect) {
    case SPEED: return "Speed";                case HASTE: return "Haste";               case STRENGTH: return "Strength";
    case JUMPING: return "Jump Boost";         case REGENERATION: return "Regeneration"; case RESISTANCE: return "Resistance";
    case FIRE_PROOF: return "Fire Resistance"; case WATER_BREATHING: return "Water Breathing";
    case NIGHT_VISION: return "Night Vision";  case EXTRA_HEARTS: return "Extra hearts";
    }
    return nullptr;
}
static int secondsOf(int station) { return station == POT ? 5 : station == STOVE ? 4 : station == SMELTERY ? 3 : 1; }
}
