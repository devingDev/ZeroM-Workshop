// Hand refill, the D-pad between slots, the spawn check and the line under the minimap:
// the rules, and the shipping code around them against a stand-in inventory and chest screen.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <type_traits>
#include <vector>
#include "../../common/include/container_slots.h"
#include "../../ZeroM-base/include/map_info.h"
#define sceClibSnprintf std::snprintf
#include "../src/settings.h"
#define LOG(...) ((void)0)

struct Player { double x, y, z; double getX() { return x; } double getY() { return y; } double getZ() { return z; } };
struct ServerPlayer { alignas(8) uint8_t raw[0xD00]; bool alive; bool isAlive() { return alive; } };
struct Loader {
    void *Server;
    unsigned apiVersion;
    int (*registerService)(const char *, void *);
    uint32_t (*getButtons)();
    void *hookGameFunction(uint32_t, const void *) { return this; }
};
static Loader state;
static Loader *zm = &state;
static uint32_t held, clockUs;
static uint32_t buttons() { return held; }
static uint32_t sceKernelGetProcessTimeWide() { return clockUs; }
static void *fnSection, *fnSpawn, *fnParticle, *dustType;
namespace zitems {
enum { ITEM_MAX_DAMAGE = 0x14 };
struct ItemData { int id, damage; };
static int itemIdOf(void *item) { return static_cast<ItemData *>(item)->id; }
template<class F> static F gameFn(uint32_t a)
{
    return reinterpret_cast<F>(a == 0x815FBED0 ? fnSection : a == 0x8130E582 ? fnSpawn : a == 0x8126BC10 ? fnParticle : nullptr);
}
static void *gameData(uint32_t a) { assert(a == 0x81DD14F4); return &dustType; }
// The game's offsets are for 4-byte pointers. Pointers sit at twice the offset here, so none overlap.
template<class T> static T &field(void *o, unsigned off)
{
    if (std::is_pointer<T>::value) off *= 2;
    return *reinterpret_cast<T *>(static_cast<char *>(o) + off);
}
}
namespace sorting {
struct Shared { void *ptr, *ctrl; uint32_t pad[2]; };
static int released;
static void release(Shared &s) { ++released; s = {}; }
template<class F> static F method(void *o, int slot) { return reinterpret_cast<F>((*static_cast<void ***>(o))[slot]); }
}
namespace tree { struct Pos { int x, y, z; }; }
static int toggled;
static void toggle(void *f) { ++toggled; setFeature(int(intptr_t(f)),!featureEnabled(int(intptr_t(f)))); }
static int nativeTicks, nativeDrops;
static void nativeTick(void *) { ++nativeTicks; }
static void *nativeDrop(void *e, void *, bool) { ++nativeDrops; return e; }
#define ZEROM_NEXT(hook, ref, ...) NEXT_##hook(__VA_ARGS__)
#define NEXT_mouseTick(m) nativeTick(m)
static int drawn, drawnLight;
static void nativeRender(void *buffer) { ++drawn; drawnLight = reinterpret_cast<int *>(buffer)[5]; }
#define NEXT_render(d,b,...) nativeRender(b)
#define NEXT_drop(e,p,a) nativeDrop(e,p,a)

#include "../src/cursor.inc"

// ---- a chest screen: 9 x 3 slots, a 9 x 1 hotbar, one lone result slot, one hidden section ----
enum { PITCH = 40, SIZE = 36 };
static int isList(void *, int s) { return 0x5500 | (s < 2); }      // junk above the low byte, as the game leaves it
static int focus(void *, int) { return 0x7701; }
static int visible(void *, int s) { return 0x3300 | (s != 3); }
static void sectionPos(void *, int s, cursor::Point *p) { *p = {100,s ? 300.f : 100.f}; }
static void itemBox(void *, int s, int i, cursor::Point *at, cursor::Point *size)
{
    assert(i >= 0);
    *size = {SIZE,SIZE};
    if (s < 2) *at = {float(i % 9 * PITCH),float(i / 9 * PITCH)};
    else if (s == 2) *at = {600,100};
    else *at = {0,0};                                              // hidden, right where a press must not go
}
static int sectionSize(void *, int s, int *c, int *r) { *c = 9; *r = s ? 1 : 3; return *c * *r; }

static cursor::Point press(float x, float y, int tap, int section = -1, bool stick = false)
{
    static const uint32_t KEY[7] = {0,0x10,0x40,0x80,0x20,0,0};
    state.getButtons = buttons;
    clockUs += 1000000;
    held = stick ? 0 : KEY[tap];
    static void *methods[16] = {};
    methods[0] = (void *)isList; methods[1] = (void *)focus; methods[2] = (void *)visible;
    methods[6] = (void *)sectionPos; methods[7] = (void *)itemBox;
    fnSection = (void *)sectionSize;
    alignas(8) static uint8_t menu[0x100];
    std::memset(menu,0,sizeof menu);
    *reinterpret_cast<void ***>(menu) = methods;
    zitems::field<cursor::Point>(menu,0x10) = {x - 3,y - 5};       // the picture's tip is off its corner
    zitems::field<cursor::Point>(menu,0x18) = {3,5};
    zitems::field<int>(menu,0x44) = tap;
    zitems::field<int>(menu,0x48) = section;
    zitems::field<int>(menu,0x58) = 4;
    cursor::mouseTick(menu);
    const cursor::Point p = zitems::field<cursor::Point>(menu,0x10);
    return {p.x + 3,p.y + 5};
}
static bool at(cursor::Point p, float x, float y) { return p.x == x && p.y == y; }

static void cursorTests()
{
    using namespace cursor;
    // The cross between four slots: 138 is the gap after the first column and row.
    assert(at(press(138,138,TAP_RIGHT),158,118) && at(press(138,138,TAP_LEFT),118,118));
    assert(at(press(138,138,TAP_UP),118,118) && at(press(138,138,TAP_DOWN),118,158));
    // Beside a slot in its own row, and above one in its own column.
    assert(at(press(138,120,TAP_RIGHT),158,118) && at(press(138,120,TAP_LEFT),118,118));
    assert(at(press(120,138,TAP_DOWN),118,158) && at(press(120,138,TAP_UP),118,118));
    // Between the chest and the hotbar, and pressing away from everything.
    assert(at(press(200,260,TAP_DOWN),198,318) && at(press(200,260,TAP_UP),198,198));
    assert(at(press(10,120,TAP_LEFT),118,118) && at(press(700,120,TAP_LEFT),618,118));
    // A lit slot, no press, a stick push and a cancelled one are left to the game.
    for (int tap = 0; tap < 7; ++tap) assert(at(press(138,138,tap,0),138,138));
    for (int tap : {TAP_NONE,TAP_NO_MOVE,TAP_CANCELLED}) assert(at(press(138,138,tap),138,138));
    // The stick reports the same tap as the D-pad. It never moves the pointer by itself, wherever it rests.
    for (int y = 0; y < 400; y += 7) for (int x = 0; x < 720; x += 7) for (int tap = TAP_UP; tap <= TAP_RIGHT; ++tap) assert(at(press(x,y,tap,-1,true),x,y));
    {
        // A press shorter than a slow frame still counts, a push of the stick a moment later does not.
        DpadWatch d = {};
        d.look(0x20,5000000); d.look(0,5050000); assert(d.pressed(TAP_RIGHT) && !d.pressed(TAP_LEFT));
        d.look(0,5200001); assert(!d.pressed(TAP_RIGHT) && !d.pressed(0) && !d.pressed(6));
        d.look(0x80,0xFFFFFFF0u); d.look(0,100); assert(d.pressed(TAP_LEFT));
    }
    // From anywhere on the screen one press lands in the middle of a visible slot, and nearly always forward.
    int landed = 0;
    for (int y = 0; y < 400; y += 3) for (int x = 0; x < 720; x += 3) for (int tap = TAP_UP; tap <= TAP_RIGHT; ++tap) {
        const Point p = press(x,y,tap);
        const bool chest = p.x >= 118 && p.x <= 438 && int(p.x - 118) % PITCH == 0 && (p.y == 118 || p.y == 158 || p.y == 198 || p.y == 318);
        assert(chest || at(p,618,118));
        ++landed;
    }
    std::printf("PASS  D-pad from %d places between slots, native tick every time\n",landed);
    assert(nativeTicks > landed);
}

// ---- refill ----
#include "../src/refill.inc"

static refill::Slot items[36], armour[4], other;
static ServerPlayer player;
alignas(8) static uint8_t inv[0x140];
static int changes;
alignas(8) static uint8_t kinds[8][0x40];
static void *stackOf(int id, int count, int aux = 0, bool tag = false)      // ids 1 to 4 are blocks, 5 to 7 tools
{
    alignas(8) static uint8_t pool[4096][0x40];
    static int used;
    uint8_t *s = pool[used++ % 4096];
    std::memset(s,0,sizeof pool[0]);
    zitems::field<int>(s,8) = count;
    zitems::field<void *>(s,0x10) = kinds[id];
    zitems::field<int>(s,0x1C) = aux;
    if (tag) zitems::field<void *>(s,0x14) = s;
    return s;
}
static void take(sorting::Shared *out, void *, unsigned i) { *out = {items[i].stack,items[i].ctrl,{}}; items[i] = {}; }
static void put(void *, unsigned i, sorting::Shared *in) { assert(!items[i].stack); items[i] = {in->ptr,in->ctrl,0}; }
static void changed(void *) { ++changes; }
static void clearBag()
{
    static void *methods[24];
    methods[C_REMOVE_NO_UPDATE] = (void *)take; methods[C_SET_ITEM] = (void *)put; methods[C_SET_CHANGED] = (void *)changed;
    for (int i = 0; i < 8; ++i) {
        *reinterpret_cast<int *>(kinds[i]) = i;
        *reinterpret_cast<int *>(kinds[i] + 0x14) = i > 4 ? 250 : 0;
    }
    for (refill::Slot &s : items) s = {};
    for (refill::Slot &s : armour) s = {};
    other = {};
    *reinterpret_cast<void ***>(inv) = methods;
    zitems::field<refill::Slot *>(inv,4) = items;
    zitems::field<refill::Slot *>(inv,0x18) = armour;
    zitems::field<refill::Slot *>(inv,0x2C) = &other;
    zitems::field<int>(inv,0x80) = 0;
    zitems::field<void *>(inv,0x94) = nullptr;
    zitems::field<void *>(&player,0x60C) = inv;
    zitems::field<void *>(&player,0x624) = zitems::field<void *>(&player,0x628) = inv;
    player.alive = true;
    state.Server = &player;
    setFeature(F_REFILL,true);
    refill::last = {};
    refill::dropped = false;
    changes = 0;
}
static void step() { refill::tick(&player); }
static int amount(int i) { return items[i].stack ? zitems::field<int>(items[i].stack,8) : 0; }
static void hold(void *stack, void *spare) { clearBag(); items[0].stack = stack; items[20].stack = spare; step(); }
static bool filled() { return changes == 1 && items[0].stack && !items[20].stack; }

static void refillTests()
{
    using refill::Slot;
    // Placed the last one. The empty hand is a missing stack or one that ran down to 0.
    hold(stackOf(1,1),stackOf(1,64)); items[0] = {}; step(); assert(filled() && amount(0) == 64);
    hold(stackOf(1,1),stackOf(1,64)); zitems::field<int>(items[0].stack,8) = 0; step(); assert(filled() && amount(0) == 64);
    step(); assert(changes == 1);
    // Several in one tick, and the hotbar already moved on.
    hold(stackOf(1,3),stackOf(1,64)); items[0] = {}; zitems::field<int>(inv,0x80) = 4; step(); assert(filled());
    // The smallest stack goes first. Another kind, colour or enchantment stays in the bag.
    hold(stackOf(1,1),stackOf(1,64)); items[30].stack = stackOf(1,7); step(); items[0] = {}; step(); assert(amount(0) == 7 && amount(20) == 64);
    for (void *spare : {stackOf(2,64),stackOf(1,64,3),stackOf(1,64,0,true)}) { hold(stackOf(1,1),spare); items[0] = {}; step(); assert(!changes); }
    // A tool wears down first and brings the same tool, however worn or enchanted.
    hold(stackOf(5,1,200),stackOf(5,1,17,true)); zitems::field<int>(items[0].stack,0x1C) = 250; step();
    items[0] = {}; step(); assert(filled());
    hold(stackOf(5,1),stackOf(6,1)); items[0] = {}; step(); assert(!changes);
    // Another hotbar slot keeps its stack.
    hold(stackOf(1,1),nullptr); items[3].stack = stackOf(1,64); step(); items[0] = {}; step(); assert(!changes && amount(3) == 64);

    // Put away, not used up: on the cursor, in the bag, worn, in the other hand.
    for (int way = 0; way < 4; ++way) {
        hold(stackOf(1,1),stackOf(1,64));
        void *moved = items[0].stack;
        items[0] = {};
        if (way == 0) zitems::field<void *>(inv,0x94) = moved;
        else (way == 1 ? items[33] : way == 2 ? armour[2] : other).stack = moved;
        step(); step(); assert(!changes);
    }
    // Merged into the spare stack.
    hold(stackOf(1,1),stackOf(1,10)); items[0] = {}; zitems::field<int>(items[20].stack,8) = 11; step(); assert(!changes);
    // Into a chest, and closing the chest in the same tick.
    for (int close = 0; close < 2; ++close) {
        clearBag(); items[0].stack = stackOf(1,1); items[20].stack = stackOf(1,64);
        zitems::field<void *>(&player,0x628) = kinds; step();
        items[0] = {}; if (close) zitems::field<void *>(&player,0x628) = inv; step(); step(); assert(!changes);
    }
    // Thrown, dead, switched off, or another player: left alone. A throw only counts for its own tick.
    hold(stackOf(1,1),stackOf(1,64)); refill::drop(nullptr,&player,false); items[0] = {}; step(); step(); assert(!changes);
    hold(stackOf(1,2),stackOf(1,64)); refill::drop(nullptr,&player,false); zitems::field<int>(items[0].stack,8) = 1; step();
    items[0] = {}; step(); assert(filled());
    ServerPlayer guest = player;
    hold(stackOf(1,1),stackOf(1,64)); refill::drop(nullptr,&guest,true); items[0] = {}; step(); assert(filled() && nativeDrops == 3);
    hold(stackOf(1,1),stackOf(1,64)); items[0] = {}; player.alive = false; step(); player.alive = true; step(); assert(!changes);
    hold(stackOf(1,1),stackOf(1,64)); setFeature(F_REFILL,false); items[0] = {}; step(); setFeature(F_REFILL,true); step(); assert(!changes);
    hold(stackOf(1,1),stackOf(1,64)); items[0] = {}; refill::tick(&guest); assert(!changes);

    // A long random game: nothing is ever made or lost by refilling.
    unsigned seed = 7;
    auto roll = [&](unsigned n) { seed = seed * 1103515245u + 12345u; return int((seed >> 16) % n); };
    clearBag();
    int have = 0, refills = 0;
    for (int n = 0; n < 200000; ++n) {
        const int slot = roll(36);
        if (roll(4) == 0 && !items[slot].stack) { const int c = 1 + roll(4); items[slot].stack = stackOf(1 + roll(3),c,roll(2)); have += c; }
        const int hand = zitems::field<int>(inv,0x80);
        if (amount(hand)) { if (--zitems::field<int>(items[hand].stack,8) == 0) items[hand] = {}; --have; }
        if (roll(5) == 0) zitems::field<int>(inv,0x80) = roll(9);
        const int before = changes;
        step();
        refills += changes - before;
        int now = 0;
        for (int i = 0; i < 36; ++i) now += amount(i);
        assert(now == have);
    }
    assert(refills > 1000);
    std::printf("PASS  hand refill: used up, put away, thrown, tools and 200000 random turns with %d refills\n",refills);
}

// ---- spawn check ----
#include "../src/spawn_check.inc"
static int torch, puffs, red, yellow, asked;
static int light(void *, int layer, const tree::Pos *p)
{
    if (layer == 15) return p->x > 0 ? 15 : 0;                     // a roof over the western half
    assert(layer == 0);
    const int d = (p->x < 0 ? -p->x : p->x) + (p->z < 0 ? -p->z : p->z);
    return torch && 14 - d > 0 ? 14 - d : 0;
}
static int spawnOk(int type, void *, const tree::Pos *p, int, int) { ++asked; assert(type == 0); return 0x4400 | (p->y == 64); }
static void particle(void *, void *type, int, int, double x, double y, double z, double r, double g, double b, int, int)
{
    assert(type == &torch && y > 64 && y < 64.5 && r == 1 && b > 0 && x - int(x) != 0 && z - int(z) != 0);
    ++puffs;
    ++(g > .5 ? yellow : red);
}
static void spawnTests()
{
    using namespace spawnCheck;
    for (int block = 0; block < 16; ++block) for (int sky = 0; sky < 16; ++sky)
        assert(danger(block,sky) == (block > 7 ? SAFE : sky > 7 ? AT_NIGHT : ALWAYS));
    for (unsigned start = 0; start < 40; ++start) {
        unsigned seen = 0;
        for (unsigned i = 0; i < SLICES; ++i) seen |= 1u << (slice(start + i) + REACH);
        assert(seen == (1u << SLICES) - 1);
    }
    static void *methods[8];
    methods[4] = (void *)light;
    void **level = methods;
    alignas(8) static uint8_t raw[0x200];
    struct Walker : Player {} *p = reinterpret_cast<Walker *>(raw);
    p->x = .5; p->y = 64; p->z = .5;
    zitems::field<void *>(p,0xFC) = &level;
    dustType = &torch;
    fnSpawn = (void *)spawnOk;
    fnParticle = (void *)particle;
    setFeature(F_SPAWNS,false);
    for (int i = 0; i < SLICES; ++i) tick(p);
    assert(!asked && !puffs);
    assert(flip() == 1 && toggled == 1 && featureEnabled(F_SPAWNS));
    for (int i = 0; i < SLICES; ++i) tick(p);
    assert(puffs == SLICES * SLICES && red == 9 * SLICES && yellow == 8 * SLICES);
    // A mark holds still and outlives the round. Off, the dust is the game's own.
    alignas(8) uint8_t dust[0xE0] = {};
    int buffer[8] = {0,0,0,0,0,0x300020,0,0};
    zitems::field<double>(dust,0x48) = .2;
    zitems::field<int>(dust,0xB8) = 9; zitems::field<int>(dust,0xB4) = 5;
    render(dust,buffer,nullptr,0,0,0,0,0,0);
    assert(drawnLight == 0xF000F0 && buffer[5] == 0x300020);
    assert(zitems::field<int>(dust,0xB8) > SLICES && !zitems::field<int>(dust,0xB4) && !zitems::field<double>(dust,0x48));
    zitems::field<int>(dust,0xB4) = 7; render(dust,buffer,nullptr,0,0,0,0,0,0);
    assert(zitems::field<int>(dust,0xB4) == 7);
    uint8_t plain[0xE0] = {};
    setFeature(F_SPAWNS,false); render(plain,buffer,nullptr,0,0,0,0,0,0); assert(drawnLight == 0x300020); setFeature(F_SPAWNS,true);
    for (uint8_t byte : plain) assert(!byte);
    assert(drawn == 3);
    torch = 1; puffs = red = yellow = 0;
    for (int i = 0; i < SLICES; ++i) tick(p);
    int expected = 0;
    for (int x = -8; x <= 8; ++x) for (int z = -8; z <= 8; ++z) expected += (x < 0 ? -x : x) + (z < 0 ? -z : z) >= 7;
    assert(puffs == expected && red + yellow == puffs);
    assert(flip() == 0 && !featureEnabled(F_SPAWNS));
    std::printf("PASS  spawn check: light rule, every slice once a round, %d dark places around a torch\n",expected);
}

static void mapInfoTests()
{
    using namespace minimap;
    assert(minuteOfDay(0) == 360 && minuteOfDay(6000) == 720 && minuteOfDay(18000) == 0 && minuteOfDay(17999) == 1439);
    assert(minuteOfDay(24000LL * 5000000 + 1000) == 420 && minuteOfDay(-1000) == 300);
    assert(!nightTime(12541) && nightTime(12542) && nightTime(23459) && !nightTime(23460) && nightTime(24000 * 9 + 18000));
    for (int id = -2; id < 300; ++id) assert(biomeName(id) && std::strlen(biomeName(id)) <= 17);
    assert(!std::strcmp(biomeName(1),"Plains") && !std::strcmp(biomeName(47),"Deep Frozen Ocean") && !*biomeName(255));
    assert(!std::strcmp(biomeName(131),"Extreme Hills") && !std::strcmp(biomeName(157),"Dark Forest") && !std::strcmp(biomeName(8),"Nether"));
    std::puts("PASS  map line: clock, night and biome names");
}

int main()
{
    cursorTests();
    refillTests();
    spawnTests();
    mapInfoTests();
}
