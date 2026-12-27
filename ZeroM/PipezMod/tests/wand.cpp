// Host tests for the Builder's Wand rules. Blocks are conserved across the
// world, the bag, storage and the ground after every use and every undo.
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <set>
#include <tuple>
#include "../src/builder_wand.h"
using namespace wand;

namespace {
enum { STONE = 1 << 4, BRICK = 98 << 4, WATER = 9 << 4, LAVA = 11 << 4, GRASS = 31 << 4 | 1 };
struct Less { bool operator()(const Pos &a, const Pos &b) const { return std::tie(a.x,a.y,a.z) < std::tie(b.x,b.y,b.z); } };
struct World {
    std::map<Pos,int,Less> cells;
    std::set<Pos,Less> blocked, stuck;   // someone stands there; the game ignores the change
    int edge = 1000;
    int code(Pos p)
    {
        if (p.y < 0 || p.y > 255 || abs(p.x) > edge || abs(p.z) > edge) return -1;
        auto it = cells.find(p);
        return it == cells.end() ? 0 : it->second;
    }
    bool allowed(Pos p) { return !blocked.count(p); }
    void set(Pos p, int c)
    {
        assert(code(p) >= 0);
        if (stuck.count(p)) return;
        if (c) cells[p] = c; else cells.erase(p);
    }
    int total(int c) const { int n = 0; for (auto &e : cells) n += e.second == c; return n; }
};
struct Supply {
    int bag = 0, stock = 0, room = 1 << 20, ground = 0, fetches = 0;
    bool linked = true, jam = false;
    int carried() { return bag; }
    bool spend() { if (jam || !bag) return false; --bag; return true; }
    int fetch(int n) { ++fetches; if (!linked) return 0; n = n < stock ? n : stock; stock -= n; return n; }
    int store(int n) { if (!linked) return 0; n = n < room ? n : room; stock += n; room -= n; return n; }
    void give(int n) { assert(n > 0); ground += n; }
    int total() const { return bag + stock + ground; }
};

static void floors()
{
    World w; Supply s; Plan plan; Record last = {};
    for (int x = 0; x < 5; ++x) for (int z = 0; z < 5; ++z) w.set({x,10,z},STONE);
    for (int face = 0; face < 6; ++face) {
        survey(w,{2,10,2},face,true,plan);
        // The middle has neighbours on all four sides, so only up and down are open.
        assert(plan.count == (face < 2 ? 25 : 0));
    }
    survey(w,{4,10,2},5,true,plan);
    assert(plan.count == 5 && plan.at[0] == (Pos{5,10,2}));
    survey(w,{2,10,2},1,true,plan);
    assert(plan.at[0] == (Pos{2,11,2}));
    int far = 0;
    for (int i = 0; i < plan.count; ++i) {   // nearest first
        int d = abs(plan.at[i].x-2) + abs(plan.at[i].z-2);
        assert(d >= far && plan.at[i].y == 11);
        far = d;
    }
    // Bag first, then storage, then stop when both are empty.
    s.bag = 3; s.stock = 4;
    assert(build(w,s,plan,STONE,false,last) == 7 && !s.total() && last.stored == 4 && w.total(STONE) == 32);
    assert(undo(w,s,last) == 7 && s.stock == 4 && s.ground == 3 && w.total(STONE) == 25 && !last.count);
    assert(undo(w,s,last) == 0);
    s = Supply(); s.bag = 64;
    assert(build(w,s,plan,STONE,false,last) == 25 && s.bag == 39 && !s.fetches);
    undo(w,s,last);
    // One cell is blocked: the bag still empties first, storage gives only the rest.
    s = Supply(); s.bag = 3; s.stock = 40;
    w.blocked.insert({2,11,2});
    assert(build(w,s,plan,STONE,false,last) == 24 && !s.bag && s.stock == 19 && last.stored == 21 && !s.ground);
    assert(undo(w,s,last) == 24 && s.stock == 40 && s.ground == 3);
    w.blocked.clear();
    s = Supply(); s.bag = 64;
    build(w,s,plan,STONE,false,last);
    // Mined and replaced cells: only blocks that are still there come back.
    w.set({2,11,2},0); w.set({0,11,0},BRICK);
    assert(undo(w,s,last) == 23 && s.ground == 23 && w.code({0,11,0}) == BRICK);
    puts("PASS  faces, nearest first, bag before storage, undo returns only blocks that still stand");
}

static void stoneWand()
{
    // At the centre of any face, a square, even with a bigger wall behind it.
    for (int face=0; face<6; ++face) for (int carried=0; carried<=12; ++carried) {
        World w; Supply s; Plan p; Record last = {};
        Pos centre = {0,20,0};
        int a = (face + 2) % 6, b = (face + 4) % 6;
        for (int u=-4; u<=4; ++u) for (int v=-4; v<=4; ++v)
            w.set(step(step(centre,a,u),b,v),BRICK);
        survey(w,centre,face,true,p,true);
        assert(p.count==9 && p.at[0]==step(centre,face));
        s.bag=carried; s.stock=64;
        int n = build(w,s,p,BRICK,false,last,false);
        assert(n==(carried>9 ? 9 : carried) && s.stock==64 && !s.fetches && s.bag==carried-n);
        assert(w.total(BRICK)==81+n && last.stored==0);
        for (int i=0; i<n; ++i) {
            Pos q = step(centre,face);
            assert(abs(p.at[i].x-q.x)<=1 && abs(p.at[i].y-q.y)<=1 && abs(p.at[i].z-q.z)<=1);
        }
        assert(undo(w,s,last)==n && s.bag+s.ground==carried && s.stock==64 && w.total(BRICK)==81);
    }

    World w; Supply s; Plan p; Record last = {};
    for(int u=-1; u<=1; ++u) for(int v=-1; v<=1; ++v) w.set({u,10,v},BRICK);
    s.bag=18;
    for(int y=10; y<12; ++y) {
        survey(w,{0,y,0},1,true,p,true);
        assert(build(w,s,p,BRICK,false,last,false)==9);
    }
    assert(!s.bag && w.total(BRICK)==27);
    for (auto &entry : w.cells) entry.second = STONE; // transformed into a machine
    assert(!undo(w,s,last) && s.total()==0 && w.total(STONE)==27);
    puts("PASS  Stone Wand, 78 face and supply combinations, 3x3 layers, bag only, no refund of a formed oven");
}

static void limits()
{
    World w; Supply s; Plan plan; Record last = {};
    for (int x = -40; x <= 40; ++x) for (int z = -40; z <= 40; ++z) w.set({x,255,z},STONE);
    survey(w,{0,255,0},1,true,plan);
    assert(!plan.count);                                  // the top of the world
    survey(w,{0,255,0},0,true,plan);
    assert(plan.count == LIMIT);
    for (int x = -40; x <= 40; ++x) w.set({x,20,0},STONE);
    survey(w,{0,20,0},1,true,plan);
    assert(plan.count == 2*REACH + 1);
    w.edge = 3;                                           // unloaded chunks are never touched
    survey(w,{0,20,0},1,true,plan);
    assert(plan.count == 7);
    w.edge = 1000;
    survey(w,{0,21,0},1,true,plan); assert(!plan.count);  // air
    survey(w,{0,20,0},6,true,plan); assert(!plan.count);
    survey(w,{0,20,0},-1,true,plan); assert(!plan.count);

    // Fluids give way to whole blocks only and come back with an undo.
    World lake;
    for (int x = 0; x < 4; ++x) lake.set({x,5,0},STONE);
    lake.set({0,6,0},WATER); lake.set({1,6,0},LAVA); lake.set({2,6,0},GRASS); lake.set({3,6,0},BRICK);
    survey(lake,{0,5,0},1,false,plan); assert(!plan.count);
    survey(lake,{0,5,0},1,true,plan); assert(plan.count == 3);
    s.bag = 10;
    assert(build(lake,s,plan,STONE,false,last) == 3 && s.bag == 7);
    assert(undo(lake,s,last) == 3 && lake.code({0,6,0}) == WATER && lake.code({1,6,0}) == LAVA && lake.code({2,6,0}) == GRASS);

    // Creative pays nothing and an undo in Survival gives nothing.
    s = Supply();
    survey(lake,{0,5,0},1,true,plan);
    assert(build(lake,s,plan,STONE,true,last) == 3 && !s.fetches && undo(lake,s,last) == 3 && !s.total());
    // Someone in the way, a cell the game refuses and a bag that jams.
    s.stock = 9;
    lake.blocked.insert({0,6,0}); lake.stuck.insert({1,6,0});
    assert(open(lake,plan) == 2);
    assert(build(lake,s,plan,STONE,false,last) == 1 && s.stock == 8 && !s.ground);
    undo(lake,s,last);
    s = Supply(); s.bag = 9; s.jam = true;
    lake.blocked.clear(); lake.stuck.clear();
    assert(build(lake,s,plan,STONE,false,last) == 0 && s.bag == 9 && lake.total(STONE) == 4);
    puts("PASS  64 blocks, 24 reach, world height, unloaded chunks, fluids, Creative, refusals and a failed payment");
}

static void randomPlay()
{
    std::mt19937 r(1748);
    int built = 0, undone = 0, uses = 0;
    const int codes[] = {STONE,BRICK};
    for (int round = 0; round < 400; ++round) {
        World w; Supply s[2]; Record last = {}; Plan plan;
        w.edge = 6 + r() % 8;
        for (int i = 0; i < 260; ++i) {
            Pos p = {int(r()%13)-6,int(r()%7)+4,int(r()%13)-6};
            int c = r() % 12;
            if (w.code(p) >= 0) w.set(p,c < 7 ? STONE : c < 10 ? BRICK : c == 10 ? WATER : GRASS);
        }
        for (auto &k : s) k.bag = r()%40, k.stock = r()%60, k.linked = r()%4 != 0, k.room = r()%50;
        int sum[2] = {w.total(STONE)+s[0].total(),w.total(BRICK)+s[1].total()};
        for (int step = 0; step < 50; ++step) {
            for (int i = 0; i < 3; ++i) {
                Pos p = {int(r()%13)-6,int(r()%8)+4,int(r()%13)-6};
                if (r()&1) w.blocked.insert(p); else w.blocked.erase(p);
                if (!(r()%3)) w.stuck.insert(p); else w.stuck.erase(p);
            }
            if (r() % 3) {
                Pos p = {int(r()%13)-6,int(r()%7)+4,int(r()%13)-6};
                int c = w.code(p);
                if (c != STONE && c != BRICK) continue;
                survey(w,p,r()%6,r()&1,plan);
                std::set<Pos,Less> once(plan.at,plan.at+plan.count);
                assert((int)once.size() == plan.count && plan.count <= LIMIT);
                built += build(w,s[c == BRICK],plan,c,false,last);
                ++uses;
            } else if (last.count) {
                undone += undo(w,s[last.code == BRICK],last);
            }
            // Mining one block into the bag keeps the sum as well.
            Pos p = {int(r()%13)-6,int(r()%8)+4,int(r()%13)-6};
            int c = w.code(p);
            if ((c == STONE || c == BRICK) && !w.stuck.count(p)) { w.set(p,0); ++s[c == BRICK].bag; }
            for (int k = 0; k < 2; ++k) assert(w.total(codes[k]) + s[k].total() == sum[k]);
        }
    }
    printf("PASS  %d uses, %d blocks placed and %d taken back, every block counted each time\n",uses,built,undone);
}
static void presses()
{
    Press p = {};
    uint32_t now = 1000;
    assert(p.fresh(1 << 1 | 1,now));                                   // pressed
    for (int gap : {4,5,5,36,5,200}) assert(!p.fresh(1 << 1 | 1,now += gap));   // held, with lag
    assert(!p.fresh(1 << 1,now += 4));                                 // the last repeat arrives after release
    assert(p.fresh(2 << 1 | 1,now += 2));                              // quick taps all count
    assert(p.fresh(3 << 1,now += 2));                                  // released before the server saw it
    // No trigger service: only a pause starts a new use.
    Press q = {};
    now = 5000;
    assert(q.fresh(0,now) && !q.fresh(0,now += 5) && !q.fresh(0,now += 5) && q.fresh(0,now += 10));
    puts("PASS  one layer per press through held buttons, lag, quick taps and a missing service");
}
}
int main() { presses(); floors(); stoneWand(); limits(); randomPlay(); }
