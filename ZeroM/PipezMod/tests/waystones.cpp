#include "../../common/include/workshop_ids.h"
// Host tests for the production Waystone rules, block halves, list and travel.
// Only the game's world and player calls are simulated.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>
#include "../../common/include/pipez_geometry.h"
#include "../../common/include/waystones.h"

namespace {
enum { PIPE_ID = ZM_BLOCK_PIPEZ, V_WAYTOP = 14, V_WAYSTONE = 15, STONE = 1 << 4, LOWER = PIPE_ID << 4 | 15, UPPER = PIPE_ID << 4 | 14 };
enum { ENTITY_X = 0x118, SLOT_STATE_GET_BLOCK = 46, CLAY_VTABLE_START = 1 };
struct BlockPos { int x, y, z; };
struct SharedPtr { void *ptr, *ctrl; uint32_t pad[2]; };
typedef void (*EntryFunction)(void *);
struct Entry { char *name; EntryFunction func; void *funcArg; bool enabled, isModEntry; };
struct Tab { char *name; Entry *entries; int entry_count, current_selected_entry; };
typedef void (*OpenPage)(Tab *);

// ---- the world ----
using At = std::tuple<int,int,int>;
struct World { int dim; std::map<At,int> blocks; std::set<std::pair<int,int>> unloaded; waystone::Table table; } over{0,{},{},{}}, nether{-1,{},{},{}};
struct State { int pad[2], code; };
static std::map<int,State> states;
static std::vector<At> ticks;
static std::vector<std::pair<int,int>> drops;   // item data, count
static std::vector<std::string> chat;
static std::deque<std::pair<EntryFunction,void *>> serverQueue, mainQueue;
static Tab *shown;
static int blockWrites;
static union { char bytes[0x200]; double align; } player;
static bool alive, riding, service;

static void *stateById(int id, int data) { State &s = states[id << 4 | data]; s.code = id << 4 | data; return &s; }
static int codeAt(void *l, int x, int y, int z)
{
    auto &w = *static_cast<World *>(l);
    auto it = w.blocks.find(At{x,y,z});
    return it == w.blocks.end() ? 0 : it->second;
}
static void *stateAt(void *l, int x, int y, int z)
{
    if (y < 0 || y > 255) return nullptr;
    assert(!static_cast<World *>(l)->unloaded.count({x >> 4, z >> 4}));   // never read an unloaded chunk
    int c = codeAt(l,x,y,z);
    return stateById(c >> 4,c & 15);
}
static int blockIdAt(void *l, int x, int y, int z) { return codeAt(l,x,y,z) >> 4; }
static int ourDataAt(void *l, int x, int y, int z)
{
    void *s = stateAt(l,x,y,z);
    int c = s ? static_cast<State *>(s)->code : 0;
    return c >> 4 == PIPE_ID ? c & 15 : -1;
}
// The level pointer sits at 0xFC on the Vita. Host pointers are 8 bytes wide.
template<class T> static T &field(void *p, unsigned off) { off = off == 0xFC ? 0x100 : off; return *reinterpret_cast<T *>(static_cast<char *>(p) + off); }
static void tell(void *p, const char *s) { assert(p == &player && std::strlen(s) < 160); chat.push_back(s); }
static int loadAround(void *l, int x, int z, int r)
{
    int n = 0;
    for (int a = -r; a <= r; ++a)
        for (int b = -r; b <= r; ++b) n += static_cast<World *>(l)->unloaded.erase({(x >> 4) + a,(z >> 4) + b});
    return n;
}
static waystone::Table *tableOf(void *l, int *dim)
{
    *dim = static_cast<World *>(l)->dim;
    return &over.table;   // one table per world, all dimensions
}
static void panel(Tab *t) { shown = t; }
struct Loader {
    int apiVersion = 9;
    void *Server = &player;
    void *getService(const char *n)
    {
        if (!std::strcmp(n,"zerom.panel.v1")) return reinterpret_cast<void *>(panel);
        assert(!std::strcmp(n,WAYSTONE_SERVICE));
        return service ? reinterpret_cast<void *>(tableOf) : nullptr;
    }
    int runOnServerTick(EntryFunction f, void *a) { serverQueue.push_back({f,a}); return 0; }
    int runOnMainThread(EntryFunction f, void *a) { mainQueue.push_back({f,a}); return 0; }
} loader, *zm = &loader;
static void drain()
{
    while (!serverQueue.empty() || !mainQueue.empty()) {
        auto &q = serverQueue.empty() ? mainQueue : serverQueue;
        auto job = q.front();
        q.pop_front();
        job.first(job.second);
    }
}

// ---- native calls ----
static void *vt[256];
static bool isAlive(void *) { return alive; }
static bool isPassenger(void *) { return riding; }
static void teleport(void *p, double x, double y, double z)
{
    assert(p == &player);
    double *at = reinterpret_cast<double *>(player.bytes + ENTITY_X);
    at[0] = x, at[1] = y, at[2] = z;
}
static void *blockOf(void *s) { return s; }
static bool solid(void *, void *s) { int id = static_cast<State *>(s)->code >> 4; return id && id != PIPE_ID && !waystone::passable(id << 4) && id != 20 && id != 8; }
static int dropAux(void *, void *s) { return static_cast<State *>(s)->code & 15; }
static void silk(SharedPtr *out, void *, void *s) { out->ptr = s; }
template<class F> static F vslot(void *, int slot)
{
    void *f = slot == 88 ? (void *)isAlive : slot == 125 ? (void *)isPassenger : slot == 193 ? (void *)teleport :
              slot == SLOT_STATE_GET_BLOCK ? (void *)blockOf : slot == 56 ? (void *)solid : nullptr;
    assert(f);
    return reinterpret_cast<F>(f);
}
static void *gameText(uint32_t) { return vt; }
static bool destroyBlock(void *l, const BlockPos *p, bool drop);
template<class F> static F gameFn(uint32_t a) { assert(a == 0x8126971C); return reinterpret_cast<F>(destroyBlock); }
#define sceClibSnprintf snprintf
static void logLine(const char *, ...) {}
#define LOG(...) logLine(__VA_ARGS__)
#include "../src/waystones.inc"

// As the chunk does it: store, then tell the old block, then the new one.
static void place(void *l, int x, int y, int z, void *state)
{
    ++blockWrites;
    auto &w = *static_cast<World *>(l);
    int old = codeAt(l,x,y,z), now = static_cast<State *>(state)->code;
    if (now) w.blocks[At{x,y,z}] = now;
    else w.blocks.erase(At{x,y,z});
    if (old >> 4 == PIPE_ID && now >> 4 != PIPE_ID) wayRemoved(l,{x,y,z},old & 15);
    if (now >> 4 == PIPE_ID) ticks.push_back(At{x,y,z});
}
static bool destroyBlock(void *l, const BlockPos *p, bool drop)
{
    void *s = stateAt(l,p->x,p->y,p->z);
    if (drop) drops.push_back({wayDropAux(s,s),1});
    place(l,p->x,p->y,p->z,stateById(0,0));
    return true;
}
static void settle(void *l)
{
    while (!ticks.empty()) {
        auto t = ticks.back();
        ticks.pop_back();
        BlockPos p = {std::get<0>(t),std::get<1>(t),std::get<2>(t)};
        int data = ourDataAt(l,p.x,p.y,p.z);
        if (data >= 14) waySettle(l,p,data);
    }
}
static void put(World &w, int x, int y, int z, int code) { place(&w,x,y,z,stateById(code >> 4,code & 15)); settle(&w); }
static void reset()
{
    vt[2 + 74] = (void *)dropAux;
    vt[2 + 103] = (void *)silk;
    for (World *w : {&over,&nether}) { w->blocks.clear(); w->unloaded.clear(); w->table = {}; }
    ticks.clear(); drops.clear(); chat.clear(); serverQueue.clear(); mainQueue.clear();
    shown = nullptr;
    alive = service = true;
    riding = false;
    std::memset(&player,0,sizeof player);
    field<void *>(&player,0xFC) = &over;
    teleport(&player,0.5,64,1.5);
}
static void base(World &w, int x, int z)
{
    for (int a = -2; a <= 2; ++a)
        for (int b = -2; b <= 2; ++b) w.blocks[At{x+a,63,z+b}] = STONE;
    put(w,x,64,z,LOWER);
}
static double px(int i) { return reinterpret_cast<double *>(player.bytes + ENTITY_X)[i]; }

// ---- rules ----
static void names()
{
    waystone::Table t = {};
    for (int i = 0; i < waystone::LIMIT; ++i) assert(t.add(0,i,64,0) == i && t.stones[i].name == i << 8);
    assert(t.add(0,99,64,0) == -1 && t.add(0,3,64,0) == 3 && t.count == waystone::LIMIT);
    assert(t.remove(0,5,64,0) && !t.remove(0,5,64,0) && t.add(-1,5,64,0) >= 0);
    for (int step : {1,-1}) for (int k = 0; k < 2000; ++k) {
        t.rename((k * 7) % t.count,step);
        std::set<int> seen;
        for (int i = 0; i < t.count; ++i) assert(waystone::validName(t.stones[i].name) && seen.insert(t.stones[i].name).second);
    }
    char s[48];
    for (int w = 0; w < waystone::WORDS; ++w) {
        wayName(s,sizeof s,w | 31 << 8);
        assert(std::strlen(s) <= 16);
    }
    wayName(s,sizeof s,2);       assert(!std::strcmp(s,"Mine"));
    wayName(s,sizeof s,2 | 256); assert(!std::strcmp(s,"Mine 2"));
    puts("PASS  32 waystones, unique names through 4,000 renames, full table and re-adding");
}
static void saves()
{
    waystone::Table t = {}, u = {};
    for (int i = 0; i < waystone::LIMIT; ++i) t.add(i % 3 - 1,i * 97 - 1500,i * 8,-i), t.rename(i,i);
    int d[waystone::SAVE_MAX];
    unsigned n = t.save(d);
    assert(n == waystone::SAVE_MAX);
    u.load(d,n);
    assert(u.count == t.count && !std::memcmp(t.stones,u.stones,sizeof t.stones));
    for (unsigned k = 0; k <= n; ++k) { u.load(d,k); assert(u.count == ((k && (k-1) % 6 == 0) ? int((k-1)/6) : 0)); }
    u.load(nullptr,7); assert(!u.count);
    d[0] = 2; u.load(d,n); assert(!u.count);
    d[0] = 1;
    d[1] = 9; d[7+2] = 999; d[13+4] = 250; d[19+4] = d[25+4]; d[31+4] = -5;   // dim, height, word, twin name, sign
    u.load(d,n);
    assert(u.count == t.count - 2);
    std::set<int> seen;
    for (int i = 0; i < u.count; ++i) assert(waystone::validName(u.stones[i].name) && seen.insert(u.stones[i].name).second);
    uint32_t r = 1;
    for (int round = 0; round < 20000; ++round) {
        for (int &v : d) { r = r * 1664525u + 1013904223u; v = r % 7 ? int(r >> 8) % 300 - 20 : int(r); }
        d[0] = 1;
        u.load(d,n);
        assert(u.count >= 0 && u.count <= waystone::LIMIT);
    }
    puts("PASS  save round trip, every truncation, another version, damaged fields and 20,000 random records");
}
static void directions()
{
    using waystone::heading;
    using waystone::distance;
    struct { int x, z; const char *s; } rows[] = {{0,-9,"N"},{9,-9,"NE"},{9,0,"E"},{9,9,"SE"},{0,9,"S"},{-9,9,"SW"},
        {-9,0,"W"},{-9,-9,"NW"},{0,0,""},{100,30,"E"},{100,50,"SE"},{-30,-100,"N"}};
    for (auto &r : rows) assert(!std::strcmp(heading(r.x,r.z),r.s));
    assert(distance(3,4) == 5 && distance(-300,400) == 500 && distance(0,0) == 0 && distance(1,1) == 1);
    assert(distance(60000000,0) == 60000000 && distance(INT32_MIN,0) > 0);
    waystone::Table t = {};
    t.add(0,0,64,0); t.add(0,500,64,0); t.add(-1,1,64,1); t.add(0,-20,64,0); t.add(0,900,64,0); t.add(1,2,64,2);
    t.stones[4].name = waystone::HOME;
    waystone::Stone out[waystone::LIMIT];
    assert(waystone::listFrom(t,0,out) == 5);
    assert(out[0].x == 900 && out[1].x == -20 && out[2].x == 500 && out[3].dim == 1 && out[4].dim == -1);
    assert(waystone::listFrom(t,-1,out) == 0 && waystone::listFrom(t,6,out) == 0);
    puts("PASS  distance, eight directions, Home first, nearest next, other dimensions last");
}

// ---- the two halves ----
static void halves()
{
    reset();
    base(over,0,0);
    assert(codeAt(&over,0,65,0) == UPPER && over.table.count == 1 && drops.empty());
    // Mining: the game removes the block, then drops by the state it had.
    for (int y : {64,65}) {
        void *broken = stateAt(&over,0,y,0);
        put(over,0,y,0,0);
        drops.push_back({wayDropAux(broken,broken),1});
        assert(!codeAt(&over,0,64,0) && !codeAt(&over,0,65,0) && !over.table.count);
        assert(drops.size() == 1 && drops[0].first == 15);
        SharedPtr item = {};
        waySilkItem(&item,broken,broken);
        assert(static_cast<State *>(item.ptr)->code == LOWER);
        drops.clear();
        base(over,0,0);
    }
    // No headroom: it comes back as one item and is never listed.
    for (int ceiling : {int(STONE), 8 << 4, int(LOWER)}) {
        reset();
        over.blocks[At{0,65,0}] = ceiling;
        put(over,0,64,0,LOWER);
        assert(!codeAt(&over,0,64,0) && codeAt(&over,0,65,0) == ceiling && !over.table.count);
        assert(drops.size() == 1 && drops[0].first == 15 && chat.size() == 1);
    }
    reset();
    put(over,0,255,0,LOWER);
    assert(!codeAt(&over,0,255,0) && drops.size() == 1);
    reset();
    over.blocks[At{0,65,0}] = 31 << 4 | 1;   // tall grass gives way
    put(over,0,64,0,LOWER);
    assert(codeAt(&over,0,65,0) == UPPER);
    // A stray top half leaves nothing behind.
    reset();
    put(over,0,70,0,UPPER);
    assert(!codeAt(&over,0,70,0) && drops.empty());
    // A blast hits both blocks, reading each one fresh.
    reset();
    base(over,0,0);
    for (int y : {65,64}) {
        BlockPos p = {0,y,0};
        if (ourDataAt(&over,0,y,0) >= 0) destroyBlock(&over,&p,true);
    }
    assert(drops.size() == 1 && !over.table.count);
    // A stack of two: breaking the lower one leaves the upper one whole.
    reset();
    base(over,0,0);
    put(over,0,66,0,LOWER);
    assert(over.table.count == 2);
    put(over,0,65,0,0);
    assert(!codeAt(&over,0,64,0) && codeAt(&over,0,66,0) == LOWER && codeAt(&over,0,67,0) == UPPER && over.table.count == 1);
    puts("PASS  two halves, one item from mining, silk touch, blasts, blocked headroom, the height limit and stacks");
}

// ---- list and travel ----
static void open(int x, int z) { shown = nullptr; wayOpen(&over,{x,64,z},&player); drain(); }
static void press(int row) { shown->entries[row].func(shown->entries[row].funcArg); drain(); }
static void travel()
{
    reset();
    base(over,0,0);
    open(0,0);
    assert(shown && shown->entry_count == 3 && !shown->entries[2].func && !std::strcmp(shown->name,"Waystone   /   Waystone"));
    base(over,600,-800);
    base(nether,40,0);
    assert(over.table.count == 3);
    open(0,0);
    // Each row starts with the picture of its name. The last part is for the radar: blocks east and south.
    char mark[8];
    pagePicture(mark,PICTURE_PLACES,0,0);
    assert(shown->entry_count == 4 && shown->entries[0].name == std::string(mark) + "Waystone 2\t1000 m  NE\t600 -800");
    assert(shown->entries[1].name == std::string(mark) + "Waystone 3\tNether");
    // The two rename rows show the names they lead to, also after a change.
    auto offers = [&](int row, int word) {
        pagePicture(mark,PICTURE_PLACES + word,0,0);
        return shown->entries[row].name == std::string("Rename to\t") + mark + waystone::NAMES[word];
    };
    assert(offers(2,waystone::HOME) && offers(3,waystone::WORDS - 1));
    press(2);
    assert(shown && !std::strcmp(shown->name,"Waystone   /   Home") && over.table.stones[0].name == waystone::HOME);
    assert(offers(2,waystone::HOME + 1));
    press(3);
    assert(!std::strcmp(shown->name,"Waystone   /   Waystone"));
    // Another dimension only explains itself.
    press(1);
    assert(!shown && chat.size() == 1 && px(0) == 0.5);
    // Travel to a chunk that is not loaded.
    open(0,0);
    for (int a = -1; a <= 1; ++a) for (int b = -1; b <= 1; ++b) over.unloaded.insert({(600 >> 4) + a,(-800 >> 4) + b});
    int writes = blockWrites;
    press(0);
    assert(!shown && px(0) == 600.5 && px(1) == 64 && px(2) == -798.5 && blockWrites == writes && over.unloaded.empty());
    // Too far from the pillar, riding, dead: nothing moves.
    open(0,0);
    chat.clear();
    press(0);
    assert(px(0) == 600.5 && chat.size() == 1);
    teleport(&player,1.5,64,0.5);
    riding = true; open(0,0); press(0); assert(px(0) == 1.5 && chat.size() == 2);
    riding = false; alive = false; open(0,0); press(0); assert(px(0) == 1.5);
    alive = true;
    // Walled in completely: refused, nothing carved.
    for (int a = -1; a <= 1; ++a) for (int b = -1; b <= 1; ++b) for (int y = 63; y <= 67; ++y)
        if (a || b || y > 65) over.blocks[At{600+a,y,-800+b}] = STONE;
    writes = blockWrites;
    open(0,0); press(0);
    assert(px(0) == 1.5 && chat.back() == "No room to stand at that waystone." && blockWrites == writes);
    over.blocks.erase(At{600,66,-800}); over.blocks.erase(At{600,67,-800});
    open(0,0); press(0);
    assert(px(0) == 600.5 && px(1) == 66);   // on the tip
    // Replaced behind the game's back: the list repairs itself.
    teleport(&player,1.5,64,0.5);
    open(0,0);
    over.blocks[At{600,64,-800}] = STONE;
    press(0);
    assert(px(0) == 1.5 && over.table.count == 2);
    // Lost table, as after an older build: using the stone lists it again.
    over.table = {};
    open(0,0);
    assert(over.table.count == 1 && shown);
    // Full list, a guest and mismatched files refuse politely.
    over.table = {};
    for (int i = 0; i < waystone::LIMIT; ++i) over.table.add(1,i,9,9);
    chat.clear(); open(0,0); assert(!shown && chat.size() == 1);
    over.table = {};
    service = false; open(0,0); assert(!shown && chat.size() == 2);
    puts("PASS  list, rename, travel to unloaded chunks, refusals, walled-in exits and self-repair");
}
static void landings()
{
    waystone::Stone s = {0,0,64,0,0,0};
    int checked = 0;
    uint32_t r = 7;
    for (int round = 0; round < 50000; ++round) {
        std::map<At,int> w;
        for (int x = -1; x <= 1; ++x) for (int z = -1; z <= 1; ++z) for (int y = 62; y <= 68; ++y) {
            r = r * 1664525u + 1013904223u;
            static const int kinds[] = {0,0,STONE,STONE,10 << 4,51 << 4,81 << 4,31 << 4};
            w[At{x,y,z}] = !x && !z && y >= 64 && y <= 65 ? (y == 64 ? LOWER : UPPER) : kinds[r >> 20 & 7];
        }
        auto code = [&](int x, int y, int z) { return w.at(At{x,y,z}); };
        auto firm = [&](int x, int y, int z) { return code(x,y,z) == STONE; };
        waystone::Spot p;
        if (!waystone::landing(s,code,firm,p)) continue;
        ++checked;
        assert(waystone::passable(code(p.x,p.y,p.z)) && waystone::passable(code(p.x,p.y+1,p.z)));
        assert(firm(p.x,p.y-1,p.z) || (!p.x && !p.z && p.y == 66));
    }
    assert(checked > 20000);
    printf("PASS  %d random arrivals, never inside a block, lava, fire or cactus\n",checked);
}
static void shape()
{
    for (bool top : {false,true}) {
        std::vector<pipez::Bounds> boxes;
        pipez::pillar(top,[&](const pipez::Bounds &b) { boxes.push_back(b); });
        assert(boxes.size() == (top ? 6u : 1u));
        float y = 0, in = .1f;
        for (auto &b : boxes) {
            assert(b.v[2] == y && b.v[3] > y && b.v[0] >= in && b.v[0] < b.v[1]);
            assert(b.v[0] == b.v[4] && b.v[1] == b.v[5] && b.v[0] + b.v[1] > .999f && b.v[0] + b.v[1] < 1.001f);
            y = b.v[3]; in = b.v[0];
        }
        assert(y == 1.f);
        if (top) assert(boxes[0].v[3] == .6875f && boxes.back().v[1] - boxes.back().v[0] < .12f);
    }
    puts("PASS  80 percent pillar, two blocks tall, pyramid over the last five sixteenths");
}
} // namespace

int main()
{
    names(); saves(); directions(); halves(); travel(); landings(); shape();
}
