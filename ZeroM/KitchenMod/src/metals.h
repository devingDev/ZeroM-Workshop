#pragma once
// Tinkers' tools: a head of one metal, a handle of wood or of a second metal. Each metal brings one trait.
// Speed stays close to the game's own tools, the traits make the difference. No game calls, tested on the PC.
#include <stdint.h>

namespace tinker {
enum Kind { PICK, SWORD, HAMMER, ROD, AXE, SHOVEL, KINDS };     // all but the rod are heads and tools
enum Trait { MAGNETIC, LUCKY, DENSE, TOUGH, SMELTING, LIVING, GROWING, SWIFT, FIERCE };        // the metal's place in METALS
struct Metal {
    const char *id, *name;
    short ingot;
    unsigned char level; short uses; float speed, damage; unsigned char enchant;
    const char *trait, *digs, *fights;                          // what it does on a pickaxe or hammer, and on a sword
};
// The order is save data, because it gives the item numbers. Add new metals at the end.
static constexpr Metal METALS[] = {
    {"iron",        "Iron",        265,  2, 350,  6,    2,    14, "Magnetic", "What you dig lands at your feet.",      "One ingot mends it twice as far."},
    {"gold",        "Gold",        266,  2, 200,  9,    1,    22, "Lucky",    "Gems and smelted ore may drop double.", "Kills give more experience."},
    {"osmium",      "Osmium",      1100, 2, 600,  6.5f, 2.5f, 10, "Dense",    "The more worn it is, the less it wears.", "Hits slow the enemy down."},
    {"steel",       "Steel",       1104, 3, 900,  8,    3,    10, "Tough",    "Half of all uses cost nothing.",        "Half of all hits cost nothing."},
    {"ember_steel", "Ember Steel", 1283, 3, 800,  8,    3,    12, "Smelting", "Blocks drop already smelted.",          "Hits set the enemy on fire."},
    {"rose_gold",   "Rose Gold",   1284, 2, 450,  8,    2.5f, 20, "Living",   "Digging heals you now and then.",       "Every second hit heals you."},
    {"slime_steel", "Slime Steel", 1285, 3, 700,  7,    2.5f, 10, "Growing",  "Mends itself while you carry it.",      "Mends itself, and hits push far."},
    {"titanium",    "Titanium",    1381, 3, 1500, 10,   3.5f,   12, "Swift",    "Digging makes you dig faster still.",   "Hits make you run faster."},
    {"mars_steel",  "Mars Steel",  1456, 4, 1900, 9,    4,    14, "Fierce",   "Breaks obsidian and the like fast.",    "Each kill makes you stronger."},
};
enum { METAL_COUNT = sizeof METALS / sizeof *METALS, WOOD = -1, STICK = 280, FIRST_PART = 1286, FIRST_TOOL = 1320,
       TOOL_END = 1348, TOOLS_EACH = KINDS - 1,
       // Axes and shovels came later and have numbers of their own: two a metal, first the heads, then the tools.
       LATE_PART = 1348, LATE_TOOL = 1362, LATE_END = 1376,
       // From the eighth metal on, each has sixteen numbers in a row: its ingot, six parts, four pieces of armour, five tools.
       OLD_METALS = 7, FIRST_NEW = 1440, NEW_EACH = 16, NEW_PART = 1, NEW_ARMOR = 7, NEW_TOOL = 11, NEW_METALS = METAL_COUNT - OLD_METALS,
       NEW_END = FIRST_NEW + NEW_EACH * NEW_METALS, PIECES = 4 };
static int newOf(int metal, int place) { return FIRST_NEW + NEW_EACH * (metal - OLD_METALS) + place; }
static bool isNew(int item) { return item >= FIRST_NEW && item < NEW_END; }
static int placeOf(int item) { return (item - FIRST_NEW) % NEW_EACH; }
static int partOf(int metal, int kind)
{
    return metal >= OLD_METALS ? newOf(metal,NEW_PART + kind) : kind < AXE ? FIRST_PART + 4 * metal + kind : LATE_PART + 2 * metal + kind - AXE;
}
static int toolOf(int metal, int kind)                          // a rod has no tool: its number stays empty
{
    if (metal >= OLD_METALS) return kind == ROD ? newOf(metal,0) : newOf(metal,NEW_TOOL + (kind < ROD ? kind : kind - 1));
    return kind < AXE ? FIRST_TOOL + 4 * metal + kind : LATE_TOOL + 2 * metal + kind - AXE;
}
static bool isPart(int item)
{
    if (isNew(item)) return placeOf(item) >= NEW_PART && placeOf(item) < NEW_ARMOR;
    return (item >= FIRST_PART && item < FIRST_PART + 4 * OLD_METALS) || (item >= LATE_PART && item < LATE_PART + 2 * OLD_METALS);
}
static bool isTool(int item)
{
    if (isNew(item)) return placeOf(item) >= NEW_TOOL;
    return (item >= FIRST_TOOL && item < TOOL_END && (item - FIRST_TOOL) % 4 != ROD) || (item >= LATE_TOOL && item < LATE_END);
}
static int metalOf(int item)
{
    if (isNew(item)) return OLD_METALS + (item - FIRST_NEW) / NEW_EACH;
    return item >= LATE_PART ? (item - LATE_PART) % (LATE_TOOL - LATE_PART) / 2 : (item - (item >= FIRST_TOOL ? FIRST_TOOL : FIRST_PART)) / 4;
}
static int kindOf(int item)
{
    if (isNew(item)) { const int p = placeOf(item); return p < NEW_TOOL ? p - NEW_PART : p - NEW_TOOL + (p - NEW_TOOL >= ROD); }
    return item >= LATE_PART ? AXE + (item - LATE_PART) % 2 : (item - (item >= FIRST_TOOL ? FIRST_TOOL : FIRST_PART)) % 4;
}

// ---- armour, for the new metals only: a helmet, a chestplate, leggings and boots ----
struct Plate { short factor; int guard[PIECES] /* boots, leggings, chestplate, helmet, as the game counts */; float tough; const char *power; };
static constexpr Plate PLATES[] = {                             // diamond: 33, {3,6,8,3}, 2
    {33, {3,6,8,3}, 2,    "All four: you run faster."},
    {36, {3,6,8,3}, 2.5f, "All four: fire and lava cannot hurt you."},
};
static_assert(sizeof PLATES / sizeof *PLATES == NEW_METALS,"Every new metal has armour");
static int armorOf(int metal, int piece) { return newOf(metal,NEW_ARMOR + piece); }                     // piece 0 is the helmet
static bool isArmor(int item) { return isNew(item) && placeOf(item) >= NEW_ARMOR && placeOf(item) < NEW_TOOL; }
static int pieceOf(int item) { return placeOf(item) - NEW_ARMOR; }
static const char *pieceName(int piece) { return piece == 0 ? "Helmet" : piece == 1 ? "Chestplate" : piece == 2 ? "Leggings" : "Boots"; }
// Armour does not break either. It comes off while it can still take one more hit, and waits for the Tool Forge.
enum { ONE_HIT = 24 };
static bool armorSpent(int used, int most) { return most > 0 && used >= most - ONE_HIT; }

static const char *kindName(int kind)
{
    return kind == PICK ? "Pickaxe" : kind == SWORD ? "Sword" : kind == HAMMER ? "Hammer" : kind == AXE ? "Axe" : kind == SHOVEL ? "Shovel" : "Rod";
}
static int usesOf(int metal, int kind) { return METALS[metal].uses * (kind == HAMMER ? 4 : 1); }          // nine blocks at a time
static float speedOf(int metal, int kind) { return kind == HAMMER ? METALS[metal].speed * 0.4f : METALS[metal].speed; }
static const char *traitText(int metal, int kind)               // wood and earth have no ore to double
{
    if (metal == LUCKY && kind == SHOVEL) return "Gravel gives flint far more often.";
    if (metal == FIERCE && kind == SHOVEL) return "Digs at full speed under water.";
    return kind == SWORD || ((metal == LUCKY || metal == FIERCE) && kind == AXE) ? METALS[metal].fights : METALS[metal].digs;
}

struct Tool {
    signed char head, handle, kind;                             // handle: a metal or WOOD
    int level(int trait) const { return (head == trait) + (handle == trait); }          // both of one metal: twice as strong
};
static int pick(int level, int once, int twice) { return level > 1 ? twice : level ? once : 0; }
// Percent of uses that cost nothing.
static int sparedOf(const Tool &t, int used, int most)
{
    const int tough = pick(t.level(TOUGH),50,67), dense = most > 0 ? pick(t.level(DENSE),60,80) * (used < most ? used : most) / most : 0;
    return 100 - (100 - tough) * (100 - dense) / 100;
}
// A tool of ours never breaks. With its last use gone it stays in the bag, worn out: no digging, no hits, no powers, until it is mended.
static bool wornOut(int used, int most) { return most > 0 && used >= most; }
static int wearOf(int kind, bool hit) { return (kind == SWORD) == hit ? 1 : 2; }       // as the game counts: the wrong work costs double
static bool lastUse(int kind, bool hit, int used, int most) { return most > 0 && used + wearOf(kind,hit) >= most; }
static int luckOf(const Tool &t) { return pick(t.level(LUCKY),25,40); }                 // percent
static int healOf(const Tool &t) { return t.kind == SWORD ? pick(t.level(LIVING),50,100) : pick(t.level(LIVING),4,8); }     // percent for half a heart
static int fireOf(const Tool &t) { return pick(t.level(SMELTING),4,8); }                // seconds
static int slowOf(const Tool &t) { return pick(t.level(DENSE),3,6); }                   // seconds
static int growOf(const Tool &t) { return pick(t.level(GROWING),200,100); }             // ticks for one use
static int swiftOf(const Tool &t) { return pick(t.level(SWIFT),1,2); }                 // strength of Haste while digging, and of Speed after a hit
static int rageOf(const Tool &t) { return pick(t.level(FIERCE),8,16); }                 // seconds of Strength for a kill
// How much faster a block of that hardness breaks. Ores (3) and iron blocks (5) stay as they are, obsidian has 50.
static float forceOf(const Tool &t, float hardness)
{
    const float most = t.level(FIERCE) > 1 ? 6.0f : t.level(FIERCE) ? 4.0f : 1.0f, over = hardness / 5.0f;
    return over <= 1.0f ? 1.0f : over < most ? over : most;
}
static int bonusXp(const Tool &t) { return pick(t.level(LUCKY),4,8); }
static int mendOf(const Tool &t, int most) { return most / (t.level(MAGNETIC) ? 2 : 4); }      // uses for one ingot, rounded down
static int ingotsFor(const Tool &t, int used, int most)
{
    const int one = mendOf(t,most);
    return used <= 0 || one <= 0 ? 0 : (used + one - 1) / one;
}

// Only gems and smelted ore double: an ore block that drops itself could be placed and mined again for ever.
static bool oreBlock(int id) { return id == 14 || id == 15 || id == 16 || id == 21 || id == 56 || id == 73 || id == 74 || id == 129 || id == 153 || id == 280; }
enum { GRAVEL = 13, FLINT = 318 };
static bool flintInstead(int kind, int block, int drop) { return kind == SHOVEL && block == GRAVEL && drop == GRAVEL; }
static bool doubles(int block, int drop) { return oreBlock(block) && drop >= 256 && drop != 0x300 + block; }

// ---- the hammer: nine blocks in the plane of the face that was hit ----
static double sine(double degrees)
{
    double x = degrees - 360.0 * int(degrees / 360.0);
    if (x > 180) x -= 360; else if (x < -180) x += 360;
    if (x > 90) x = 180 - x; else if (x < -90) x = -180 - x;
    x *= 3.14159265358979 / 180;
    const double q = x * x;
    return x * (1 - q / 6 * (1 - q / 20 * (1 - q / 42 * (1 - q / 72 * (1 - q / 110)))));
}
static void lookOf(float yaw, float pitch, double (&out)[3])    // yaw 0 south, 90 west. pitch 90 down
{
    const double flat = sine(pitch + 90.0);
    out[0] = -sine(yaw) * flat; out[1] = -sine(pitch); out[2] = sine(yaw + 90.0) * flat;
}
// The axis (0 x, 1 y, 2 z) of the face through which the look enters a block.
static int faceAxis(const double (&eye)[3], const double (&look)[3], const int (&block)[3])
{
    double enter = -1e9, leave = 1e9;
    int face = -1, steep = 0;
    for (int a = 1; a < 3; ++a) if (look[a] * look[a] > look[steep] * look[steep]) steep = a;
    for (int a = 0; a < 3; ++a) {
        const double d = look[a], from = block[a] - eye[a];
        if (d < 1e-6 && d > -1e-6) {
            if (from > 0 || from + 1 < 0) return steep;         // looks past it: the block came from a delayed press
            continue;
        }
        const double t0 = (d > 0 ? from : from + 1) / d, t1 = (d > 0 ? from + 1 : from) / d;
        if (t0 > enter) { enter = t0; face = a; }
        if (t1 < leave) leave = t1;
    }
    return face < 0 || enter > leave ? steep : face;
}
static int plane(int axis, const int (&block)[3], int (&out)[8][3])
{
    int n = 0;
    for (int u = -1; u <= 1; ++u) for (int v = -1; v <= 1; ++v) {
        if (!u && !v) continue;
        out[n][axis] = block[axis];
        out[n][(axis + 1) % 3] = block[(axis + 1) % 3] + u;
        out[n][(axis + 2) % 3] = block[(axis + 2) % 3] + v;
        ++n;
    }
    return n;
}
// Obsidian beside a stone does not come along for the price of the stone.
static bool comesAlong(float centre, float other) { return other >= 0 && (other <= 3.0f || other <= centre); }
}
