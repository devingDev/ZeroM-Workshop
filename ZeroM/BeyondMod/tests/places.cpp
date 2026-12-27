// The Moon, Mars and the dreams on the PC: can everything be reached, are the ores there, does nobody start in a wall?
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "../src/dream.h"
#include "../src/things.h"
using namespace beyond;
static Site stands;                       // the wreck or ruin that is there while its way is walked
static int at(int place, int x, int y, int z)
{
    if (stands.on()) {
        const Spot c = stands.at();
        const int dx = x - c.x, dz = z - c.z, dy = y - height(place,c.x,c.z);
        const int half = reach(stands.kind());
        if (dx >= -half && dx <= half && dz >= -half && dz <= half && dy >= SITE_LOW && dy <= SITE_HIGH) {
            const int k = siteBlock(place,stands.kind(),dx,dy,dz);
            if (k != NATURE) return k;
        }
    }
    const int t = thingAt(place,x,y,z);
    return t >= 0 ? t : y < 20 || y >= 90 ? 0 : blockOf(place,x,y,z,height(place,x,z));
}
static bool open(int key) { return key == AIR || key == WATER || key == POPPY || key == DAISY; }
static int crateX, crateY, crateZ;
static bool walk(int place)              // steps of one block up, any fall down to solid ground, swimming
{
    enum { W = 2 * RIM, LOW = 40, H = 50 };
    std::vector<unsigned char> seen(W * W * H);
    std::vector<int> todo;
    auto visit = [&](int x, int y, int z) {
        if (x < -RIM || x >= RIM || z < -RIM || z >= RIM || y < LOW || y >= LOW + H) return;
        const int i = ((x + RIM) * W + z + RIM) * H + y - LOW;
        if (!seen[i]) { seen[i] = 1; todo.push_back(i); }
    };
    auto fits = [&](int x, int y, int z) { return open(at(place,x,y,z)) && open(at(place,x,y + 1,z)); };
    assert(fits(0,GROUND + 1,0));
    visit(0,GROUND + 1,0);
    for (size_t n = 0; n < todo.size(); ++n) {
        const int i = todo[n], y = i % H + LOW, z = i / H % W - RIM, x = i / H / W - RIM;
        const bool swims = at(place,x,y,z) == WATER;
        if (!swims && open(at(place,x,y - 1,z)) && fits(x,y - 1,z)) { visit(x,y - 1,z); if (at(place,x,y - 1,z) != WATER) continue; }
        if (swims && fits(x,y + 1,z)) visit(x,y + 1,z);
        static const int D[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
        for (auto &d : D) for (int up = 0; up < (place == MOON ? 3 : 2); ++up) if (fits(x + d[0],y + up,z + d[1]) && (!up || fits(x,y + up,z))) visit(x + d[0],y + up,z + d[1]);
    }
    if (stands.on()) {                   // can its crate be used from where one can stand?
        for (int dx = -2; dx <= 2; ++dx) for (int dz = -2; dz <= 2; ++dz) for (int dy = -2; dy <= 1; ++dy)
            if ((dx || dz) && seen[((crateX + dx + RIM) * W + crateZ + dz + RIM) * H + crateY + dy - LOW]) return true;
        return false;
    }
    Thing t[8];
    for (int i = 0, n = things(place,t); i < n; ++i) {
        if (rowOf(t[i].key) != DOOR_LOW && rowOf(t[i].key) != GIFT && rowOf(t[i].key) != ROCKET_FOOT) continue;
        bool near = false;
        for (int dx = -2; dx <= 2; ++dx) for (int dz = -2; dz <= 2; ++dz) {
            const int x = t[i].x + dx, z = t[i].z + dz;
            if (x >= -RIM && x < RIM && z >= -RIM && z < RIM) near |= seen[((x + RIM) * W + z + RIM) * H + t[i].y - LOW] != 0;
        }
        if (!near) printf("place %d: thing %d at %d %d %d cannot be reached\n",place,t[i].key & 15,t[i].x,t[i].y,t[i].z);
        assert(near);
        assert(!open(at(place,t[i].x,t[i].y - 1,t[i].z)) && "stands on something");
    }
    printf("place %d: %d places to stand\n",place,int(todo.size()));
    return true;
}
int main()
{
    for (int p = MOON; p < PLACES; ++p) {
        const Spot c = centre(p);
        assert(placeOfChunk(c.x,c.z) == p && placeAt(c.x * 16 - RIM,c.z * 16 + RIM - 1) == p && placeAt(c.x * 16 + RIM,c.z * 16) != p);
        assert(c.x + HALF <= 64 && c.x - HALF >= -64 && c.z + HALF <= 64 && c.z - HALF >= -64);       // inside the End
        for (int d = -8 * HALF * 2; d < 8 * HALF * 2; ++d) for (int m : {c.x * 16,c.z * 16}) assert(unwrap(int(unsigned(m + d) << 22) >> 22,m) == m + d);    // a changed block finds its place again
        assert(c.x * c.x + c.z * c.z > 32 * 32);                 // far from the dragon
        for (int q = NOWHERE; q < p; ++q) { const Spot o = centre(q); assert(o.x - c.x >= 2 * HALF || c.x - o.x >= 2 * HALF || o.z - c.z >= 2 * HALF || c.z - o.z >= 2 * HALF); }
        walk(p);
    }
    assert(placeOfChunk(0,0) == NOWHERE && placeOfChunk(0,25) == NOWHERE);
    // The outer island is there whoever has its seat, and gets the seat back once nobody is away or on the way.
    assert(outerIsland(0,25) && outerIsland(-6,19) && outerIsland(5,30) && !outerIsland(6,25) && !outerIsland(0,18) && !outerIsland(0,0));
    for (int p = NOWHERE; p < PLACES; ++p) for (int goal = NOWHERE; goal < PLACES; ++goal) {
        assert(seatOf(p,false,goal) == p);
        assert(seatOf(p,true,goal) == (p ? p : goal));           // while the client still answers with the old place, that one stays open
        if (p) assert(!outerIsland(centre(p).x,centre(p).z));
    }
    int found[KINDS] = {0}, steep = 0;
    for (int p = MOON; p <= MARS; ++p) for (int x = -RIM; x < RIM; ++x) for (int z = -RIM; z < RIM; ++z) {
        const int top = height(p,x,z);
        assert(top > 40 && top < 86);
        if (p == MOON && x + 1 < RIM) { const int d = height(p,x + 1,z) - top; steep += d > 3 || d < -3; }
        for (int y = 24; y <= top; ++y) { const int k = blockOf(p,x,y,z,top); assert(k); if (k >> 4 == ZM_BLOCK_BEYOND) ++found[k & 15]; }
    }
    printf("ores: cheese %d, titanium %d, rusty %d, ember %d; %d steep edges\n",found[CHEESE],found[TITANIUM_ORE],found[RUSTY_ORE],found[EMBER_ORE],steep);
    for (int k : {CHEESE,TITANIUM_ORE,RUSTY_ORE,EMBER_ORE}) assert(found[k] > 4000 && found[k] < 80000);
    // Nights: the first one dreams, all three dreams come in turn, and never more than six nights without.
    Memory m; m.clear();
    int seen = 0, longest = 0, count = 0;
    for (uint32_t night = 0; night < 4000; ++night) {
        const bool d = dreams(mix(int(night),7,9),m.without(),!m.ever());
        assert(night || d);
        const int next = nextDream(m.last());
        if (d) { assert(isDream(next)); if (count < 3) seen |= 1 << next; ++count; }
        m.night(d ? next : 0);
        if (m.without() > longest) longest = m.without();
    }
    assert(seen == (1 << MEADOW | 1 << POOLS | 1 << HALLWAY) && longest <= 6 && count > 800 && count < 1700);
    m.take(POOLS); const int kept = m.nights; m.night(0); m.night(MARS + 1);
    assert(m.took(POOLS) && !m.took(MEADOW) && !m.took(HALLWAY) && (kept >> 17) == (m.nights >> 17));
    // Mars asks once for something only the Moon has. The way home is always free.
    Price price[PRICES];
    assert(priceOf(MOON,false,price) == 1 && price[0].item == ROCKET_FUEL && price[0].count == 1);
    assert(priceOf(MARS,false,price) == 3 && price[0].count == 2 && price[1].item == CHEESE_SLICE && price[2].item == TITANIUM);
    assert(priceOf(MARS,true,price) == 2 && priceOf(MOON,true,price) == 1);
    for (int s = 0; s < 2; ++s) for (int p : {NOWHERE,MEADOW,POOLS,HALLWAY}) assert(priceOf(p,s,price) == 0);
    for (int k = 0; k < KINDS; ++k) for (uint32_t luck = 0; luck < 3000; ++luck) { const Price l = lootOf(k,luck * 7919,int(luck % 4)); assert(l.count >= 0 && l.count <= 8); }
    for (int d = 0; d < 16; ++d) { const Box h = hullOf(d); assert(h.x0 >= 0 && h.y0 >= 0 && h.z0 >= 0 && h.x1 <= 16 && h.y1 <= 16 && h.z1 <= 16 && h.x0 < h.x1 && h.y0 < h.y1); }
    for (int i = 0; i < 6; ++i) for (int d = 0; d < 16; ++d) assert(faceOf(block(d),i) < BLOCK_PICTURES && faceOf(tall(d),i) < BLOCK_PICTURES);
    // Wrecks and ruins: on every spot in use the crate is there once, can be reached, and stays away from the rocket and the rim.
    int used = 0;
    for (int p = MOON; p <= MARS; ++p) {
        int good = 0;
        for (int i = 0; i < SITES; ++i) {
            const Spot s = siteAt(p,i);
            assert(s.x * s.x + s.z * s.z > 38 * 38 && s.x > -RIM + 10 && s.x < RIM - 10 && s.z > -RIM + 10 && s.z < RIM - 10);
            for (int j = 0; j < i; ++j) { const Spot o = siteAt(p,j); const int dx = abs(o.x - s.x), dz = abs(o.z - s.z); assert(dx > 2 * SITE_HALF || dz > 2 * SITE_HALF); }
            if (!siteFits(p,i)) continue;
            ++good;
            for (int kind : {p == MARS ? int(WRECK) : int(SAUCER),int(RUIN)}) {
                stands.set(p,kind,i);
                assert(stands.on() && stands.place() == p && stands.kind() == kind && stands.index() == i && !stands.built());
                int crates = 0;
                for (int x = -SITE_HALF; x <= SITE_HALF; ++x) for (int y = SITE_LOW; y <= SITE_HIGH; ++y) for (int z = -SITE_HALF; z <= SITE_HALF; ++z) {
                    const int k = siteBlock(p,kind,x,y,z);
                    assert(siteFree(p,x,y,z,landAt(p,s.x + x,height(p,s.x,s.z) + y,s.z + z),k == NATURE ? int(AIR) : k));
                    if (k == tall(CRATE) || k == tall(VAULT)) { ++crates; assert((k == tall(VAULT)) == (kind == RUIN)); crateX = s.x + x; crateY = height(p,s.x,s.z) + y; crateZ = s.z + z; }
                }
                assert(crates == 1);
                if (!walk(p)) { printf("place %d spot %d kind %d: the crate cannot be reached\n",p,i,kind); assert(!"reach"); }
                stands.done(); assert(stands.built() && stands.index() == i && stands.kind() == kind);
                stands.word = 0;
                ++used;
            }
        }
        printf("place %d: %d of %d spots are level enough\n",p,good,int(SITES));
        assert(good >= 6);
        int last = -1;
        for (uint32_t k = 0; k < 500; ++k) { const int n = nextSite(p,last,3,mix(int(k),p,5)); assert(n != last && n != 3 && siteFits(p,n)); last = n; }
        assert(!siteFree(p,0,1,0,AIR,54 << 4 | 2));             // somebody's chest
    }
    // The Warden's arena: a corner of its own, the altar in reach, walls that hide a player from the great eye.
    int lairs = 0, last = -1;
    for (int k = 0; k < LAIRS; ++k) {
        const int i = nextLair(last);
        const Spot s = lairAt(i);
        printf("arena %d: %d blocks to move\n",i,rough(i));
        if (k == 0) assert(rough(i) < 1500);
        for (int j = 0; j < SITES; ++j) { const Spot o = siteAt(MARS,j); const int dx = abs(o.x - s.x), dz = abs(o.z - s.z); assert(dx > SITE_HALF + LAIR_HALF || dz > SITE_HALF + LAIR_HALF); }
        assert(s.x - LAIR_HALF >= -RIM && s.x + LAIR_HALF < RIM && s.z - LAIR_HALF >= -RIM && s.z + LAIR_HALF < RIM);
        stands.set(MARS,LAIR,i);
        assert(stands.on() && stands.kind() == LAIR && stands.index() == i && stands.at().x == s.x && stands.at().z == s.z);
        int altars = 0, cover = 0;
        for (int x = -LAIR_HALF; x <= LAIR_HALF; ++x) for (int z = -LAIR_HALF; z <= LAIR_HALF; ++z) {
            for (int y = SITE_LOW; y <= SITE_HIGH; ++y) if (siteBlock(MARS,LAIR,x,y,z) == tall(ALTAR)) { ++altars; assert(!x && y == 1 && !z); }
            cover += siteBlock(MARS,LAIR,x,2,z) > 0;
        }
        assert(altars == 1 && cover == 16);
        crateX = s.x; crateY = height(MARS,s.x,s.z) + 1; crateZ = s.z;
        if (walk(MARS)) ++lairs; else assert(k && "the altar cannot be reached");
        stands.word = 0;
        last = i;
    }
    printf("%d of 4 arenas can be walked to\n",lairs);
    // Crates: a map in the first, one of each unique thing before any comes twice, never more than fits.
    int finds = 0, maps = 0, cores = 0, special = 0;
    Price loot[8];
    int paid = SHIELDED;                                        // 3000 crates must not touch the bit of the heat shield
    for (int k = 0; k < 300; ++k) { crateLoot(k & 1,MARS,paid,uint32_t(k),loot); assert(paid & SHIELDED); }
    for (int k = 0; k < 3000; ++k) {
        const bool vault = k % 4 == 3;
        const int before = finds & ALL_FOUND, n = crateLoot(vault,k & 1 ? MARS : MOON,finds,uint32_t(k) * 7919u,loot);
        assert(n >= 4 && n <= 8 && loot[0].item == ROCKET_FUEL);
        int unique = 0;
        for (int i = 0; i < n; ++i) {
            assert(loot[i].count > 0 && loot[i].count <= 16);
            maps += loot[i].item == STAR_MAP; cores += loot[i].item == STAR_CORE;
            for (int u = 0; u < UNIQUES; ++u) if (loot[i].item == uniqueAt(u)) { ++unique; assert(before == ALL_FOUND || !(before >> u & 1)); }
        }
        if (!k) assert(loot[n - 1].item == STAR_MAP);
        assert(unique == (vault ? 1 : unique) && unique <= 1);
        special += unique;
    }
    assert(!(finds & SHIELDED));
    printf("3000 crates: %d maps, %d star cores, %d unique things; %d wrecks and ruins walked to\n",maps,cores,special,used);
    assert(maps > 800 && maps < 1200 && cores > 170 && cores < 340);          // about one in eleven crates and ruins
    printf("PASS  places: every door, gift and rocket can be reached\n");
}
