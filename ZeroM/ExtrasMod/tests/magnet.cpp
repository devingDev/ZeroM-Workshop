// The item magnet against stand-ins for the item entity and native pickup.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#define sceClibSnprintf std::snprintf
#include "../src/settings.h"

struct Level;
struct ServerPlayer {
    alignas(8) unsigned char raw[0x900];
    Level *world;
    bool alive, sneaking, spectator;
    int space;
    Level *getLevel() { return world; }
    bool isAlive() const { return alive; }
    bool isSneaking() const { return sneaking; }
};
struct Element { ServerPlayer *ptr; };
struct Residents { Element *first; Element *begin() const { return first; } };
struct Level {
    alignas(8) unsigned char raw[0x200];
    Residents list;
    Residents &players() { return list; }
};
struct Item { alignas(8) unsigned char raw[0x400]; int count; void *level; };

static Element resident;
static int touches, ticks;
static bool local = true;

namespace zitems {
template<class T> static T &field(void *p, unsigned offset) { return *reinterpret_cast<T *>(static_cast<unsigned char *>(p) + offset); }
// The level pointer sits at +0xFC, which a 64-bit host cannot align.
template<> void *&field<void *>(void *p, unsigned offset) { assert(offset == 0xFC); return static_cast<Item *>(p)->level; }
static void playerTouch(void *item, void *element)
{
    assert(element == &resident && resident.ptr);
    Item *i = static_cast<Item *>(item);
    assert(!field<uint8_t>(item,0x197) && field<int>(item,0x354) == 0);
    ++touches;
    int n = i->count < resident.ptr->space ? i->count : resident.ptr->space;
    i->count -= n;
    resident.ptr->space -= n;
    if (!i->count) field<uint8_t>(item,0x197) = 1;
}
static bool isSpectator(void *p) { return static_cast<ServerPlayer *>(p)->spectator; }
template<class F> static F gameFn(uint32_t address)
{
    void *fn = nullptr;
    if (address == 0x81231824) fn = reinterpret_cast<void *>(playerTouch);
    else if (address == 0x81856A56) fn = reinterpret_cast<void *>(isSpectator);
    assert(fn);
    return reinterpret_cast<F>(fn);
}
}
struct Loader {
    void *Server;
    bool refuse;
    void *hookGameFunction(uint32_t address, const void *hook)
    {
        assert(address == 0x81230382 && hook);
        return refuse ? nullptr : this;
    }
};
static Loader state, *zm = &state;
namespace keepInventory {
static bool localWorld(ServerPlayer *p) { assert(p == zm->Server); return local; }
}
static void nativeTick(void *item) { ++ticks; ++zitems::field<int>(item,0x350); }
#define ZEROM_NEXT(hook, ref, item) nativeTick(item)
#include "../src/magnet.inc"

using zitems::field;
static Level world, elsewhere;
static ServerPlayer player;

static Item drop(double x, double y, double z, int count = 8)
{
    Item i = {};
    i.count = count;
    field<void *>(&i,0xFC) = &world;
    field<double>(&i,0x118) = x;
    field<double>(&i,0x120) = y;
    field<double>(&i,0x128) = z;
    return i;
}

static bool taken(Item i, int passes = 4)
{
    int before = touches;
    for (int t = 0; t < passes && !field<uint8_t>(&i,0x197); ++t) magnet::itemTick(&i);
    return touches != before;
}

int main()
{
    std::memset(&player,0,sizeof player);
    player.world = &world;
    player.alive = true;
    player.space = 100000;
    field<double>(&player,0x118) = 100;
    field<double>(&player,0x120) = 64;
    field<double>(&player,0x128) = -200;
    resident = {&player};
    world.list = {&resident};
    state.Server = &player;
    assert(magnet::install());
    state.refuse = true;
    assert(!magnet::install());

    assert(!featureEnabled(F_MAGNET) && !taken(drop(100,64,-200)) && ticks == 4);  // off by default
    setFeature(F_MAGNET,true);
    assert(taken(drop(100,64,-200)) && taken(drop(105,64,-200)) && taken(drop(103,68,-200)));
    assert(!taken(drop(105.1,64,-200)) && !taken(drop(104,68,-200)) && !taken(drop(100,64,-194)));

    // Removed on pickup: the native tick must not follow. A merged item is
    // already removed and must never be touched.
    Item i = drop(101,64,-200);
    int before = ticks;
    magnet::itemTick(&i);
    assert(ticks == before && i.count == 0 && field<uint8_t>(&i,0x197));
    i = drop(101,64,-200);
    field<uint8_t>(&i,0x197) = 1;
    int touched = touches;
    magnet::itemTick(&i);
    assert(touches == touched && i.count == 8);

    // Fresh drops wait out their delay, 0x7FFF never ends, thrown items stay.
    for (int delay : {1,10,0x7FFF}) {
        i = drop(101,64,-200);
        field<int>(&i,0x354) = delay;
        assert(!taken(i));
    }
    i = drop(101,64,-200);
    field<int>(&i,0x370) = 5;
    assert(!taken(i));

    // A full or nearly full bag keeps the rest on the ground and tries again
    // once every four ticks.
    player.space = 3;
    i = drop(101,64,-200);
    touched = touches;
    for (int t = 0; t < 40; ++t) magnet::itemTick(&i);
    assert(i.count == 5 && !field<uint8_t>(&i,0x197) && touches - touched == 10);
    player.space = 100000;

    // Who and where.
    i = drop(101,64,-200);
    player.sneaking = true; assert(taken(i)); player.sneaking = false;  // vein mining leaves you crouched
    player.alive = false; assert(!taken(i)); player.alive = true;
    player.spectator = true; assert(!taken(i)); player.spectator = false;
    local = false; assert(!taken(i)); local = true;
    player.world = &elsewhere; assert(!taken(i)); player.world = &world;
    state.Server = nullptr; assert(!taken(i)); state.Server = &player;
    field<uint8_t>(&world,0x170) = 1; assert(!taken(i)); field<uint8_t>(&world,0x170) = 0;
    field<void *>(&i,0xFC) = nullptr; assert(!taken(i));
    assert(taken(drop(101,64,-200)));
    std::puts("PASS  item magnet: reach, delay, thrown and merged items, full bag, crouching, guests and dimensions");
}
