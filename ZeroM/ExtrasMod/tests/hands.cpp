// Torch from the pickaxe, quick eat, put away, steadier aim and the tool warning: the shipping code against stand-in
// players, bags and chests with real reference counts. Nothing may be lost or copied.
#include <cassert>
#include <cstdint>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <type_traits>
#include <vector>
#define sceClibSnprintf std::snprintf
#include "../src/settings.h"
#define LOG(...) ((void)0)

struct Player {
    alignas(16) uint8_t raw[0x2000];
    bool alive, using_;
    void *level;
    bool isAlive() { return alive; } bool isSpectator() { return false; } bool isUsingItem() { return using_; }
    double getX() { return -1.5; } double getY() { return 64; } double getZ() { return 2.5; } void *getLevel() { return level; }
};
typedef Player ServerPlayer;
typedef void (*ZeroMTask)(void *);
static int runNow(ZeroMTask t, void *a) { t(a); return 0; }
static void (*unload)(void *);
static int keepUnload(void (*f)(void *), void *) { unload = f; return 0; }
static void *lookup(const char *);
static struct Loader {
    void *Server, *Player;
    unsigned apiVersion;
    uintptr_t gameTextBase;
    int (*runOnServerTick)(ZeroMTask,void *);
    int (*runOnMainThread)(ZeroMTask,void *);
    int (*onUnload)(void (*)(void *),void *);
    int (*registerService)(const char *,void *);
    void *(*getService)(const char *);
    void *hookGameFunction(uint32_t, const void *) { return this; }
} loader = {nullptr,nullptr,9,0x10,runNow,runNow,keepUnload,[](const char *,void *) { return 0; },lookup}, *zm = &loader;

struct Kind { void **vt; int pad[2], limit, wear; uint8_t rest[0x100]; int id, hunger; float modifier; bool special; };
static Kind kinds[2255];
static bool known[2255];
static void *mark(uint32_t a) { return reinterpret_cast<void *>(uintptr_t(a) | 0x100000000ull); }
static float turnedX;
static int released;
namespace zitems {
enum { ITEM_MAX_DAMAGE = 0x14, ITEM_VTABLE_SLOTS = 50 };
static const uint32_t IDA_TEXT = 0, IDA_DATA = 0x10;
static int itemIdOf(void *item) { return static_cast<Kind *>(item)->id; }
static void *itemById(int id) { return known[id] ? &kinds[id] : nullptr; }
static void **copyVtable(void **from, int n) { void **to = new void *[n + 2] + 2; std::copy(from,from + n,to); return to; }
template<class F> static F gameFn(uint32_t a) { return reinterpret_cast<F>(mark(a)); }
static void *gameText(uint32_t a) { return mark(a); }
// The game's offsets are for 4-byte pointers. Pointers sit at twice the offset here, so none overlap.
template<class T> static T &field(void *o, unsigned off)
{
    if (std::is_pointer<T>::value) off *= 2;
    return *reinterpret_cast<T *>(static_cast<char *>(o) + off);
}
}
namespace tree { struct Pos { int x, y, z; }; }
namespace keepInventory { static bool solo = true; static bool soloHost(ServerPlayer *, bool) { return solo; } }
#define ZEROM_NEXT(hook, ref, ...) NEXT_##hook(__VA_ARGS__)
#define NEXT_drop(e,p,a) (e)
#define NEXT_turn(s,x,y) ((void)(turnedX = x))
#define NEXT_letGo(m,p) ((void)++released)
#include "../src/sort.inc"
#include "../src/refill.inc"
namespace foodInfo {
struct Food { int hunger; float modifier; bool always; };
static bool read(void *stack, Food &f)
{
    const Kind *k = static_cast<Kind *>(zitems::field<void *>(stack,0x10));
    f = {k->hunger,k->modifier,k->special};
    return k->hunger > 0;
}
}
#include "../src/hands.inc"
using refill::Slot;
using sorting::Shared;
using zitems::field;

// ---- stacks, bags and chests ----
struct Block { void **methods; int uses, weak; void *owned; };
static int alive;
static void *blockVt[] = {(void *)+[](void *c) { std::free(static_cast<Block *>(c)->owned); --alive; },(void *)+[](void *c) { std::free(c); }};
static Slot make(int id, int count, int aux = 0, bool tag = false)
{
    uint8_t *s = static_cast<uint8_t *>(std::calloc(1,0x80));
    field<int>(s,8) = count; field<void *>(s,0x10) = &kinds[id]; field<int>(s,0x1C) = aux; field<void *>(s,0x14) = tag ? s : nullptr;
    Block *c = static_cast<Block *>(std::malloc(sizeof(Block)));
    *c = {blockVt,1,1,s};
    ++alive;
    return {s,c,0};
}
static void clear(Slot &s) { Shared t = {s.stack,s.ctrl,{}}; sorting::release(t); s = {}; }
struct Box { void **vt; std::vector<Slot> slots; int changes; bool refuse; };
static Slot *slotsOf(void *o, unsigned i);
static void getItem(Shared *out, void *o, unsigned i) { Slot *s = slotsOf(o,i); *out = {s->stack,s->ctrl,{}}; if (s->ctrl) ++static_cast<Block *>(s->ctrl)->uses; }
static void takeItem(Shared *out, void *o, unsigned i) { Slot *s = slotsOf(o,i); *out = {s->stack,s->ctrl,{}}; *s = {}; }
static void setItem(void *o, unsigned i, Shared *in);
static void setChanged(void *);
static int sizeOf(void *o) { return int(static_cast<Box *>(o)->slots.size()); }
static void *boxVt[24];
static Box chest;
struct Bag { alignas(16) uint8_t raw[0x200]; Slot items[36], armour[4], other; int changes; };
static Bag bags[2];                                 // the server's and the player's own
static Player host, self;
static Slot *slotsOf(void *o, unsigned i) { return o == &chest ? &chest.slots[i] : &static_cast<Bag *>(o)->items[i]; }
static void setItem(void *o, unsigned i, Shared *in)
{
    if (o == &chest && chest.refuse) return;
    if (in->ctrl) ++static_cast<Block *>(in->ctrl)->uses;
    Slot *s = slotsOf(o,i); clear(*s); *s = {in->ptr,in->ctrl,0};
}
static void setChanged(void *o) { ++(o == &chest ? chest.changes : static_cast<Bag *>(o)->changes); }

static int stock[2255], room, opened, stored;
static int craftStock(void *, int x, int y, int z, int *ctrl, PipeCraftItem *, int) { assert(x == -2 && y == 64 && z == 2); ctrl[0] = 7; return opened >= 0; }
static int openNet(void *, int x, int, int, int *) { assert(x == 7); return opened = 1; }
static int insertNet(void *, int id, int, int n) { assert(opened == 1); if (n > room) n = room; room -= n; stock[id] += n; stored += n; return n; }
static PipezStorageApi api;
static bool noApi;
static void *lookup(const char *name) { return !strcmp(name,PIPEZ_STORAGE_SERVICE) && !noApi ? &api : nullptr; }

static int base(void *, void **, void *, const tree::Pos *, int, void *, float, float, float, bool) { return 1; }
static int done(void *, void **, void *, const tree::Pos *, int, void *, float, float, float, bool) { return 0; }
static int torchSays, torchCalls;
static int torchOn(void *self, void **who, void *, const tree::Pos *p, int hand, void *side, float x, float y, float z, bool test)
{
    ++torchCalls;
    void *inv; int slot; Slot *items = hands::bagOf(*who,inv,slot);
    assert(field<void *>(items[slot].stack,0x10) == self && p->y == 5 && !hand && side == &api && x == .25f && y == .5f && z == .75f);
    if (!torchSays && !test && --field<int>(items[slot].stack,8) == 0) clear(items[slot]);
    return torchSays;
}
static int stack64(void *k) { return static_cast<Kind *>(k)->limit; }
static void *plainVt[60], *torchVt[60], *pickVt[60], *ownPickVt[60], *shovelVt[60], *bowVt[60];
enum { STONE = 1, DIRT = 3, FURNACE_HOT = 257, PICK = 278, PICK2 = 1003, SHOVEL = 277, BOW = 261, BREAD = 297, STEAK = 364, APPLE = 322, ROTTEN = 367, CARROT = 396, BERRY = 351 };
static void kind(int id, void **vt, int limit, int wear = 0, int hunger = 0, float modifier = 0, bool special = false)
{
    known[id] = true;
    Kind &k = kinds[id];
    k = {}; k.vt = vt; k.id = id; k.limit = limit; k.wear = wear; k.hunger = hunger; k.modifier = modifier; k.special = special;
}
static int uses(int id) { return kinds[id].wear; }
static void reset()
{
    for (Bag &b : bags) { for (Slot &s : b.items) clear(s); for (Slot &s : b.armour) clear(s); b.changes = 0; field<int>(&b,0x80) = 0; }
    for (Slot &s : chest.slots) clear(s);
    chest = {boxVt,std::vector<Slot>(27),0,false};
    int i = 0;
    for (Player *p : {&host,&self}) {
        std::memset(p->raw,0,sizeof p->raw);
        Bag &b = bags[i++];
        field<void *>(&b,0) = boxVt;
        field<Slot *>(&b,refill::ITEMS) = b.items; field<Slot *>(&b,refill::ARMOUR) = b.armour; field<Slot *>(&b,refill::OFFHAND) = &b.other;
        field<void *>(p,refill::INVENTORY) = &b;
        field<void *>(p,refill::MENU) = field<void *>(p,refill::OWN_MENU) = &b;
        p->alive = true; p->using_ = false;
    }
    loader.Server = &host; loader.Player = &self;
    for (int f = 0; f < NUM_FEATURES; ++f) setFeature(f,true);
    hands::dinner = {};
    hands::view.note = 0;
}
static int note() { return hands::view.note >> 16 & 255; }
static int count(const Slot &s) { return s.stack ? field<int>(s.stack,8) : 0; }
static int idAt(const Slot &s) { return s.stack ? zitems::itemIdOf(field<void *>(s.stack,0x10)) : 0; }

static void torchTests()
{
    using namespace hands;
    prepare();
    assert(tableCount == 2 && kinds[PICK].vt != pickVt && kinds[PICK2].vt != ownPickVt && kinds[SHOVEL].vt == shovelVt);
    for (int i = 0; i < 50; ++i) assert(i == USE_ON || kinds[PICK].vt[i] == pickVt[i]);
    const tree::Pos at = {4,5,6};
    auto use = [&](Player &p, bool test) { void *who = &p; void *pick = field<void *>(static_cast<Bag *>(field<void *>(&p,refill::INVENTORY))->items[2].stack,0x10);
        return reinterpret_cast<UseOn>((*static_cast<void ***>(pick))[USE_ON])(pick,&who,nullptr,&at,0,&api,.25f,.5f,.75f,test); };
    for (int side = 0; side < 2; ++side) for (int pick : {PICK,PICK2}) {
        reset();
        Player &p = side ? self : host; Bag &b = bags[side];
        field<int>(&b,0x80) = 2;
        b.items[2] = make(pick,1,40); b.items[8] = make(TORCH,5); b.items[30] = make(TORCH,2);
        void *held = b.items[2].stack;
        torchSays = 0;
        const bool vanilla = pick == PICK2;         // this one has a use of its own that already worked
        assert(use(p,true) == 0 && count(b.items[30]) == 2);
        assert(use(p,false) == 0 && count(b.items[30]) == (vanilla ? 2 : 1) && b.items[2].stack == held);
        if (vanilla) continue;
        assert(use(p,false) == 0 && !b.items[30].stack && b.items[2].stack == held && count(b.items[8]) == 5);
        assert(use(p,false) == 0 && count(b.items[8]) == 4);
        torchSays = 2; assert(use(p,false) == 1 && count(b.items[8]) == 4 && b.items[2].stack == held);
        torchSays = 0; field<uint8_t>(&p,INSTABUILD) = 1; assert(use(p,false) == 0 && count(b.items[8]) == 4); field<uint8_t>(&p,INSTABUILD) = 0;
        const int calls = torchCalls;
        setFeature(F_TORCH,false); assert(use(p,false) == 1); setFeature(F_TORCH,true);
        clear(b.items[8]); assert(use(p,false) == 1 && torchCalls == calls && b.items[2].stack == held);
    }
    unload(nullptr);
    assert(kinds[PICK].vt == pickVt && kinds[PICK2].vt == ownPickVt);
    std::puts("PASS  torch from the pickaxe: both sides, last torch, creative, no torch, switched off, tables given back");
}

static int served, useAnswer;
static int useItem(void *, Shared *who, void *, int hand, bool b) { assert(who->ptr == &self && !hand && !b); ++served; field<uint8_t>(&self,hands::CLIENT_USING) = uint8_t(useAnswer); return 0; }
static void eatTests()
{
    using namespace hands;
    Meal menu[] = {{BREAD,0,5,.6f,false},{STEAK,0,8,.8f,false},{ROTTEN,0,4,.1f,false},{APPLE,0,4,1.2f,true},{349,3,1,.1f,false},{349,0,2,.1f,false}};
    assert(bestMeal(menu,6,2) == 1 && bestMeal(menu,6,19) == 5 && bestMeal(menu + 2,3,0) == -1 && bestMeal(menu,1,19) == 0);
    for (int level = 0; level < FULL; ++level) { const int m = bestMeal(menu,6,level); assert(m == 0 || m == 1 || m == 5); }

    static void *modeVt[8]; modeVt[MODE_USE] = (void *)useItem;
    alignas(16) static uint8_t mode[16], game[0x400];
    *reinterpret_cast<void ***>(mode) = modeVt;
    auto start = [&](int level) {
        reset();
        std::memset(game,0,sizeof game);
        field<void *>(game,MODE) = mode; field<void *>(&self,MINECRAFT) = game;
        field<int>(&host,FOOD_LEVEL) = level;
        bags[0].items[0] = make(PICK,1,9); bags[0].items[20] = make(STEAK,3); bags[0].items[21] = make(ROTTEN,9);
        served = 0; useAnswer = 1; released = 0;
        eat();
    };
    auto sync = [&] { for (int i = 0; i < 36; ++i) { clear(bags[1].items[i]); const Slot &s = bags[0].items[i]; if (s.stack) bags[1].items[i] = make(idAt(s),count(s),field<int>(s.stack,0x1C)); } };
    void *who = &self;
    for (int left : {3,1}) {
        start(10);
        void *pick = bags[0].items[20].stack;       // swapped already
        assert(stage() == SERVED && idAt(bags[0].items[0]) == STEAK && idAt(bags[0].items[20]) == PICK && busy());
        field<int>(bags[0].items[0].stack,8) = left;
        chew(&self); assert(!served);               // the new hand has not arrived
        sync(); chew(&self); assert(served == 1 && stage() == EATING);
        letGo(mode,&who); assert(!released);
        eat(); clearTable(&host); assert(stage() == EATING && idAt(bags[0].items[0]) == STEAK);
        host.using_ = true; for (int i = 0; i < 31; ++i) { chew(&self); clearTable(&host); } assert(stage() == EATING);
        if (--field<int>(bags[0].items[0].stack,8) == 0) clear(bags[0].items[0]);
        field<uint8_t>(&self,CLIENT_USING) = 0; chew(&self); assert(stage() == DONE);
        clearTable(&host); assert(stage() == DONE);
        host.using_ = false; clearTable(&host);
        assert(stage() == IDLE && !busy() && bags[0].items[0].stack == pick && count(bags[0].items[20]) == left - 1);
        letGo(mode,&who); assert(released == 1);
    }
    // Stopped by another slot, by the game itself, or because nothing ever arrives: the tool always comes back.
    for (int way = 0; way < 3; ++way) {
        start(5); sync();
        if (way == 1) useAnswer = 0;
        if (way == 2) for (Slot &s : bags[1].items) clear(s);
        chew(&self);
        if (way == 0) field<int>(&bags[1],0x80) = 4;
        for (int i = 0; i < 25; ++i) chew(&self);
        assert(stage() == DONE); clearTable(&host);
        assert(stage() == IDLE && idAt(bags[0].items[0]) == PICK && count(bags[0].items[20]) == 3);
    }
    // The player moved the tool meanwhile, or died: hands off.
    start(5); std::swap(bags[0].items[20],bags[0].items[25]); enter(DONE); clearTable(&host); assert(idAt(bags[0].items[25]) == PICK && idAt(bags[0].items[0]) == STEAK);
    start(5); host.alive = false; clearTable(&host); assert(stage() == IDLE);
    // Food already in the hand. Full, nothing good, a screen open, switched off.
    start(5); enter(IDLE); reset(); field<int>(&host,FOOD_LEVEL) = 3; bags[0].items[0] = make(BREAD,2); eat(); assert(stage() == SERVED && dinner.from == 0); enter(DONE); clearTable(&host); assert(idAt(bags[0].items[0]) == BREAD);
    start(20); assert(stage() == IDLE && note() == NOTE_NOT_HUNGRY && idAt(bags[0].items[0]) == PICK);
    reset(); bags[0].items[3] = make(ROTTEN,5); bags[0].items[4] = make(APPLE,5); eat(); assert(stage() == IDLE && note() == NOTE_NO_FOOD);
    reset(); bags[0].items[3] = make(BREAD,5); field<void *>(&host,refill::MENU) = &chest; eat(); assert(stage() == IDLE && !note());
    reset(); bags[0].items[3] = make(BREAD,5); setFeature(F_EAT,false); eat(); assert(stage() == IDLE);
    std::puts("PASS  quick eat: choice at every hunger, tool back after the last bite, a slot change, no answer and death");
}

static void stowTests()
{
    using namespace hands;
    alignas(16) static uint8_t menu[0x200];
    auto openChest = [&] { field<void *>(menu,0) = mark(sorting::CHEST_MENU); field<void *>(menu,sorting::CHEST_CONTAINER) = &chest; field<void *>(&host,sorting::MENU) = menu; };
    zm->gameTextBase = uintptr_t(boxVt) - 8;        // the chest's table is the game's own
    unsigned seed = 5;
    auto roll = [&](unsigned n) { seed = seed * 1103515245u + 12345u; return int((seed >> 16) % n); };
    static const int ids[] = {STONE,DIRT,BREAD,PICK,TORCH,BERRY};
    long moves = 0;
    for (int game = 0; game < 20000; ++game) {
        reset(); openChest();
        chest.slots.resize(roll(2) ? 54 : 27);
        chest.refuse = roll(20) == 0;
        int before[6][2] = {}, after[6][2] = {}, held[6][2] = {};
        auto fill = [&](Slot &s) { const int k = roll(6), aux = roll(2); s = make(ids[k],kinds[ids[k]].limit > 1 ? 1 + roll(64) : 1,aux,roll(9) == 0); before[k][aux] += count(s); };
        for (Slot &s : bags[0].items) if (roll(3)) fill(s);
        for (Slot &s : chest.slots) if (roll(4) == 0 || game % 7 == 0) fill(s);
        for (Slot &s : chest.slots) for (int k = 0; k < 6; ++k) if (idAt(s) == ids[k] && !field<void *>(s.stack,0x14)) held[k][field<int>(s.stack,0x1C)] += count(s);
        void *bar[9]; for (int i = 0; i < 9; ++i) bar[i] = bags[0].items[i].stack;
        const int living = alive;
        stow(1);
        for (int i = 0; i < 9; ++i) assert(bags[0].items[i].stack == bar[i]);
        bool space = false; for (Slot &s : chest.slots) { if (!s.stack) space = true; assert(count(s) <= (s.stack ? static_cast<Kind *>(field<void *>(s.stack,0x10))->limit : 0)); }
        for (int where = 0; where < 2; ++where) for (Slot *s = where ? chest.slots.data() : bags[0].items, *e = s + (where ? chest.slots.size() : 36); s != e; ++s) if (s->stack) {
            int k = 0; while (ids[k] != idAt(*s)) ++k;
            const int aux = field<int>(s->stack,0x1C); after[k][aux] += count(*s); assert(count(*s) > 0);
            // With room left nothing the chest knows stays in the bag. What it does not know never goes in.
            if (!where && s >= bags[0].items + 9 && !field<void *>(s->stack,0x14) && kinds[ids[k]].limit > 1 && held[k][aux]) assert(!space || chest.refuse);
        }
        assert(!std::memcmp(before,after,sizeof before));
        for (int k = 0; k < 6; ++k) for (int a = 0; a < 2; ++a) if (!held[k][a]) for (Slot &s : chest.slots) assert(idAt(s) != ids[k] || field<int>(s.stack,0x1C) != a || field<void *>(s.stack,0x14));
        assert(alive <= living); moves += chest.changes;
    }
    assert(moves > 5000);
    // Into the storage: food, torches, tools and named things stay, a full storage gives the rest back.
    api.version = 6; api.craftStock = craftStock; api.open = openNet; api.insert = insertNet;
    auto pack = [&] { reset(); std::memset(stock,0,sizeof stock); stored = opened = 0; bags[0].items[1] = make(STONE,9); bags[0].items[9] = make(STONE,64); bags[0].items[10] = make(BREAD,7);
        bags[0].items[11] = make(TORCH,20); bags[0].items[12] = make(PICK,1); bags[0].items[13] = make(DIRT,30,1); bags[0].items[14] = make(DIRT,3,0,true); };
    room = 1000; pack(); stow(0);
    assert(stock[STONE] == 64 && stock[DIRT] == 30 && stored == 94 && count(bags[0].items[1]) == 9 && !bags[0].items[9].stack && !bags[0].items[13].stack && count(bags[0].items[10]) == 7 &&
           count(bags[0].items[11]) == 20 && count(bags[0].items[12]) == 1 && count(bags[0].items[14]) == 3 && bags[0].changes == 1);
    room = 70; pack(); stow(0); assert(!bags[0].items[9].stack && count(bags[0].items[13]) == 24);
    room = 1000; pack(); opened = -1; stow(0); assert(!stored);
    pack(); noApi = true; stow(0); noApi = false; assert(!stored);
    pack(); setFeature(F_STOW,false); stow(0); assert(!stored);
    pack(); keepInventory::solo = false; stow(0); keepInventory::solo = true; assert(!stored);
    // A Grid's container is ours, so the bag goes into the storage behind it.
    pack(); openChest(); zm->gameTextBase = 0x10; stow(1); assert(stored == 94);
    pack(); field<void *>(&host,sorting::MENU) = menu; field<void *>(menu,0) = mark(0x81000000); stow(1); assert(!stored);
    reset(); assert(alive == 0);
    std::printf("PASS  put away: %ld chests of 20000 took their own kinds, nothing lost or copied, storage and Grid\n",moves);
}

static void aimAndWarn()
{
    using namespace hands;
    reset();
    alignas(16) static uint8_t game[0x400], hit[0x40];
    field<void *>(&self,MINECRAFT) = game; field<void *>(game,HIT) = hit;
    auto speed = [&](void *who) { turn(who,10,10); return turnedX; };
    for (int type = 0; type < 3; ++type) { field<int>(hit,HIT_TYPE) = type; assert(speed(&self) == (type == 2 ? 6 : 10) && speed(&host) == 10); }
    Slot bow = make(BOW,1), bread = make(BREAD,1);
    field<int>(hit,HIT_TYPE) = 0; field<void *>(&self,USE_ITEM) = bow.stack; assert(speed(&self) == 10);
    field<uint8_t>(&self,CLIENT_USING) = 1; assert(speed(&self) == 5); field<void *>(&self,USE_ITEM) = bread.stack; assert(speed(&self) == 10);
    field<void *>(&self,USE_ITEM) = bow.stack; setFeature(F_AIM,false); assert(speed(&self) == 10); setFeature(F_AIM,true);
    field<void *>(game,HIT) = nullptr; field<uint8_t>(&self,CLIENT_USING) = 0; assert(speed(&self) == 10);
    clear(bow); clear(bread);

    // Use up a pickaxe one step at a time: one warning at a tenth, one for the last ten, with the right number and slot.
    bags[0].items[3] = make(PICK,1); field<int>(&bags[0],0x80) = 3; watch(&host);
    int said = 0;
    for (int aux = 0; aux <= uses(PICK); ++aux) {
        field<int>(bags[0].items[3].stack,0x1C) = aux;
        const uint32_t old = view.note; watch(&host); watch(&host);
        if (view.note != old) { ++said; assert(note() == NOTE_TOOL && int(view.note & 0xFFF) == uses(PICK) - aux + 1 && (view.note >> 12 & 15) == 3 && int(view.note & 0xFFF) == (said == 1 ? uses(PICK) / 10 : 10)); }
    }
    assert(said == 2);
    // Taken out again nearly broken: said again. A fresh one, a cheap one and a powered one: nothing.
    auto takes = [&](int id, int aux, bool tag = false) { clear(bags[0].items[5]); bags[0].items[5] = make(id,1,aux,tag); field<int>(&bags[0],0x80) = 3; watch(&host); const uint32_t old = view.note; field<int>(&bags[0],0x80) = 5; watch(&host); return view.note != old; };
    assert(takes(PICK,uses(PICK)) && !takes(PICK,0) && !takes(SHOVEL,uses(SHOVEL)) && takes(SHOVEL,uses(SHOVEL),true) && !takes(1101,uses(1101)) && !takes(1320,uses(1320)) && !takes(STONE,0));
    setFeature(F_WARN,false); assert(!takes(PICK,uses(PICK))); setFeature(F_WARN,true);
    bags[0].armour[3] = make(310,1,0); watch(&host); field<int>(bags[0].armour[3].stack,0x1C) = uses(310) - 5; watch(&host); assert(note() == NOTE_HELMET && (view.note & 0xFFF) == 6);
    // The wheel only ever selects a slot, on the player's own side.
    for (int s = -2; s < 12; ++s) { field<int>(&bags[1],0x80) = 1; pick(s); assert(field<int>(&bags[1],0x80) == (s >= 0 && s < 9 ? s : 1)); }
    reset(); assert(alive == 0);
    std::puts("PASS  steadier aim, two warnings per tool, armour, cheap and powered tools left alone, wheel slots");
}

int main()
{
    for (auto vt : {plainVt,torchVt,pickVt,ownPickVt,shovelVt,bowVt}) { vt[hands::USE_ON] = (void *)base; vt[10] = (void *)stack64; }
    torchVt[hands::USE_ON] = (void *)torchOn; ownPickVt[hands::USE_ON] = (void *)done;
    pickVt[hands::CHECK] = ownPickVt[hands::CHECK] = mark(hands::PICKAXE_CHECK);
    bowVt[hands::ANIMATION] = mark(hands::BOW_ANIMATION);
    boxVt[C_GET_SIZE] = (void *)sizeOf; boxVt[C_GET_ITEM] = (void *)getItem; boxVt[C_REMOVE_NO_UPDATE] = (void *)takeItem; boxVt[C_SET_ITEM] = (void *)setItem; boxVt[C_SET_CHANGED] = (void *)setChanged;
    kind(STONE,plainVt,64); kind(DIRT,plainVt,64); kind(BERRY,plainVt,64); kind(hands::TORCH,torchVt,64);
    kind(PICK,pickVt,1,250); kind(PICK2,ownPickVt,1,2000); kind(SHOVEL,shovelVt,1,131); kind(1101,plainVt,1,8000); kind(1320,pickVt,1,900); kind(310,plainVt,1,363); kind(BOW,bowVt,1,384);
    kind(BREAD,plainVt,64,0,5,.6f); kind(STEAK,plainVt,64,0,8,.8f); kind(APPLE,plainVt,64,0,4,1.2f,true); kind(ROTTEN,plainVt,64,0,4,.1f);
    torchTests();
    eatTests();
    stowTests();
    aimAndWarn();
}
