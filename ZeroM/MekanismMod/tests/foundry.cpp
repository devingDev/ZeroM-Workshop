// The Big Smeltery: whole cubes only, pictures, pipes on every outer place, the alloys, and that no metal is ever lost.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <initializer_list>
#include <tuple>
#include "../../common/include/pipez_routes.h"
#include "../../common/include/pipez_geometry.h"
#include "../../common/include/block_labels.h"
#include "../../PipezMod/src/pipe_sides.h"
#include "../../ZeroM-base/include/devlook.h"
#include "../../KitchenMod/src/dishes.h"
#include "../src/melt.h"
using P = std::tuple<int,int,int>;
static std::map<P,int> world;
static int read(int x, int y, int z) { auto i = world.find(P(x,y,z)); return i == world.end() ? 0 : i->second; }
static void build(const coke::Spot &m, int code)
{
    coke::cube(m,[&](int x, int y, int z) { world[P(x,y,z)] = code; return true; });
    world[P(m.x,m.y,m.z)] = foundry::HEART;
}
static void shape()
{
    static pipez::Routes graph;
    int broken = 0, pipes = 0;
    for (int face = 2; face < 6; ++face) {
        const coke::Spot m = {-1,40,-16,face};
        const int cx = m.x - coke::EAST[face], cz = m.z - coke::SOUTH[face];
        world.clear();
        build(m,foundry::BRICK);
        assert(world.size() == 27 && foundry::whole(read,m.x,m.y,m.z) == face && !foundry::missing(read,m.x,m.y,m.z));
        assert(!foundry::facing(read,m.x,m.y,m.z) && !bigMachine::outline(read,m.x,m.y,m.z).high);
        const auto shell = world;
        for (const auto &cell : shell) {
            if (cell.first == P(m.x,m.y,m.z)) continue;
            for (int bad : {0,1 << 4,int(coke::BRICK),-1}) {
                world[cell.first] = bad;
                assert(!foundry::whole(read,m.x,m.y,m.z) && foundry::missing(read,m.x,m.y,m.z) == 1);
                ++broken;
            }
            world[cell.first] = cell.second;
        }
        for (int code : {int(foundry::GLOW),int(foundry::GLOW_TOO),int(foundry::PART)}) {
            build(m,foundry::PART);
            int windows = 0;
            coke::cube(m,[&](int x, int y, int z) { if (foundry::window(m,x,y,z)) { world[P(x,y,z)] = code; ++windows; } return true; });
            assert(windows == 4 && foundry::whole(read,m.x,m.y,m.z) == face && foundry::facing(read,m.x,m.y,m.z) == face);
            for (int side = 1; side < 6; ++side) {
                int x, y, z;
                foundry::signal(m,side,x,y,z);
                assert(foundry::window(m,x,y,z) && read(x,y,z) == code);
            }
        }
        coke::cube(m,[&](int x, int y, int z) {
            coke::Spot f = {};
            assert(foundry::find(read,x,y,z,f) && P(f.x,f.y,f.z) == P(m.x,m.y,m.z) && f.face == face);
            int hx = x, hy = y, hz = z;
            assert(bigMachine::heart(read,hx,hy,hz) && P(hx,hy,hz) == P(m.x,m.y,m.z));
            return true;
        });
        for (int color = -1; color < foundry::COLORS; ++color) for (int side = 1; side < 6; ++side) {      // each side is one whole picture
            std::set<int> tiles;
            int lit = 0;
            for (const auto &cell : world) {
                const int x = std::get<0>(cell.first), y = std::get<1>(cell.first), z = std::get<2>(cell.first);
                const bool outer = side == 1 ? y == m.y + 1 : side < 4 ? z == cz + coke::SOUTH[side] : x == cx + coke::EAST[side];
                const int t = foundry::tile(m,x,y,z,side,color);
                assert(outer ? t >= 0 && t < foundry::TILES : t == foundry::PLAIN);
                if (!outer) continue;
                tiles.insert(t);
                if (t >= foundry::HOT) { ++lit; assert((t - foundry::HOT) / foundry::HOT_EACH == color); }
            }
            assert(tiles.size() == 9 && lit == (color < 0 ? 0 : side == 1 ? 1 : 3));
        }
        const bigMachine::Outline o = bigMachine::outline(read,m.x,m.y,m.z);
        assert(bigMachine::places(o) == 54);
        for (int at = 0; at < 54; ++at) {
            static const int DX[] = {0,0,0,0,-1,1}, DY[] = {-1,1,0,0,0,0}, DZ[] = {0,0,-1,1,0,0};
            int side, x, y, z, ctrl[3] = {};
            bigMachine::place(o,at,side,x,y,z);
            const P pipe(x,y,z), far(x + DX[side],y + DY[side],z + DZ[side]);
            assert(!world.count(pipe) && world.count(P(x - DX[side],y - DY[side],z - DZ[side])));
            world[pipe] = ZM_BLOCK_PIPEZ << 4;
            world[far] = ZM_BLOCK_PIPEZ << 4 | 8;
            assert(graph.find(read,m.x,m.y,m.z,ctrl) & PIPE_ITEMS);
            assert(P(ctrl[0],ctrl[1],ctrl[2]) == far);
            world.erase(pipe); world.erase(far);
            ++pipes;
        }
    }
    world.clear();                                              // two that share a wall
    build({1,10,2,3},foundry::PART);
    build({3,10,0,2},foundry::PART);
    world[P(1,10,2)] = foundry::HEART;
    assert(foundry::whole(read,1,10,2) == 3 && foundry::whole(read,3,10,0) == 2);
    assert(pipez::joins(0,foundry::PART) && pipez::joins(5,foundry::GLOW) && !pipez::joins(2,foundry::PART) && !pipez::joins(0,foundry::BRICK));
    assert(!strcmp(blockLabel(foundry::BRICK),"Smeltery Bricks") && !strcmp(blockLabel(foundry::PART),"Big Smeltery") && !strcmp(blockLabel(foundry::GLOW_TOO),"Big Smeltery") && !strcmp(blockLabel(foundry::HEART),"Big Smeltery"));
    assert(devlook::described(foundry::GLOW_TOO) && !devlook::described(foundry::BRICK));
    int aux;
    assert(pictureItem(foundry::PART,true,&aux) == ZM_BLOCK_WORKSHOP + 0x300 && aux == 14);
    printf("PASS  Big Smeltery as one machine: %d broken cubes, all pictures, %d places for pipes, a shared wall\n",broken,pipes);
}

using namespace melt;
struct Box { int in[KINDS]; int out, item; };
static Say step(Works &w, Box &b, bool hot = true)
{
    int at = 0;
    return w.step(hot,[&] { for (at = 0; at < KINDS; ++at) if (b.in[at]) return at; return int(melt::NOTHING); },[&] { --b.in[at]; },
        [&](int item) { return b.out && b.item != item ? 0 : 64 - b.out; },[&](int item) { b.item = item; ++b.out; });
}
static void run(Works &w, Box &b, int steps) { while (steps-- > 0) step(w,b); }
static void alloys()
{
    // The same four as in the small one.
    int found = 0;
    for (const dish::Dish &d : dish::LIST) {
        if (d.station != dish::SMELTERY) continue;
        const Alloy *a = nullptr;
        for (const Alloy &q : ALLOYS) {
            char ingot[40];
            snprintf(ingot,sizeof ingot,"%s Ingot",nameOf(q.metal));
            if (!strcmp(ingot,d.name)) a = &q;
        }
        if (!a) continue;
        ++found;
        assert(d.makes == a->makes);
        for (const dish::Part &p : d.in) if (p.count) {
            bool same = false;
            for (const Part &q : a->in) same |= q.count == p.count && itemOf(q.kind) == p.item;
            assert(same);
        }
    }
    assert(found == ALLOY_COUNT);
    for (int k = 0; k < KINDS; ++k) if (valid(k)) assert(kindOf(itemOf(k)) == k);
    assert(kindOf(0) == melt::NOTHING && kindOf(1) == melt::NOTHING);
    for (const Alloy &a : ALLOYS) {
        Works w = {};
        Box b = {};
        for (const Part &q : a.in) if (q.count) b.in[int(q.kind)] = 4 * q.count;
        run(w,b,60);
        assert(w.pool.of(a.metal) == 4 * a.makes && w.pool.total() == 4 * a.makes && w.pool.main() == a.metal);
        for (const Part &q : a.in) {                            // all but one part: nothing mixes, and the hint names it
            if (!q.count) continue;
            w = {}; b = {};
            for (const Part &r : a.in) if (r.count) b.in[int(r.kind)] = &r == &q ? 0 : r.count;
            run(w,b,60);
            assert(!w.pool.of(a.metal));
            const Hint h = hint(w.pool);
            if (h.alloy != melt::NOTHING) assert(h.kind == q.kind && h.count == q.count && ALLOYS[h.alloy].metal == a.metal);
            else assert(!metal(q.kind) && a.metal != ROSE_GOLD && a.metal != MARS_STEEL);   // plain steel in the tank wants nothing
        }
    }
    // Every metal casts every shape, for its price.
    for (int k = 0; k < METALS; ++k) for (int shape = 0; shape < SHAPES; ++shape) {
        Works w = {};
        Box b = {};
        b.in[k] = 10;
        run(w,b,12);
        assert(w.pool.of(k) == 10 && w.order(k,shape,1));
        run(w,b,CAST_STEPS);
        assert(b.out == 1 && b.item == castItem(k,shape) && w.pool.of(k) == 10 - costOf(shape) && !w.cast.left);
    }
    assert(!Works().order(BLAZE,INGOT,1) && !Works().order(IRON,SHAPES,1));
    // Cold, a full slot and too little metal all wait and lose nothing.
    Works w = {};
    Box b = {};
    b.in[IRON] = 2;
    assert(step(w,b,false) == COLD && !w.pool.total());
    run(w,b,4);
    w.order(IRON,FIRST_SHAPE,1);
    assert(step(w,b) == WAITS && w.pool.of(IRON) == 2);
    b.in[IRON] = 1;
    run(w,b,1 + CAST_STEPS);
    assert(b.out == 1 && !w.pool.total());
    b.in[GOLD] = 3;
    w.order(GOLD,INGOT,2);
    run(w,b,30);
    assert(step(w,b) == NO_ROOM && w.pool.of(GOLD) == 3 && b.out == 1);
    b.out = 0;
    run(w,b,30);
    assert(b.out == 2 && w.pool.of(GOLD) == 1);
    // The same again is added, always stays always.
    w.order(GOLD,INGOT,2); w.order(GOLD,INGOT,3);
    assert(w.cast.left == 5 && w.order(GOLD,INGOT,ALWAYS) && w.order(GOLD,INGOT,1) && w.cast.left == ALWAYS);
    w.order(GOLD,FIRST_SHAPE,1);
    assert(w.cast.left == 1);
    // A full tank takes nothing more, an alloy that needs no room still works.
    w = {}; b = {};
    b.in[IRON] = 40;
    run(w,b,60);
    assert(w.pool.total() == CAPACITY && b.in[IRON] == 8 && step(w,b) == TANK_FULL);
    puts("PASS  Four alloys as in the small Smeltery, hints, 63 casts, and every reason to wait");
}
// Random use: at every moment what went in equals what is there, counted in the raw things an alloy is made of.
static void nothingLost()
{
    double worth[KINDS][KINDS] = {};
    for (int k = 0; k < KINDS; ++k) worth[k][k] = 1;
    for (const Alloy &a : ALLOYS) { worth[int(a.metal)][int(a.metal)] = 0; for (const Part &q : a.in) if (q.count) worth[int(a.metal)][int(q.kind)] += double(q.count) / a.makes; }
    srand(92);
    long steps = 0, cast = 0;
    for (int round = 0; round < 400; ++round) {
        Works w = {};
        Box b = {};
        double put[KINDS] = {}, gone[KINDS] = {};
        auto count = [&](double (&sum)[KINDS], int kind, double n) { for (int r = 0; r < KINDS; ++r) sum[r] += worth[kind][r] * n; };
        int before = 0;
        for (int i = 0; i < 300; ++i, ++steps) {
            int k = rand() % KINDS;
            if (valid(k) && rand() % 3 == 0) { const int n = 1 + rand() % 4; b.in[k] += n; count(put,k,n); }
            if (rand() % 9 == 0) w.order(rand() % METALS,rand() % SHAPES,rand() % 5 ? 1 + rand() % 3 : ALWAYS);
            const Order was = w.cast;
            step(w,b,rand() % 10 != 0);
            if (b.out > before) { count(gone,was.kind,costOf(was.shape)); ++cast; }
            if (rand() % 4 == 0) b.out = 0;
            before = b.out;
            Layer back[LAYERS];                                 // through the save and back
            for (int l = 0; l < LAYERS; ++l) { const int n = pack(w.pool.layer[l]); assert(n >= 0 && n < 32000); back[l] = unpack(n); }
            assert(!memcmp(back,w.pool.layer,sizeof back) || !w.pool.total());
            assert(w.pool.total() <= CAPACITY);
            bool gap = false;
            for (const Layer &l : w.pool.layer) { assert(!(gap && l.count)); gap |= !l.count; }
            double now[KINDS] = {};
            for (int j = 0; j < KINDS; ++j) if (valid(j)) count(now,j,b.in[j] + w.pool.of(j));
            for (int r = 0; r < KINDS; ++r) assert(put[r] - gone[r] - now[r] < 1e-6 && now[r] + gone[r] - put[r] < 1e-6);
        }
    }
    for (int bad : {-1,1,33 * 9,33 * 15 + 5,33 * 40 + 1,1 << 30}) { const Layer l = unpack(bad); assert(!l.count || (valid(l.kind) && l.count <= CAPACITY)); }
    printf("PASS  %ld random steps with %ld casts, not one ingot lost or made up\n",steps,cast);
}
int main() { shape(); alloys(); nothingLost(); }
