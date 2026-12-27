#pragma once
// Mob Cards and the Mob Farm. No game calls here.
// The mob and its kills live in the card's data value, so a card needs no NBT and
// works in chests and the Storage Grid. MOBS is save data: only add at the end.
namespace mobs {
struct Drop { int id, aux; const char *name; };
struct Mob {
    uint32_t type;       // low word of the entity's GetType (the high word is 0)
    uint32_t list;       // the game's own drop list (a ResourceLocation), 0: only the drops below
    const char *name;
    bool nether;         // burns Coal Coke in place of Bio Fuel
    Drop drops[4];       // what a sample in the Aim slot can pick
};
static const int SKULL = 397, SKULL_WITHER = 1, SKULL_ODDS = 120;   // 20 min a skull with a Diamond card, no upgrades
static const Mob MOBS[] = {
    {0x5D550040, 0x81DBA010, "Zombie", false, {{367,0,"Rotten Flesh"}, {265,0,"Iron Ingot"}, {391,0,"Carrot"}, {392,0,"Potato"}}},
    {0x5D540441, 0x81DB9AB8, "Skeleton", false, {{352,0,"Bone"}, {262,0,"Arrow"}}},
    {0x5D540041, 0x81DB8F78, "Creeper", false, {{289,0,"Gunpowder"}}},
    {0x5D560040, 0x81DB9C20, "Spider", false, {{287,0,"String"}, {375,0,"Spider Eye"}}},
    {0x5D540043, 0x81DB9170, "Enderman", false, {{368,0,"Ender Pearl"}}},
    {0x5D540045, 0x81DB8DC8, "Blaze", true, {{369,0,"Blaze Rod"}, {348,0,"Glowstone Dust"}}},
    {0x5D108000, 0x81DB9B90, "Slime", false, {{341,0,"Slimeball"}}},
    {0x5D0000C1, 0x81DB92D8, "Ghast", true, {{370,0,"Ghast Tear"}, {289,0,"Gunpowder"}}},
    {0x5D544000, 0x81DB9368, "Guardian", false, {{409,0,"Prismarine Shard"}, {410,0,"Prismarine Crystals"}, {349,0,"Raw Fish"}}},
    {0x2D6A0000, 0x81DB8F30, "Cow", false, {{334,0,"Leather"}, {363,0,"Raw Beef"}}},
    {0x2D680003, 0x81DB9710, "Pig", false, {{319,0,"Raw Porkchop"}}},
    // The sheep's list reads the colour of a living sheep, so its drops are rolled here.
    {0x2D680002, 0, "Sheep", false, {{35,0,"White Wool"}, {423,0,"Raw Mutton"}}},
    {0x0D680004, 0x81DB8EA0, "Chicken", false, {{288,0,"Feather"}, {365,0,"Raw Chicken"}}},
    {0x2D680005, 0x81DB9830, "Rabbit", false, {{415,0,"Rabbit Hide"}, {411,0,"Raw Rabbit"}, {414,0,"Rabbit's Foot"}}},
    {0x0D502001, 0x81DB9C68, "Squid", false, {{351,0,"Ink Sac"}}},
    {0x5D540442, 0x81DB9F38, "Wither Skeleton", true, {{352,0,"Bone"}, {263,0,"Coal"}, {SKULL,SKULL_WITHER,"Wither Skull"}}},
};
static const int COUNT = sizeof MOBS / sizeof *MOBS;
enum Rank { NEW, BRONZE, SILVER, GOLD, DIAMOND, RANKS };
static const int NEED[RANKS] = {0, 5, 20, 50, 120};
static const char *const RANK_NAMES[RANKS] = {"New", "Bronze", "Silver", "Gold", "Diamond"};
static const int MOB_BITS = 5, MOST = NEED[DIAMOND];
static_assert(COUNT < (1 << MOB_BITS) && ((MOST << MOB_BITS) | COUNT) < 32768, "a card fits the saved item data");
static const int FARM_KILLS_PER_POINT = 4;   // the machine trains its card, slower than fighting

struct Card {
    int mob, kills;      // mob: index in MOBS, -1 for a blank card
    int rank() const { int r = NEW; while (r < DIAMOND && kills >= NEED[r+1]) ++r; return r; }
    int next() const { int r = rank(); return r == DIAMOND ? 0 : NEED[r+1]; }
    int data() const { return mob < 0 ? 0 : (mob + 1) | kills << MOB_BITS; }
};
static Card card(int data)
{
    int mob = (data & ((1 << MOB_BITS) - 1)) - 1, kills = data >> MOB_BITS;
    if (data <= 0 || mob < 0 || mob >= COUNT) return {-1,0};
    return {mob, kills > MOST ? MOST : kills};
}
static int find(uint32_t type)
{
    for (int i = 0; i < COUNT; ++i) if (MOBS[i].type == type) return i;
    return -1;
}
static const Drop *drop(int mob, int id, int aux)
{
    if (mob >= 0 && mob < COUNT)
        for (const Drop &d : MOBS[mob].drops) if (d.id && d.id == id && d.aux == aux) return &d;
    return nullptr;
}
static bool skull(int id, int aux) { return id == SKULL && aux == SKULL_WITHER; }
static int aimRank(const Drop &d) { return skull(d.id,d.aux) ? DIAMOND : SILVER; }
static int killsPerCycle(int rank) { return rank == DIAMOND ? 2 : 1; }

struct Stack { int id, aux, count; };
struct Loot {
    static const int MAX = 12;
    Stack s[MAX];
    int n;
    void add(int id, int aux, int count)
    {
        if (id <= 0 || count <= 0) return;
        for (int i = 0; i < n; ++i) if (s[i].id == id && s[i].aux == aux) { s[i].count += count; return; }
        if (n < MAX) s[n++] = {id,aux,count};
    }
};
// roll(mob, loot): one kill from the game's list. random(n): 0..n-1.
// Aiming rolls twice and keeps only that drop. A skull never comes without aiming for it.
template<class Roll, class Random>
static bool cycle(const Card &c, const Drop *aim, Roll roll, Random random, Loot &out)
{
    out.n = 0;
    for (int k = killsPerCycle(c.rank()); k-- > 0;) {
        if (aim && skull(aim->id,aim->aux)) {
            if (!random(SKULL_ODDS)) out.add(aim->id,aim->aux,1);
            continue;
        }
        for (int again = aim ? 2 : 1; again-- > 0;) {
            Loot one = {};
            if (!MOBS[c.mob].list) {
                one.add(35,0,1);
                one.add(423,0,1 + random(2));
            } else if (!roll(c.mob,one)) return false;
            for (int i = 0; i < one.n; ++i)
                if (aim ? one.s[i].id == aim->id && one.s[i].aux == aim->aux : !skull(one.s[i].id,one.s[i].aux))
                    out.add(one.s[i].id,one.s[i].aux,one.s[i].count);
        }
    }
    return true;
}

// Which card in a bag takes a kill: one of that mob that can still rank up, then a blank one.
template<class CardAt> static int taker(int slots, int mob, CardAt at)
{
    int blank = -1;
    for (int i = 0; i < slots; ++i) {
        int data = at(i);          // -1: no card here
        if (data < 0) continue;
        Card c = card(data);
        if (c.mob == mob) { if (c.kills < MOST) return i; blank = -2; }
        else if (c.mob < 0 && blank == -1) blank = i;
    }
    return blank < 0 ? -1 : blank;   // a finished card of this mob keeps the blank one blank
}
}
