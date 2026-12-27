#pragma once
// Items, names, shapes and prices. Pure rules, shared with the PC tests.
#include "places.h"
#include "beyond_art.h"
namespace beyond {
enum Item { CHEESE_SLICE = 1380, TITANIUM, EMBER, UMBRELLA, PAPER_EYE, RED_KEY, ROCKET, STAR_CORE, GRAVITY_BOOTS, BLASTER, STAR_MAP, COMET, IDOL, BEETLE, HEART, WARDEN_EYE, ROCKET_FUEL, ITEM_END, COAL = 263, IRON_ORE = 15, FLIGHT_PICTURE = 1906 };   // 1906 to 1908: home, Moon, Mars
enum : uint32_t { NAMES = 0x5A420000 };                          // "ZB": name and description, two per thing
static inline uint32_t blockNameId(int variant) { return NAMES + 2 * variant; }                   // tall ones from 16
static inline uint32_t itemNameId(int item) { return NAMES + 64 + 2 * (item - CHEESE_SLICE); }
enum : uint32_t { WARDEN_NAME = NAMES + 254 };                   // on its health bar
static const char *const KIND_NAMES[KINDS] = {"Moon Dust","Moon Rock","Cheese Ore","Titanium Ore","Mars Sand","Mars Rock","Rusty Ore","Ember Ore",
    "Pink Grass","Checker Tile","Pool Tile","Yellow Wallpaper","Old Carpet","Cloud","Watching Eye","Lilac Dirt"};
static const char *const KIND_TEXTS[KINDS] = {"From the Moon","From the Moon","So it is made of cheese","Mine it on the Moon","From Mars","From Mars","Full of iron","Warm to the touch",
    "From a dream","From a dream","From a dream","From a dream","From a dream","From a dream","It blinked","From a dream"};
struct ItemInfo { const char *name, *text; int picture; };
static const ItemInfo ITEMS[ITEM_END - CHEESE_SLICE] = {
    {"Moon Cheese","Food, and rocket snacks",P_CHEESE_SLICE},{"Titanium","Light and strong",P_TITANIUM},{"Ember","Still burning",P_EMBER},
    {"Dream Umbrella","Hold it to float down",P_UMBRELLA},{"Paper Eye","Hold it to see in the dark",P_PAPER_EYE},{"Red Key","It was all a dream: use it to wake at home",P_RED_KEY},
    {"Rocket","Place it, then use it",P_ROCKET},
    {"Star Core","For the best solar panel and the flight unit",P_STAR_CORE},{"Gravity Boots","Wear them: you jump high and no fall hurts",P_GRAVITY_BOOTS},
    {"Alien Blaster","Press L to fire. 100 shots. It charges near a Storage Controller with power",P_BLASTER},{"Star Map","Use it on the Moon or Mars, then follow the light",P_STAR_MAP},
    {"Comet Tail","Keep it in your bag: you run faster",P_COMET},{"Martian Idol","Keep it in your bag: you hit harder",P_IDOL},{"Clockwork Beetle","Keep it in your bag: you dig faster",P_BEETLE},{"Warm Heart","Keep it in your bag: you heal slowly",P_HEART},
    {"Warden's Eye","Keep it in your bag: your blaster hits twice as hard and you take less damage",P_WARDEN_EYE},
    {"Rocket Fuel","One takes you to the Moon, two to Mars",P_ROCKET_FUEL}};
enum { BLASTER_SHOTS = 100, BLASTER_DAMAGE = 9, BLASTER_REACH = 40, MARS_STEEL = 1456, BASIC_CIRCUIT = 1112, ADVANCED_CIRCUIT = 1113, DIAMOND = 264, PEARL = 368, GOLD = 266 };
static inline int keepsakeOf(int place) { return place == MEADOW ? UMBRELLA : place == POOLS ? PAPER_EYE : RED_KEY; }
struct Price { int item, count; };
enum { PRICES = 3, SHIELDED = 1 << 16 };                         // SHIELDED: in `found`, the heat shield is paid once per world
static inline int priceOf(int place, bool shielded, Price (&out)[PRICES])        // going home is free
{
    if (place != MOON && place != MARS) return 0;
    out[0] = {ROCKET_FUEL,place == MARS ? 2 : 1};
    out[1] = {CHEESE_SLICE,4};
    out[2] = {TITANIUM,8};                                      // only the Moon has it, so Mars comes second
    return place == MOON ? 1 : shielded ? 2 : 3;
}
static inline Price lootOf(int data, uint32_t luck, int fortune) // what breaking a natural block gives
{
    const int more = fortune > 0 ? int(luck >> 8) % (fortune + 1) : 0;
    switch (data) {
    case CHEESE: return {CHEESE_SLICE,2 + int(luck % 3) + more};
    case TITANIUM_ORE: return {TITANIUM,1 + more};
    case RUSTY_ORE: return {IRON_ORE,2 + int(luck % 2) + more};
    case EMBER_ORE: return {EMBER,1 + int(luck % 2) + more};
    }
    return {0,0};
}
// ---- what lies in a crate. `found` remembers the finds there is one of, so nobody gets the same twice before having all ----
enum { UNIQUES = 6, ALL_FOUND = (1 << UNIQUES) - 1, OPENED = 8 };
static inline int uniqueAt(int i) { static const short ID[UNIQUES] = {GRAVITY_BOOTS,BLASTER,COMET,IDOL,BEETLE,HEART}; return ID[i]; }
static inline int pickUnique(int &found, uint32_t luck)
{
    if ((found & ALL_FOUND) == ALL_FOUND) found &= ~ALL_FOUND;   // everything found: once more from the start
    int left = 0;
    for (int i = 0; i < UNIQUES; ++i) left += !(found >> i & 1);
    int n = int(luck % uint32_t(left));
    for (int i = 0; i < UNIQUES; ++i) if (!(found >> i & 1) && !n--) { found |= 1 << i; return uniqueAt(i); }
    return STAR_CORE;
}
static inline int crateLoot(bool vault, int place, int &found, uint32_t seed, Price (&out)[8])
{
    static const Price COMMON[2][8] = {
        {{TITANIUM,3},{TITANIUM,5},{BASIC_CIRCUIT,2},{ADVANCED_CIRCUIT,1},{DIAMOND,1},{PEARL,2},{GOLD,4},{CHEESE_SLICE,6}},
        {{MARS_STEEL,2},{TITANIUM,3},{EMBER,4},{ADVANCED_CIRCUIT,2},{DIAMOND,2},{PEARL,2},{GOLD,6},{MARS_STEEL,1}}};
    int n = 0;
    out[n++] = {ROCKET_FUEL,1};                                 // for the next trip
    auto luck = [&](int k) { return mix(int(seed),k,73); };
    const int first = int(luck(1) % 8);
    for (int k = 0; k < (vault ? 4 : 3); ++k) { const Price &p = COMMON[place == MARS][(first + k * 3) % 8]; out[n++] = {p.item,p.count + int(luck(10 + k) % 2)}; }
    const bool novice = !(found >> OPENED & 255);
    if (vault) { out[n++] = {pickUnique(found,luck(2)),1}; if (luck(3) % 5 == 0) out[n++] = {STAR_CORE,1}; }
    else if (novice) out[n++] = {STAR_MAP,1};                    // the first crate shows what a map does
    else {
        const int d = int(luck(4) % 100);
        if (d < 45) out[n++] = {STAR_MAP,1};
        else if (d < 50) out[n++] = {STAR_CORE,1};              // the sure way is the Mars Warden
        else if (d < 70) out[n++] = {pickUnique(found,luck(5)),1};
    }
    if ((found >> OPENED & 255) < 255) found += 1 << OPENED;
    return n;
}
static inline int faceOf(int key, int face)                      // face: 0 down, 1 up, then the sides
{
    const int d = key & 15;
    if (key >> 4 == ZM_BLOCK_BEYOND) {
        static const unsigned char LOOK[KINDS] = {P_MOON_DUST,P_MOON_ROCK,P_CHEESE,P_TITANIUM_ORE,P_MARS_SAND,P_MARS_ROCK,P_RUSTY_ORE,P_EMBER_ORE,
                                                  P_PINK_SIDE,P_CHECKER,P_POOL,P_WALLPAPER,P_CARPET,P_CLOUD,P_EYE,P_LILAC};
        return d != PINK_GRASS ? LOOK[d] : face == 1 ? P_PINK_TOP : face == 0 ? P_LILAC : P_PINK_SIDE;
    }
    static const unsigned char LOOK[TALL_KINDS] = {P_DOOR_LOW,P_DOOR_HIGH,P_ROCKET_FOOT,P_ROCKET_BODY,P_ROCKET_TIP,P_GIFT_SIDE,P_CRATE_SIDE,P_VAULT_SIDE,P_ALTAR_SIDE,P_TORCH_SIDE};
    return d >= TALL_KINDS ? P_DOOR_LOW : face < 2 && d >= GIFT ? (d == GIFT ? P_GIFT_TOP : d == CRATE ? P_CRATE_TOP : d == VAULT ? P_VAULT_TOP : d == TORCH ? P_TORCH_TOP : face ? P_ALTAR_TOP : P_ALTAR_SIDE) : LOOK[d];
}
struct Box { signed char x0, y0, z0, x1, y1, z1; };              // sixteenths of a block
static inline int boxesOf(int data, Box (&b)[8])
{
    switch (data) {
    case DOOR_LOW: case DOOR_HIGH: b[0] = {0,0,6,16,16,10}; return 1;
    case ROCKET_FOOT: b[0] = {4,0,4,12,2,12}; b[1] = {2,2,2,14,16,14}; b[2] = {0,0,7,2,10,9}; b[3] = {14,0,7,16,10,9}; b[4] = {7,0,0,9,10,2}; b[5] = {7,0,14,9,10,16}; return 6;
    case ROCKET_BODY: b[0] = {2,0,2,14,16,14}; return 1;
    case ROCKET_TIP: b[0] = {2,0,2,14,4,14}; b[1] = {3,4,3,13,7,13}; b[2] = {5,7,5,11,10,11}; b[3] = {6,10,6,10,13,10}; b[4] = {7,13,7,9,16,9}; return 5;
    case GIFT: b[0] = {3,0,3,13,8,13}; b[1] = {2,8,2,14,11,14}; b[2] = {5,11,7,11,13,9}; return 3;
    case CRATE: b[0] = {1,0,1,15,11,15}; b[1] = {0,11,0,16,14,16}; b[2] = {6,8,0,10,12,1}; return 3;
    case VAULT: b[0] = {1,0,1,15,3,15}; b[1] = {2,3,2,14,12,14}; b[2] = {1,12,1,15,15,15}; return 3;
    case TORCH: b[0] = {6,0,6,10,10,10}; b[1] = {4,10,4,12,13,12}; b[2] = {5,13,5,11,16,11}; return 3;
    case ALTAR: b[0] = {1,0,1,15,3,15}; b[1] = {4,3,4,12,11,12}; b[2] = {1,11,1,15,14,15}; return 3;
    }
    b[0] = {0,0,0,16,16,16}; return 1;
}
static inline Box hullOf(int data)
{
    Box b[8], h;
    const int n = boxesOf(data,b);
    h = b[0];
    for (int i = 1; i < n; ++i) {
        auto low = [](signed char &a, signed char b) { if (b < a) a = b; };
        auto high = [](signed char &a, signed char b) { if (b > a) a = b; };
        low(h.x0,b[i].x0); low(h.y0,b[i].y0); low(h.z0,b[i].z0);
        high(h.x1,b[i].x1); high(h.y1,b[i].y1); high(h.z1,b[i].z1);
    }
    return h;
}
// A picture for the journal and the pages: an item, a flight or one of the blocks.
static inline const uint8_t *pictureOf(int id, int aux)
{
    if (id >= CHEESE_SLICE && id < ITEM_END) return ART[ITEMS[id - CHEESE_SLICE].picture];
    if (id >= FLIGHT_PICTURE && id < FLIGHT_PICTURE + 3) return ART[P_FLIGHT_HOME + id - FLIGHT_PICTURE];
    if (id == itemOfBlock(ZM_BLOCK_BEYOND_TALL) && (aux & 15) == TORCH) return ART[P_BIG_TORCH];
    if (id == itemOfBlock(ZM_BLOCK_BEYOND_TALL)) return ART[faceOf(tall(aux & 15),2)];
    return id == itemOfBlock(ZM_BLOCK_BEYOND) ? ART[faceOf(block(aux & 15),2)] : nullptr;
}
static inline int rowOf(int key) { return key >> 4 == ZM_BLOCK_BEYOND_TALL ? (key & 15) : -1; }
static inline bool isRocket(int key) { return rowOf(key) >= ROCKET_FOOT && rowOf(key) <= ROCKET_TIP; }
static inline bool isDoor(int key) { return rowOf(key) == DOOR_LOW || rowOf(key) == DOOR_HIGH; }
} // namespace beyond
