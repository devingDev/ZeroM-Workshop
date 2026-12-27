#pragma once
// The Moon, Mars and the dreams: where they are and what they are made of. Pure rules, shared with the PC tests.
// All of them lie in the empty part of the End, in areas of 12 x 12 chunks like the game's own outer island.
#include <stdint.h>
#include "../../common/include/zerom_blocks.h"

namespace beyond {
enum Place { NOWHERE, MOON, MARS, MEADOW, POOLS, HALLWAY, PLACES };
enum { HALF = 6, RIM = HALF * 16 };                              // chunks and blocks from the middle to the edge
enum Data { MOON_DUST, MOON_ROCK, CHEESE, TITANIUM_ORE, MARS_SAND, MARS_ROCK, RUSTY_ORE, EMBER_ORE,
            PINK_GRASS, CHECKER, POOL_TILE, WALLPAPER, CARPET, CLOUD, EYE, LILAC_DIRT, KINDS };
enum Tall { DOOR_LOW, DOOR_HIGH, ROCKET_FOOT, ROCKET_BODY, ROCKET_TIP, GIFT, CRATE, VAULT, ALTAR, TORCH, TALL_KINDS };
static inline int block(int data) { return ZM_BLOCK_BEYOND << 4 | data; }
static inline int itemOfBlock(int id) { return id + 0x300; }      // the block itself cannot be an item number: items start at 256
static inline int tall(int data) { return ZM_BLOCK_BEYOND_TALL << 4 | data; }
enum { AIR = 0, BEDROCK = 7 << 4, WATER = 9 << 4, LANTERN = 169 << 4, GLOWSTONE = 89 << 4, POPPY = 38 << 4, DAISY = 38 << 4 | 8, FENCE = 85 << 4 };

struct Spot { int x, z; };
static inline Spot centre(int place)                             // in chunks
{
    static const signed char AT[PLACES][2] = {{0,25},{40,-40},{-40,-40},{40,40},{-40,40},{-40,0}};
    return {AT[place][0],AT[place][1]};
}
static inline int unwrap(int v, int near) { return v + ((near - v + 512) >> 10) * 1024; }      // a coordinate of which only 10 bits arrived
static inline bool within(int v, int middle) { return v >= middle - HALF && v < middle + HALF; }
static inline int placeOfChunk(int cx, int cz)
{
    for (int p = MOON; p < PLACES; ++p) if (within(cx,centre(p).x) && within(cz,centre(p).z)) return p;
    return NOWHERE;
}
static inline int placeAt(int x, int z) { return placeOfChunk(x >> 4,z >> 4); }
// The End's own outer island, with its cities. Our places borrow its seat among the two areas the game fences in, so it
// must be given back as soon as nobody is away: with a stranger in the seat, whoever comes to the island falls into the void.
static inline bool outerIsland(int cx, int cz) { return within(cx,centre(NOWHERE).x) && within(cz,centre(NOWHERE).z); }
static inline int seatOf(int place, bool leaping, int goal) { return place ? place : leaping ? goal : int(NOWHERE); }
static inline bool isDream(int place) { return place >= MEADOW; }

// ---- even randomness from a place, without a table ----
static inline uint32_t mix(int x, int z, uint32_t salt)
{
    uint32_t h = uint32_t(x) * 0x9E3779B1u ^ uint32_t(z) * 0x85EBCA77u ^ salt * 0xC2B2AE3Du;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u;
    return h ^ h >> 15;
}
static inline int chance(int x, int y, int z, uint32_t salt, int n) { return int(mix(x + y * 7919,z - y * 104729,salt) % uint32_t(n)); }
// Smooth hills, 0..255: the corners of a grid of `size` blocks, blended.
static inline int hills(int x, int z, int size, uint32_t salt)
{
    const int gx = x >= 0 ? x / size : -((size - 1 - x) / size), gz = z >= 0 ? z / size : -((size - 1 - z) / size);
    int fx = (x - gx * size) * 256 / size, fz = (z - gz * size) * 256 / size;
    fx = fx * fx / 256 * (768 - 2 * fx) / 256; fz = fz * fz / 256 * (768 - 2 * fz) / 256;
    auto v = [&](int i, int j) { return int(mix(gx + i,gz + j,salt) & 255); };
    const int a = v(0,0) * (256 - fx) + v(1,0) * fx, b = v(0,1) * (256 - fx) + v(1,1) * fx;
    return (a / 256 * (256 - fz) + b / 256 * fz) / 256;
}
// A bowl with a raised rim, one try per 24 x 24 cell.
static inline int crater(int x, int z, uint32_t salt)
{
    int out = 0;
    const int gx = (x + 4800) / 24, gz = (z + 4800) / 24;
    for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) {
        const uint32_t h = mix(gx + i,gz + j,salt);
        if (h % 5 > 2) continue;
        const int r = 3 + int(h >> 4) % 7, cx = (gx + i) * 24 - 4800 + int(h >> 8) % 24, cz = (gz + j) * 24 - 4800 + int(h >> 16) % 24;
        const int d = (x - cx) * (x - cx) + (z - cz) * (z - cz);
        if (d < r * r) out = -(r * r - d) * (r / 2 + 1) / (r * r) - 1;
        else if (d < (r + 2) * (r + 2) && !out) out = 1;
    }
    return out;
}
enum { GROUND = 60, POOL_FLOOR = 60, HALL_FLOOR = 60 };
static inline bool landing(int x, int z) { return x >= -4 && x <= 4 && z >= -4 && z <= 4; }     // kept flat, from the middle
// Height of the ground. x and z are counted from the middle of the place.
static inline int wild(int place, int x, int z)
{
    switch (place) {
    case MOON: return GROUND - 3 + hills(x,z,30,11) * 8 / 256 + crater(x,z,12);
    case MARS: { const int mesa = hills(x,z,22,21); return GROUND - 4 + hills(x,z,34,22) * 9 / 256 + (mesa > 176 ? (mesa > 200 ? 14 : 7) : 0); }
    case MEADOW: return GROUND - 2 + hills(x,z,26,31) * 5 / 256;
    }
    return GROUND;
}
static inline int height(int place, int x, int z)                // the land runs out gently towards the landing place
{
    if (landing(x,z)) return GROUND;
    const int ax = x < 0 ? -x : x, az = z < 0 ? -z : z, away = (ax > az ? ax : az) - 4, h = wild(place,x,z);
    return away >= 14 ? h : GROUND + (h - GROUND) * away / 14;
}
static inline int fence(int v, int n) { v %= n; return v < 0 ? v + n : v; }
static inline bool path(int x, int z) { return (x >= -1 && x <= 1) || (z >= -1 && z <= 1); }

// ---- the endless pools: square rooms of water between white pillars ----
static inline int pools(int x, int y, int z)
{
    x += 9; z += 9;                                              // the dream begins in the water
    const int a = fence(x,16), b = fence(z,16);
    const bool edge = a < 3 || b < 3, pillar = a < 2 && b < 2;
    if (y < POOL_FLOOR - 4 || y > POOL_FLOOR + 9) return AIR;
    if (y == POOL_FLOOR - 4 || y == POOL_FLOOR + 9) return (y > POOL_FLOOR && a >= 7 && a <= 10 && b >= 7 && b <= 10) ? int(AIR) : block(POOL_TILE);      // skylights, not lamps: 16 lamps a room stopped the world for many seconds
    if (pillar) return block(POOL_TILE);
    if (y <= POOL_FLOOR) return edge ? block(POOL_TILE) : y == POOL_FLOOR - 3 && a == 9 && b == 9 ? int(LANTERN) : y < POOL_FLOOR ? int(WATER) : int(AIR);
    const uint32_t h = mix((x - a) / 16,(z - b) / 16,41);           // some rooms have a wall with an arch in it
    if ((h & 3) == 0 && a == 0 && (y > POOL_FLOOR + 4 || b < 6 || b > 11)) return block(POOL_TILE);
    if ((h & 12) == 0 && b == 0 && (y > POOL_FLOOR + 4 || a < 6 || a > 11)) return block(POOL_TILE);
    return AIR;
}
// ---- the night hallway: long yellow corridors, few lamps ----
static inline int hallway(int x, int y, int z)
{
    if (y < HALL_FLOOR || y > HALL_FLOOR + 5) return AIR;
    const int a = fence(x + 2,12), b = fence(z + 2,12), gx = (x + 2 - a) / 12, gz = (z + 2 - b) / 12;
    const bool inX = b < 5, inZ = a < 5;                         // corridors run along both ways
    if (y == HALL_FLOOR) return inX || inZ ? block(CARPET) : block(WALLPAPER);
    if (y == HALL_FLOOR + 5) return a == 2 && b == 2 && mix(gx,gz,51) % 4 == 0 ? int(GLOWSTONE) : block(CHECKER);
    if (!inX && !inZ) return block(WALLPAPER);
    const uint32_t h = mix(gx,gz,52);
    const bool startRoom = gx == 0 && gz == 0;
    if (!startRoom && inX && !inZ && a == 8 && h % 5 == 0) return block(WALLPAPER);         // a dead end
    if (!startRoom && inZ && !inX && b == 8 && h % 7 == 0) return block(WALLPAPER);
    if (inX && inZ && a == 2 && b == 2 && h % 9 == 1 && y == HALL_FLOOR + 2) return block(EYE);  // it looks back
    return AIR;
}
static inline int meadowTop(int x, int z)                        // what stands on the grass
{
    const uint32_t h = mix(x,z,33);
    return path(x,z) ? int(AIR) : h % 23 == 0 ? int(DAISY) : h % 61 == 0 ? int(POPPY) : int(AIR);
}
// The block at a place. x and z are counted from its middle.
static inline int blockOf(int place, int x, int y, int z, int top)
{
    if (y == 0 && place <= MEADOW) return AIR;
    switch (place) {
    case MOON: {
        if (y > top || y < 24) return AIR;
        if (y == 24) return BEDROCK;
        if (y > top - (top < GROUND - 1 ? 0 : 3)) return block(MOON_DUST);     // craters are bare: that is where one sees the ores
        const int vein = chance(x >> 1,y >> 1,z >> 1,13,1000);
        return block(vein < 14 ? TITANIUM_ORE : vein < 34 ? CHEESE : MOON_ROCK);
    }
    case MARS: {
        if (y > top || y < 24) return AIR;
        if (y == 24) return BEDROCK;
        if (y > top - 3 && top < GROUND + 5) return block(MARS_SAND);
        const int vein = chance(x >> 1,y >> 1,z >> 1,23,1000);
        return block(vein < 30 ? RUSTY_ORE : vein < 40 ? EMBER_ORE : (y / 3 & 1) && top >= GROUND + 5 ? MARS_SAND : MARS_ROCK);
    }
    case MEADOW:
        if (y == top + 1) return meadowTop(x,z);
        if (y > top + 1) {                                       // still, square clouds just overhead
            return y == 84 && hills(x,z,14,35) > 168 ? block(CLOUD) : int(AIR);
        }
        if (y < 40) return AIR;
        return y == top ? block(path(x,z) ? CHECKER : PINK_GRASS) : block(LILAC_DIRT);
    case POOLS: return pools(x,y,z);
    case HALLWAY: return hallway(x,y,z);
    }
    return AIR;
}
// Things that stand somewhere in a place: the way home and the gift.
struct Thing { short x, y, z; int key; };
static inline int things(int place, Thing (&out)[8])
{
    int n = 0;
    auto door = [&](int x, int y, int z) { out[n++] = {short(x),short(y),short(z),tall(DOOR_LOW)}; out[n++] = {short(x),short(y + 1),short(z),tall(DOOR_HIGH)}; };
    if (place == MOON || place == MARS)
        for (int i = 0; i < 3; ++i) out[n++] = {3,short(GROUND + 1 + i),0,tall(ROCKET_FOOT + i)};
    if (place == MEADOW) { door(0,height(MEADOW,0,-64) + 1,-64); out[n++] = {52,short(height(MEADOW,52,0) + 1),0,tall(GIFT)}; }
    if (place == POOLS) { door(41,POOL_FLOOR + 1,47); out[n++] = {-39,POOL_FLOOR + 1,-33,tall(GIFT)}; }
    if (place == HALLWAY) { door(48,HALL_FLOOR + 1,-36); out[n++] = {-36,HALL_FLOOR + 1,60,tall(GIFT)}; }
    return n;
}
static inline int thingAt(int place, int x, int y, int z)        // -1: nothing stands there
{
    Thing t[8];
    for (int i = 0, n = things(place,t); i < n; ++i) if (t[i].x == x && t[i].y == y && t[i].z == z) return t[i].key;
    return -1;
}
// ---- wrecks and ruins: sixteen spots around the landing place. One is in use at a time, a different one for each trip ----
enum { SITES = 16, LAIRS = 4, SITE_HALF = 6, LAIR_HALF = 10, SITE_LOW = -4, SITE_HIGH = 8, NATURE = -1 };
enum SiteKind { SAUCER, WRECK, RUIN, LAIR, SITE_KINDS };
static inline int reach(int kind) { return kind == LAIR ? LAIR_HALF : SITE_HALF; }
enum { CONCRETE = 251 << 4, LIME_GLASS = 95 << 4 | 5, CYAN_GLASS = 95 << 4 | 9, QUARTZ = 155 << 4, RED_STONE = 179 << 4 };
static inline Spot siteAt(int place, int i)                      // in blocks from the middle
{
    static const signed char X[SITES] = {64,59,45,24,0,-24,-45,-59,-64,-59,-45,-24,0,24,45,59}, Z[SITES] = {0,24,45,59,64,59,45,24,0,-24,-45,-59,-64,-59,-45,-24};
    const int r = 44 + int(mix(i,place,71) % 30);
    return {X[i] * r / 64,Z[i] * r / 64};
}
static inline Spot lairAt(int i) { return {i & 1 ? 76 : -76,i & 2 ? 76 : -76}; }        // the corners of Mars, clear of all other spots
static inline int rough(int i)                                   // how much of the Warden's ground has to be moved
{
    const Spot s = lairAt(i);
    const int base = height(MARS,s.x,s.z);
    int sum = 0;
    for (int x = -LAIR_HALF; x <= LAIR_HALF; ++x) for (int z = -LAIR_HALF; z <= LAIR_HALF; ++z) { const int d = height(MARS,s.x + x,s.z + z) - base; sum += d < SITE_LOW ? 40 : d > SITE_HIGH ? 40 : d < 0 ? -d : d; }
    return sum;
}
static inline int nextLair(int last)                             // the most level corner, or the best one after it
{
    int best = -1, least = 0;
    for (int i = 0; i < LAIRS; ++i) { const int r = rough(i); if (i != last && (best < 0 || r < least)) { best = i; least = r; } }
    return best;
}
static inline bool siteFits(int place, int i)                    // level enough to stand on
{
    const Spot s = siteAt(place,i);
    const int base = height(place,s.x,s.z);
    for (int x = -SITE_HALF; x <= SITE_HALF; ++x) for (int z = -SITE_HALF; z <= SITE_HALF; ++z) {
        const int d = height(place,s.x + x,s.z + z) - base;
        if (d < -3 || d > 3) return false;
    }
    return true;
}
static inline int nextSite(int place, int last, int other, uint32_t luck)       // never the last one and never where something else waits
{
    const int from = int(luck % SITES);
    for (int k = 0; k < SITES; ++k) { const int i = (from + k * 7) % SITES; if (i != last && i != other && siteFits(place,i)) return i; }
    return from;
}
static inline int square(int v) { return v * v; }
// What stands at a place, counted from the ground in its middle. NATURE leaves the land as it is.
static inline int siteBlock(int place, int kind, int x, int y, int z)
{
    const int r = x * x + z * z;
    const uint32_t h = mix(x * 31 + y,z * 17 + y,72);
    if (kind == SAUCER) {                                        // a flying saucer, its glass broken on one side
        const bool gap = z < 0 && x >= -1 && x <= 1;
        if (y < 0 || y > 7 || r > 30) return NATURE;
        if (y == 0) return r <= 10 ? CONCRETE | 7 : int(NATURE);
        if (y == 1) return r > 27 ? int(AIR) : r > 20 ? ((x + z) & 1 ? CONCRETE | 8 : int(LANTERN)) : CONCRETE | (r <= 8 ? 7 : 8);
        if (y == 2 && !x && !z) return tall(CRATE);
        if (y == 2 && r <= 16 && r > 5 && !gap) return CONCRETE | 8;
        if (y == 3 && r <= 8 && r > 3 && !gap && h % 5) return LIME_GLASS;
        if (y == 4 && r <= 3 && h % 4) return LIME_GLASS;
        return AIR;
    }
    if (kind == WRECK) {                                         // a rocket on its side, open at the tail
        const int d = square(y - 1) + z * z;
        if (x == -6) return z >= -1 && z <= 1 && y >= 1 && y <= 3 ? int(AIR) : int(NATURE);
        if (y < -1 || y > 5) return NATURE;
        if (x == 6) return d <= 1 ? CONCRETE | 14 : y > 0 ? int(AIR) : int(NATURE);
        if (x == 5) return d <= 4 ? CONCRETE | 14 : y > 0 ? int(AIR) : int(NATURE);
        if (d < 4) return x == 3 && !y && !z ? tall(CRATE) : int(AIR);
        if (d <= 6) {
            if (x <= -4 && y == 1) return CONCRETE | 15;
            if (y == -1 && !z && !x) return LANTERN;
            if (y >= 2 && h % 4 == 0) return AIR;
            return y == 1 && (x == 1 || x == -1) ? int(CYAN_GLASS) : CONCRETE | (x == -3 || x == 4 ? 14 : 0);
        }
        if (x <= -4 && ((y == 1 && z * z <= 16) || (!z && y == 4))) return CONCRETE | 14;     // fins
        return y > 0 ? int(AIR) : int(NATURE);
    }
    const int ax = x < 0 ? -x : x, az = z < 0 ? -z : z;
    if (kind == LAIR) {                                          // the Warden's arena: a round floor, eight things to hide behind, the altar
        if (r > 104) return NATURE;
        if (y < 0) return block(MARS_SAND);
        if (y == 0) return r >= 82 ? CONCRETE | 15 : ax == 3 && az == 3 ? int(LANTERN) : r >= 36 && r < 49 ? CONCRETE | 14 : RED_STONE | ((x + z) & 1 ? 0 : 2);
        if (!x && !z) return y == 1 ? tall(ALTAR) : int(AIR);
        if ((ax == 5 && az >= 4 && az <= 5) || (ax == 4 && az == 5)) return y <= 3 ? RED_STONE | 2 : int(AIR);
        if ((ax == 8 && !z) || (az == 8 && !x)) { const int top = z == -8 ? 3 : 5; return y == 3 ? RED_STONE | 1 : y <= top ? RED_STONE | 2 : y == top + 1 && top == 5 ? int(LANTERN) : int(AIR); }
        return AIR;
    }
    const int stone = place == MARS ? int(RED_STONE) : int(QUARTZ);      // a small temple, half fallen in
    if (ax > 4 || az > 4) return NATURE;
    if (y < 0) return stone;
    if (y == 0) return ax == 2 && az == 2 ? int(LANTERN) : ax == 4 || az == 4 || ((x + z) & 1) ? stone : stone | 1;
    if (!x && !z && y < 3) return y == 1 ? stone | 1 : tall(VAULT);
    if (ax == 4 && az == 4) return y <= 5 - (x + z ? 2 : 0) ? stone | 2 : int(AIR);       // two pillars broke off
    if (y == 5 && (ax == 4 || az == 4)) return (x == -4 && z != 1 && z != 2) || (z == -4 && x <= 2) ? stone : int(AIR);   // the beams that still hang on a pillar
    if (y == 1 && h % 13 == 0 && r > 5) return stone;           // what fell down
    return AIR;
}
static inline int landAt(int place, int x, int y, int z) { return y < 20 || y >= 90 ? int(AIR) : blockOf(place,x,y,z,height(place,x,z)); }
// Cells the player built on, dug up excepted, keep a wreck away.
static inline bool siteFree(int place, int x, int y, int z, int natural, int key)
{
    if (key == AIR || key == natural) return true;
    for (int k = 0; k < SITE_KINDS; ++k) if (siteBlock(place,k,x,y,z) == key) return true;
    return false;
}
struct Site {                                                    // packed into one number of the save
    int word;
    bool on() const { return word > 0 && place() <= MARS && kind() < SITE_KINDS; }
    int place() const { return word & 7; }
    int index() const { return word >> 3 & 15; }
    int kind() const { return word >> 7 & 3; }
    bool built() const { return word >> 9 & 1; }
    void set(int place, int kind, int index) { word = place | index << 3 | kind << 7; }
    void done() { word |= 1 << 9; }
    Spot at() const { return kind() == LAIR ? lairAt(index() & 3) : siteAt(place(),index()); }
};
} // namespace beyond
