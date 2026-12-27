// Run the actual Extras callbacks against the four native rule consumers.
// The mock game owns all inventory transfers, drops, XP and HP.
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#define sceClibSnprintf std::snprintf
#include "../src/settings.h"

template<class T> struct GameSharedPtr { T *ptr; void *ctrl, *extra; };
template<class T> using GameVector = std::vector<T *>;
struct Player;
struct Level {
    std::vector<Player *> list;
    std::vector<Player *> &players() { return list; }
} level;
struct Player {
    std::array<int, 41> items;   // 36 ordinary slots, armour and offhand
    int selected, xpLevel, total;
    float progress;
    int hp, hunger;
    float getHealth() const { return float(hp); }
} client;
struct ServerPlayer : Player {
    Level *world;
    uint8_t guest;
    Level *getLevel() { return world; }
} player, remote, replacement, rejoined;

static int app, otherApp, listener, connection, socketObject, damage;
static int serverObject;
static void *server = &serverObject;
static GameVector<ServerPlayer> roster;
static uint8_t local;
static bool nativeKeep, miniGame, failThreadId, attached;
static int threadId = 1, uidReads, drops, clientDrops, destroyed;
static int sceKernelGetThreadId() { ++uidReads; return failThreadId ? -1 : threadId; }
static const uint32_t addresses[] = {
    0x8184A584, 0x81334556, 0x8133D5B8, 0x8185556C, 0x818492DA, 0x81849830, 0x81849562, 0x8167E820
};
static int attempts, failed;
static const void *callbacks[8];
static struct Loader {
    void *Server;
    struct Player *Player;
    void *hookGameFunction(uint32_t address, const void *fn)
    {
        int i = attempts++;
        assert(i < 8 && addresses[i] == address && fn);
        callbacks[i] = fn;
        return failed == i ? nullptr : &callbacks[i];
    }
} loader, *zm = &loader;

static uint32_t native_hostOption(void *, int);
#include "keep_inventory_nbt.inc"
namespace zitems {
static void init(Loader *data) { assert(zm == data); }
static void *gameData(uint32_t address)
{
    if (address == 0x81DABBB0) return &server;
    assert(address == 0x81DF8BC8);
    return &app;
}
template<> decltype(&native_hostOption) gameFn(uint32_t address)
{
    assert(address == 0x8167E820);
    return native_hostOption;
}
template<class T> static T field(void *, int);
template<> void *field(void *p, int offset)
{
    if (!offset && p != &connection) return static_cast<Value *>(p)->table;
    if (offset == 0x8B4) return attached && p != &remote ? &listener : nullptr;
    if (p == &listener && offset == 8) return &connection;
    assert(p == &connection && offset == 0);
    return &socketObject;
}
template<> uint8_t field(void *p, int offset)
{
    if (offset == 0x801) return static_cast<ServerPlayer *>(p)->guest;
    if (offset == 4) return static_cast<Value *>(p)->byte;
    assert(p == &socketObject && offset == 1);
    return local;
}
template<> GameVector<ServerPlayer> *field(void *p, int offset)
{
    assert(p == &serverObject && offset == 0x14);
    return &roster;
}
}

static void native_die(ServerPlayer *, const void *);
static void native_clientDie(Player *, const void *);
static int native_reward(Player *, GameSharedPtr<Player> *);
static void native_restore(ServerPlayer *, GameSharedPtr<Player> *, bool);
static ServerPlayer *native_destroy(ServerPlayer *);
#define LOG(...) ((void)0)
#define ZEROM_NEXT(fn, ref, ...) native_ ## fn(__VA_ARGS__)
#include "../src/keep_inventory.inc"
#undef ZEROM_NEXT
#undef LOG
namespace keep = keepInventory;

static uint32_t native_hostOption(void *, int option)
{
    if (option == 25) return nativeKeep;
    if (option == 31) return miniGame;
    return 17;
}

static bool rule()
{
    // Interleave reads from an unrelated thread and unrelated options.
    int saved = threadId;
    threadId = 77;
    assert(keep::hostOption(&app, 25) == nativeKeep);
    threadId = saved;
    assert(keep::hostOption(&otherApp, 25) == nativeKeep);
    assert(keep::hostOption(&app, 24) == 17);
    return keep::hostOption(&app, 25) != 0;
}

static void native_clientDie(Player *p, const void *source)
{
    assert(p == &client && source == &damage);
    if (!rule()) ++clientDrops;
}

static void native_die(ServerPlayer *p, const void *source)
{
    assert(source == &damage && threadId == 1);
    threadId = 2;
    keep::clientDie(&client, source);
    threadId = 1;
    if (!rule()) {
        if (p->items[0]) ++drops;
        p->items.fill(0);
    }
}

static int native_reward(Player *p, GameSharedPtr<Player> *)
{
    return rule() ? 0 : p->xpLevel * 7;
}

static void native_restore(ServerPlayer *p, GameSharedPtr<Player> *old, bool everything)
{
    assert(p && old && old->ptr);
    if (everything || rule()) {
        int hp = p->hp, hunger = p->hunger;
        *static_cast<Player *>(p) = *old->ptr;
        if (!everything) {
            p->hp = hp;
            p->hunger = hunger;
        }
    }
}
static ServerPlayer *native_destroy(ServerPlayer *p) { ++destroyed; return p; }

static void start(bool enabled = true)
{
    assert(!keep::owner() && !keep::serverThread && !keep::clientThread);
    assert(!keep::loadedDeath.get() && !keep::dropped.get());
    setFeature(F_KEEP_INVENTORY, enabled);
    nativeKeep = miniGame = failThreadId = false;
    drops = clientDrops = destroyed = uidReads = 0;
    local = attached = true;
    server = &serverObject;
    roster = {&player};
    level.list = {&player};
    loader = {&player, &client};
    player = {};
    player.world = &level;
    for (int i = 0; i != 41; ++i) player.items[i] = 1000 + i;
    player.xpLevel = 12;
    player.total = 245;
    player.progress = 0.75f;
    player.selected = 8;
    player.hunger = 3;
    remote = player;
    rejoined = {};
    rejoined.world = &level;
    replacement = {};
    replacement.hp = replacement.hunger = 20;
}

static void cycle(bool expected, bool toggleAfterDeath)
{
    auto inventory = player.items;
    keep::die(&player, &damage);
    assert(drops == !expected && clientDrops == drops);
    if (toggleAfterDeath) setFeature(F_KEEP_INVENTORY, !featureEnabled(F_KEEP_INVENTORY));
    assert(rule() == nativeKeep);
    assert(keep::reward(&player, nullptr) == (expected ? 0 : 84));
    assert(keep::reward(&remote, nullptr) == (nativeKeep ? 0 : 84));
    GameSharedPtr<Player> old = {&player, nullptr, nullptr};
    level.list.clear();
    zm->Server = &replacement;
    keep::restore(&replacement, &old, false);
    assert(!keep::owner() && rule() == nativeKeep);
    assert(replacement.hp == 20 && replacement.hunger == 20);
    assert(replacement.items == (expected ? inventory : std::array<int, 41>{}));
    assert(replacement.selected == (expected ? 8 : 0));
    assert(replacement.xpLevel == (expected ? 12 : 0));
    assert(replacement.total == (expected ? 245 : 0));
    assert(replacement.progress == (expected ? 0.75f : 0.0f));
    assert(keep::destroy(&player) == &player && destroyed == 1);
}

#include "keep_inventory_rejoin.inc"

int main()
{
    char settings[512];
    assert(!featureEnabled(F_KEEP_INVENTORY));
    assert(formatSettings(settings, sizeof settings) > 0);
    assert(std::strstr(settings, "Keep Inventory=0\n"));
    readSettings("Keep Inventory=1\r\n");
    assert(featureEnabled(F_KEEP_INVENTORY));
    for (failed = 0; failed < 8; ++failed) {
        attempts = 0;
        assert(!keep::install() && attempts == (failed == 7 ? 8 : 7));
        start();
        assert(keep::localWorld(&player));
        miniGame = true;
        assert(!keep::localWorld(&player));
        miniGame = false;
        cycle(false, false);
    }
    attempts = 0;
    assert(keep::install() && attempts == 8);
    assert(callbacks[0] == (const void *)keep::die && callbacks[1] == (const void *)keep::clientDie);
    assert(callbacks[2] == (const void *)keep::reward && callbacks[3] == (const void *)keep::restore);
    assert(callbacks[4] == (const void *)keep::destroy && callbacks[5] == (const void *)keep::save);
    assert(callbacks[6] == (const void *)keep::load && callbacks[7] == (const void *)keep::hostOption);

    start(false); cycle(false, true);
    assert(uidReads == 0);   // no thread queries outside protected calls
    start(false); nativeKeep = true; cycle(true, false);
    start(); cycle(true, true);
    start(); cycle(true, false);
    start(); local = 0; cycle(false, false);
    start(); miniGame = true; cycle(false, false);
    start(); level.list.push_back(&remote); cycle(false, false);
    start(); roster.push_back(&remote); cycle(false, false);
    start(); player.guest = 1; cycle(false, false);
    start(); server = nullptr; cycle(false, false);
    start(); zm->Server = &remote; cycle(false, false);
    start(); player.world = nullptr; cycle(false, false);
    start(); failThreadId = true; cycle(false, false);

    // A nested query for another entity on the same thread temporarily
    // suspends the override. Queries on other threads cannot remove it.
    start();
    {
        keep::RuleScope active(keep::serverThread, true);
        assert(rule() && keep::reward(&remote, nullptr) == 84 && rule());
        threadId = 3;
        keep::RuleScope unrelated(keep::serverThread, false);
        assert(!rule());
        threadId = 1;
        assert(rule());
    }

    // Unrelated respawns and destructors cannot steal a pending decision.
    start();
    keep::die(&player, &damage);
    GameSharedPtr<Player> old = {&remote, nullptr, nullptr};
    keep::restore(&replacement, &old, false);
    assert(!replacement.total && keep::owner() == &player);
    keep::destroy(&remote);
    assert(keep::owner() == &player);
    keep::destroy(&player);  // quit on death screen, then reuse the address
    old.ptr = &player;
    keep::restore(&replacement, &old, false);
    assert(!keep::owner() && !replacement.total && destroyed == 2);

    // End returns retain their separate native health/food path.
    start();
    player.hp = 5;
    keep::restore(&replacement, &old, true);
    assert(replacement.hp == 5 && replacement.hunger == 3 && replacement.items == player.items);
    assert(!keep::owner() && !drops && !clientDrops);
    testRejoin();
    assert(!valuesAlive);
    std::puts("Keep Inventory OK: 41 slots, XP, toggles, scope, logout, End, 8 hook failures");
}
