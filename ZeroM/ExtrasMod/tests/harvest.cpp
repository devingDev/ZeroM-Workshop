// Harvest and replant: which plants, how far a hoe reaches, and where every seed goes.
#include "../src/harvest.h"
#include "../../common/include/farm_crops.h"
#include <assert.h>
#include <initializer_list>
#include <map>
#include <random>
#include <stdint.h>
#include <stdio.h>
#include <tuple>

struct Pos { int x, y, z; };
struct Level {};
struct Item { int id; };
struct Stack { char pad0[8]; int count; char pad1[4]; Item *item; char pad2[24]; int aux; };
template<class T> static T &at(void *p, unsigned off);
// The real drop filter, on a stand-in stack. On the PC pointers are longer, so the offsets are mapped.
namespace zitems {
template<class T> struct Read;
template<> struct Read<void *> { static void *&of(void *s, unsigned off) { assert(off == 0x10); return reinterpret_cast<void *&>(static_cast<Stack *>(s)->item); } };
template<> struct Read<int> { static int &of(void *s, unsigned off) { assert(off == 8 || off == 0x1C); return off == 8 ? static_cast<Stack *>(s)->count : static_cast<Stack *>(s)->aux; } };
template<class T> static T &field(void *s, unsigned off) { return Read<T>::of(s,off); }
static int itemIdOf(void *item) { return static_cast<Item *>(item)->id; }
}
static struct { void *hookGameFunction(uint32_t, const void *) { return this; } } loader, *zm = &loader;
static std::map<std::pair<int,int>,int> ground;
static void landed(void *, Level *, const Pos *, void *stack)
{
    Stack *s = *static_cast<Stack **>(stack);
    assert(s->count > 0);
    ground[{s->item->id,s->aux}] += s->count;
}
static void landed(void *, void *, Level *, const Pos *, int) {}
#define ZEROM_NEXT(fn, ref, ...) landed(ref,__VA_ARGS__)
namespace vein {
using zitems::field;
static const Pos *landing(Level *, const Pos *p) { return p; }
}
#include "../src/vein_drops.inc"
using namespace harvest;

#define KITCHEN_CROP(c) {farm::FIRST_BLOCK + (c) / farm::PER_BLOCK,3,farm::RIPE,farm::plantedOf(c),0}
#define KITCHEN_FOUR(c) KITCHEN_CROP(c), KITCHEN_CROP(c + 1), KITCHEN_CROP(c + 2), KITCHEN_CROP(c + 3)
static const Crop KITCHEN[farm::CROPS] = {KITCHEN_FOUR(0), KITCHEN_FOUR(4), KITCHEN_FOUR(8), KITCHEN_FOUR(12)};
#undef KITCHEN_FOUR
#undef KITCHEN_CROP
static const Crop *expected(int key)
{
    if (farm::isCrop(key)) return farm::stageOf(key) >= farm::RIPE ? &KITCHEN[farm::cropOf(key)] : nullptr;
    return ripe(key);
}
static std::mt19937 rng(11);
struct Field {
    std::map<std::tuple<int,int,int>,int> keys;
    bool allowed = true;
    int cuts = 0, plants = 0, dropped = 0;
    int &at(const Pos &p) { return keys[std::make_tuple(p.x,p.y,p.z)]; }
    int read(const Pos &p) { return at(p); }
    bool shared(const Pos &p,int key)
    {
        const auto *c = expected(key);
        if (!farm::isCrop(key) || !c || !cut(p,*c)) return false;
        plant(p,young(key,*c));
        return true;
    }
    void drop(int id, int aux, int n)
    {
        Level level;
        Item item = {id};
        Stack stack = {};
        stack.item = &item; stack.aux = aux; stack.count = n;
        void *shared[2] = {&stack,nullptr};
        Pos p = {0,0,0};
        dropped += n;
        vein::popResource(&level,&p,shared);
    }
    bool cut(const Pos &p, const Crop &crop)
    {
        if (!allowed) return false;
        assert(expected(at(p)) == &crop);
        vein::spare = {crop.seed,crop.aux,true};
        const int before = dropped;
        int lying = 0;
        for (auto &g : ground) lying += g.second;
        if (crop.block == 59) drop(296,0,1);
        if (crop.block == 207) drop(434,0,1);
        if (farm::isCrop(crop.block << 4)) drop(1200,0,2);
        const int seeds = int(rng() % 4) + (crop.block != 59 && crop.block != 207);
        if (crop.block == 127) drop(351,3,3);
        else for (int i = 0; i < seeds; ++i) drop(crop.seed,crop.aux,1);
        if (crop.block == 142 && rng() % 50 == 0) drop(394,0,1);
        for (auto &g : ground) lying -= g.second;
        // Exactly one seed stays in the ground, if there was one.
        assert(-lying == dropped - before - ((seeds > 0 || crop.block == 127) ? 1 : 0));
        assert(vein::spare.wanted == !(seeds > 0 || crop.block == 127));
        vein::spare.wanted = false;
        at(p) = 0;
        ++cuts;
        return true;
    }
    void plant(const Pos &p, int key) { assert(!at(p)); at(p) = key; ++plants; }
};

int main()
{
    int plants = 0;
    for (int key = 0; key < 319 << 4; ++key) {
        const Crop *c = expected(key);
        const int id = key >> 4, data = key & 15;
        const bool want = ((id == 59 || id == 141 || id == 142) && (data & 7) == 7) || ((id == 207 || id == 115) && (data & 3) == 3) ||
                          (id == 127 && data >> 2 >= 2) || (id >= 284 && id <= 287 && (data & 3) == 3);
        assert((c != nullptr) == want);
        if (!c) continue;
        const int fresh = young(key,*c);
        assert(!expected(fresh) && fresh >> 4 == id && (id != 127 || ((fresh ^ key) & 3) == 0));
        if (farm::isCrop(key)) assert(farm::cropOf(fresh) == farm::cropOf(key) && !farm::stageOf(fresh) && c->seed == farm::plantedOf(farm::cropOf(key)));
        ++plants;
    }
    assert(!expected(-1) && hoe(290) && hoe(294) && hoe(1006) && !hoe(0) && !hoe(295));
    static const int KINDS_AND_MORE[] = {0,1,2,59,60,104,105,115,127,141,142,207,83,284,286,287};
    int single = 0, wide = 0;
    for (int round = 0; round < 40000; ++round) {
        Field f;
        f.allowed = round % 17 != 0;
        for (int x = -2; x <= 2; ++x) for (int y = 3; y <= 5; ++y) for (int z = -2; z <= 2; ++z)
            f.at({x,y,z}) = KINDS_AND_MORE[rng() % 16] << 4 | int(rng() % 2 ? 7 : rng() % 16);
        const auto before = f.keys;
        const Pos at = {0,4,0};
        const Crop *aim = expected(f.at(at));
        const bool big = round & 1;
        const int n = take(f,at,big);
        assert(n == f.cuts && n == f.plants && (n > 0) == (aim && f.allowed) && n <= (big ? 9 : 1));
        for (auto &k : before) {
            const int x = std::get<0>(k.first), y = std::get<1>(k.first), z = std::get<2>(k.first), now = f.keys[k.first];
            const Crop *c = expected(k.second);
            const bool own = !x && !z && y == 4;
            const bool near = y == 4 && x*x <= 1 && z*z <= 1 && big && c && c->block != 127 && aim && aim->block != 127;
            const bool taken = n && (own || near);
            assert(now == (taken ? young(k.second,*c) : k.second));
        }
        single += n == 1;
        wide += n > 1;
    }
    assert(single > 1000 && wide > 1000);
    // Without a harvest nothing is held back.
    ground.clear();
    Field f;
    f.drop(295,0,1);
    assert((ground[{295,0}]) == 1);
    printf("PASS  %d ripe states of 22 crops, %d single and %d hoe harvests: replanted, one seed kept, nothing else touched\n",plants,single,wide);
}
