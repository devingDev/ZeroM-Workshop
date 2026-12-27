// The production sorter against simulated containers with real reference
// counts. Nothing may be lost, copied, merged across tags or left referenced.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <tuple>
#include <vector>
#include "../src/sorting.h"

template<class T> static T &at(void *p, unsigned off) { return *reinterpret_cast<T *>(static_cast<char *>(p) + off); }
// The game's offsets are for 32-bit pointers. Keep native structures here and
// translate the few fields the sorter reads.
struct Type { void **vt; int id, limit; };
struct Stack { int count, aux; Type *item; void *tag; };
struct Counter { void **vt; int uses, weak; Stack *owned; };
struct Shared { void *ptr, *ctrl; uint32_t pad[2]; };
static int alive;
static Shared empties;

struct Box {
    void **vt;
    std::vector<Shared> slots;
    int refuse, writes, changes;
};
static struct Player { bool living, spectator; void *menu; Box *bag; bool isAlive() { return living; } bool isSpectator() { return spectator; } } player;
typedef Player ServerPlayer;
struct Menu { void *vt; Box *chest; } menu;
static uintptr_t textWords[64];

typedef void (*ZeroMTask)(void *);
static ZeroMTask task;
static void *taskArg, *service;
static int queued(ZeroMTask t, void *a) { task = t; taskArg = a; return 0; }
static int publish(const char *name, void *api) { assert(!strcmp(name,"extras.sort.v1")); service = api; return 0; }
static void *openBag;   // the container of an open Backpack
static bool sortable(void *container) { return container == openBag; }
static void *lookup(const char *name) { assert(!strcmp(name,"pipez.bag.v1")); return reinterpret_cast<void *>(sortable); }
static struct { uint32_t apiVersion; uintptr_t gameTextBase; void *Server;
    int (*runOnServerTick)(ZeroMTask,void *); int (*registerService)(const char *,void *); void *(*getService)(const char *); }
    loader = {9,uintptr_t(textWords),&player,queued,publish,lookup}, *zm = &loader;

namespace zitems {
static const uint32_t IDA_TEXT = 0, IDA_DATA = sizeof textWords;
static int itemIdOf(void *item) { return static_cast<Type *>(item)->id; }
static uintptr_t shulker;
static void *gameText(uint32_t a) { return a == 0x81D53388 ? &shulker : textWords; }
template<class T> struct Field { static T &get(void *p, uint32_t off); };
template<> struct Field<int> { static int &get(void *p, uint32_t off) {
    assert(off == 8 || off == 0x1C);
    return off == 8 ? static_cast<Stack *>(p)->count : static_cast<Stack *>(p)->aux; } };
template<> struct Field<void *> { static void *&get(void *p, uint32_t off) {
    switch (off) {
    case 0: return menu.vt;
    case 0x10: return reinterpret_cast<void *&>(static_cast<Stack *>(p)->item);
    case 0x14: return static_cast<Stack *>(p)->tag;
    case 0x628: return player.menu;
    case 0x60C: return reinterpret_cast<void *&>(player.bag);
    default: assert(off == 0xD4); return reinterpret_cast<void *&>(menu.chest);
    } } };
template<class T> static T &field(void *p, uint32_t off) { return Field<T>::get(p,off); }
}
enum { F_SORT };
static bool enabled = true, solo = true;
namespace keepInventory { static bool soloHost(ServerPlayer *p, bool retiring) { assert(p == &player && !retiring); return solo; } }
static bool featureEnabled(int) { return enabled; }
static bool undone;
static int lastChanged;
static void report(const char *, const char *, int changed, const char *note) { lastChanged = changed; undone = *note != 0; }
#define LOG report
#include "../src/sort.inc"
#undef LOG

static void addUse(Shared &s) { if (s.ctrl) ++static_cast<Counter *>(s.ctrl)->uses; }
static void dispose(void *c) { delete static_cast<Counter *>(c)->owned; --alive; }
static void destroy(void *c) { delete static_cast<Counter *>(c); }
static void *counterVt[] = {reinterpret_cast<void *>(dispose),reinterpret_cast<void *>(destroy)};
static int maxOf(void *t) { return static_cast<Type *>(t)->limit; }
static void *itemVt[11];

static int boxSize(void *b) { return int(static_cast<Box *>(b)->slots.size()); }
static void boxGet(Shared *out, void *b, unsigned i) { *out = static_cast<Box *>(b)->slots.at(i); addUse(*out); }
static void boxTake(Shared *out, void *b, unsigned i)
{
    Box *box = static_cast<Box *>(b);
    ++box->writes;
    *out = box->slots.at(i);
    box->slots[i] = empties;
    addUse(empties);
}
static void boxSet(void *b, unsigned i, Shared *s)
{
    Box *box = static_cast<Box *>(b);
    if (++box->writes == box->refuse) return;
    addUse(*s);
    sorting::Shared old = {box->slots.at(i).ptr,box->slots[i].ctrl,{0,0}};
    box->slots[i] = *s;
    sorting::release(old);
}
static void boxChanged(void *b) { ++static_cast<Box *>(b)->changes; }

static std::map<int,Type> types;
static Shared make(int id, int aux, int count, int limit, void *tag)
{
    Type &t = types[id];
    t = {itemVt,id,limit};
    Stack *s = new Stack{count,aux,&t,tag};
    ++alive;
    return {s,new Counter{counterVt,1,1,s},{0,0}};
}
static void put(Box &b, int i, Shared s)
{
    sorting::Shared old = {b.slots.at(i).ptr,b.slots[i].ctrl,{0,0}};
    b.slots[i] = s;
    sorting::release(old);
}
static void reset(Box &b, int n)
{
    for (auto &s : b.slots) { sorting::Shared old = {s.ptr,s.ctrl,{0,0}}; sorting::release(old); }
    b.slots.assign(n,empties);
    for (int i = 0; i < n; ++i) addUse(empties);
    b.refuse = b.writes = b.changes = 0;
}
typedef std::tuple<int,int,void *> Key;
static std::map<Key,int> totals(const Box &b)
{
    std::map<Key,int> sum;
    for (const auto &s : b.slots) {
        Stack *p = static_cast<Stack *>(s.ptr);
        if (p->count) sum[Key(p->item->id,p->aux,p->tag)] += p->count;
    }
    return sum;
}
static void sort(int chest)
{
    task = nullptr;
    reinterpret_cast<void (*)(int)>(service)(chest);
    if (task) task(taskArg);
}

int main()
{
    void *methods[32] = {};
    methods[C_GET_SIZE] = reinterpret_cast<void *>(boxSize);
    methods[C_GET_ITEM] = reinterpret_cast<void *>(boxGet);
    methods[C_REMOVE_NO_UPDATE] = reinterpret_cast<void *>(boxTake);
    methods[C_SET_ITEM] = reinterpret_cast<void *>(boxSet);
    methods[C_SET_CHANGED] = reinterpret_cast<void *>(boxChanged);
    memcpy(textWords,methods,sizeof methods);
    itemVt[10] = reinterpret_cast<void *>(maxOf);
    static Type air = {itemVt,0,64};
    Stack *none = new Stack{0,0,&air,nullptr};
    empties = {none,new Counter{counterVt,1000000,1,none},{0,0}};
    ++alive;
    assert(sorting::install());
    static Box bag, chest;
    bag.vt = chest.vt = reinterpret_cast<void **>(textWords);
    player = {true,false,&menu,&bag};
    menu = {textWords,&chest};

    static int tagA, tagB;
    srand(39);
    int merged = 0, rollbacks = 0;
    for (int round = 0; round < 20000; ++round) {
        int toChest = round & 1, n = toChest ? (round & 2 ? 54 : 27) : 36;
        Box &b = toChest ? chest : bag;
        reset(b,n);
        int fill = rand() % (n + 1);
        for (int k = 0; k < fill; ++k) {
            int id = 1 + rand() % 8, limit = id == 8 ? 1 : id == 7 ? 16 : 64;
            void *tag = rand() % 6 ? nullptr : rand() & 1 ? &tagA : &tagB;
            int count = 1 + rand() % limit;
            if (limit == 64 && rand() % 40 == 0) count = 100;  // from another mod or an old bug
            put(b,rand() % n,make(id == 6 ? -1 : id * 100,rand() % 2,count,limit,tag));
        }
        std::vector<Shared> before = b.slots;
        std::vector<int> counts;
        for (auto &s : before) counts.push_back(static_cast<Stack *>(s.ptr)->count);
        auto sum = totals(b);
        int living = alive;
        if (round % 5 == 0) b.refuse = 1 + rand() % 12;
        sort(toChest);
        assert(totals(b) == sum && bag.slots.size() == 36);
        if (undone) {
            ++rollbacks;
            assert(alive == living);
            for (int i = 0; i < n; ++i)
                assert(b.slots[i].ptr == before[i].ptr && static_cast<Stack *>(b.slots[i].ptr)->count == counts[i]);
        } else {
            merged += living - alive;
            if (!toChest) for (int i = 0; i < 9; ++i) assert(b.slots[i].ptr == before[i].ptr);
            bool gap = false;
            for (int i = toChest ? 0 : 9; i < n; ++i) {
                bool empty = !static_cast<Stack *>(b.slots[i].ptr)->count;
                assert(!gap || empty);
                gap = empty;
            }
            b.refuse = b.writes = b.changes = 0;
            sort(toChest);
            assert(!lastChanged && !b.writes && !b.changes);  // a second press is free
        }
        for (auto &s : b.slots) if (s.ptr != none) assert(static_cast<Counter *>(s.ctrl)->uses == 1);
        undone = false;
    }
    assert(merged > 1000 && rollbacks > 100);
    printf("PASS  20000 random bags and chests, exact totals, tags kept, %d stacks merged, %d refused writes undone\n",merged,rollbacks);

    auto untouched = [&](int which) {
        Box &b = which ? chest : bag;
        b.writes = b.changes = 0;
        sort(which);
        assert(!b.writes && !b.changes);
    };
    reset(bag,36); reset(chest,27);
    for (Box *b : {&bag,&chest}) { put(*b,20,make(500,0,3,64,nullptr)); put(*b,24,make(100,0,3,64,nullptr)); }
    void *copy[32];  // a Storage Grid or Disk Drive uses a table outside the game
    memcpy(copy,textWords,sizeof copy);
    chest.vt = copy; untouched(1);
    loader.apiVersion = 8; openBag = &chest; untouched(1);  // an older loader has no services
    loader.apiVersion = 9; openBag = &bag; untouched(1); openBag = nullptr; chest.vt = reinterpret_cast<void **>(textWords);
    menu.vt = copy; untouched(1); menu.vt = textWords;
    player.menu = nullptr; untouched(1); player.menu = &menu;
    enabled = false; untouched(0); enabled = true;
    player.living = false; untouched(0); player.living = true;
    player.spectator = true; untouched(0); player.spectator = false;
    solo = false; untouched(0); untouched(1); solo = true;  // a guest is playing
    loader.Server = nullptr; untouched(0); loader.Server = &player;
    std::vector<Shared> saved = chest.slots;
    chest.slots.resize(55,empties); untouched(1); chest.slots.resize(27);
    sort(0);
    chest.vt = copy; openBag = &chest;
    menu.vt = &zitems::shulker; sort(1); menu.vt = textWords;
    openBag = nullptr; chest.vt = reinterpret_cast<void **>(textWords);
    assert(static_cast<Stack *>(bag.slots[9].ptr)->item->id == 100 && static_cast<Stack *>(chest.slots[0].ptr)->item->id == 100);
    reset(bag,0); reset(chest,0);
    assert(alive == 1);
    puts("PASS  hotbar order, Grid and Drive views, an open Backpack, other menus, shulker box, guests, disabled, dead, spectator and all references released");
}
