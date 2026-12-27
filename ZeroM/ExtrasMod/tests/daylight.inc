// Exercise the real Extras entries and loader queues, with stand-ins for
// the server player, native LevelData calls and preferences file.
namespace daylightTests {
using ZeroMTask = void (*)(void *);
#include "../../ZeroM-base/include/task_queue.h"
using Task = ZeroMTask;
struct Work {
    TaskSlot slots[2];
    TaskQueue queue = TASK_QUEUE_INIT(slots);
    int post(Task f, void *p) { return taskSubmit(&queue,f,p); }
    bool empty() const { return queue.head == queue.tail; }
    void fill() {
        while (post([](void *) {},nullptr) == 0) {}
    }
    void run() {
        assert(!empty());
        taskRunBatch(&queue);
    }
};
static Work mainQueue, serverQueue;
static Task tick, night;
static bool serverThread;
static int saves, writes;
static char disk[640];
static void saveSettings()
{
    assert(!serverThread && formatSettings(disk,sizeof disk) > 0);
    ++saves;
}

struct Level;
struct ServerPlayer {
    Level *world;
    int dimension;
    Level *getLevel() { return world; }
};
struct Level {
    uint8_t client;
    struct Residents {
        int count;
        ServerPlayer *owner;
        int size() const { return count; }
        ServerPlayer *operator[](int i) const { assert(i == 0 && count == 1); return owner; }
    } list;
    Residents &players() { return list; }
};
namespace zitems {
template<class T> static T &field(void *object, unsigned offset)
{
    if (offset == 0x248) return reinterpret_cast<T &>(static_cast<ServerPlayer *>(object)->dimension);
    assert(offset == 0x170);
    return reinterpret_cast<T &>(static_cast<Level *>(object)->client);
}
}

static int registration(const char *name, void *service)
{
    assert(service);
    if (!std::strcmp(name,"extras.daylight.v1")) tick = reinterpret_cast<Task>(service);
    else if (!std::strcmp(name,"extras.night.v1")) night = reinterpret_cast<Task>(service);
    else assert(false);
    return 0;
}
struct Loader {
    void *Server, *Player;
    unsigned apiVersion, gameTextBase, gameDataBase;
    int (*registerService)(const char *,void *);
    int (*runOnMainThread)(Task,void *);
    int (*runOnServerTick)(Task,void *);
};
static Loader *zm;
namespace keepInventory {
static bool remote, miniGame;
static bool localWorld(ServerPlayer *player)
{
    const auto &list = player->getLevel()->players();
    return !remote && !miniGame && list.size() == 1 && list[0] == player;
}
}
namespace foodInfo { static int ticks; static void tick(void *) { ++ticks; } }
struct Entry { char *name; Task func; void *funcArg; };
struct Tab { char *name; Entry *entries; int entry_count, current_selected_entry; };
static int64_t sun, simulation;
static bool loaded, forceUpdate;
namespace daylight {
using ::daylight::Change;
static int64_t ticks(void *data) { assert(data == &sun); return simulation; }
static int64_t day(void *data) { assert(data == &sun); return sun; }
static void forceDayTime(void *level, int64_t target)
{
    assert(level == static_cast<ServerPlayer *>(zm->Server)->getLevel());
    sun = target;
    forceUpdate = true;
    ++writes;
}
static bool set(uintptr_t text, uintptr_t data, bool midnight, Change &change)
{
    assert(serverThread && text == 1 && data == 2);
    if (!loaded) return false;
    auto *level = static_cast<ServerPlayer *>(zm->Server)->getLevel();
    ::daylight::Clock clock = {level,&sun,ticks,day,forceDayTime};
    bool ok = clock.set(midnight,change);
    assert(change.tickDelta == 0 && change.after == sun%24000);
    return ok;
}
}
#define LOG(...) ((void)0)
namespace volumes { static int opened, filled; static void open(void *) { ++opened; } static void fillPage() { ++filled; } }
#include "../src/extras_menu.inc"
namespace alwaysDay { static void napTick(void *) {} }   // nap.inc has its own test and the Vita
#undef LOG

static void press(int i)
{
    const auto &entry = tabs[0].entries[i];
    assert(!serverThread && entry.func);
    entry.func(entry.funcArg);
}
static void step()
{
    serverThread = true;
    tick(zm->Server);
    if (!serverQueue.empty()) serverQueue.run();
    serverThread = false;
}

static void checkSync(bool cycle)
{
    // MinecraftServer::tick tests Cycle || ShouldForceTimeUpdate every
    // 20 game ticks. Only the second condition consumes the dirty flag.
    forceUpdate = false;
    sun = 18000;
    int64_t clientSun = sun, start = simulation;
    int initial = writes, broadcasts = 0;
    for (int i=1; i<=24000; ++i) {
        ++simulation;
        if (i%20 == 0 && (cycle || forceUpdate)) {
            if (!cycle) forceUpdate = false;
            clientSun = sun;
            ++broadcasts;
        }
        if (cycle) ++sun;
        step();
        assert(sun == 6000);
        if (i >= 20) assert(clientSun == 6000);
    }
    assert(simulation == start+24000);
    assert(broadcasts == (cycle ? 1200 : 1));
    assert(writes-initial == (cycle ? 24000 : 1));
}

static void run()
{
    Level world = {};
    ServerPlayer player = {&world,0}, other = {&world,0};
    world.list = {1,&player};
    Loader loader = {&player,&world,8,1,2,registration,
        [](Task f,void *arg) { return mainQueue.post(f,arg); },
        [](Task f,void *arg) { return serverQueue.post(f,arg); }};
    zm = &loader;
    assert(!alwaysDay::install() && !tick && !night);
    loader.apiVersion = 9;
    assert(alwaysDay::install() && tick && night);
    fillMenu();
    const char *names[] = {"Skip PSN notice: ON","Skip autosave notice: ON","Set day  (noon)",
        "Set night  (midnight)","Auto sprint: ON","Auto jump: OFF","Tree felling: ON",
        "Keep Inventory: OFF","Always Day: OFF","Sort with R: ON","Vein mining: ON",
        "Item magnet: OFF","Food info: ON","Minimap: OFF","Skip hidden land: ON",
        "Suit night vision: ON","Suit speed and step: ON","Harvest crops: ON",
        "Refill hand: ON","Map info line: ON","Spawn check: OFF","Strange dreams: ON",
        "Torch from pickaxe: ON","Item wheel: ON","Put away with L: ON","Quick eat: ON","Steadier aim: ON","Tool warning: ON","Sound volumes"};
    static_assert(sizeof names / sizeof names[0] == NUM_FEATURES + 3,"Every Extras entry is named here");
    assert(tabs[0].entry_count == NUM_FEATURES + 3 && volumes::filled == 1);
    for (int i=0; i<NUM_FEATURES+3; ++i) {
        assert(!std::strcmp(entries[i].name,names[i]));
        if (i == 2 || i == 3) continue;
        if (i == NUM_FEATURES + 2) {
            entries[i].func(entries[i].funcArg);
            assert(volumes::opened == 1);
            continue;
        }
        press(i);
        mainQueue.run();
        assert(std::strcmp(entries[i].name,names[i]));
        press(i);
        mainQueue.run();
        assert(!std::strcmp(entries[i].name,names[i]));
    }
    loaded = true;
    sun = 18000;
    step();
    assert(!writes && sun == 18000);
    press(7);
    mainQueue.run();
    press(8);
    mainQueue.run();
    assert(std::strstr(disk,"Keep Inventory=1\nAlways Day=1\n"));
    int initial = saves;
    for (int64_t day : {-3LL,0LL,17LL,1000000000LL}) {
        sun = day*24000 + 18000;
        for (int t=0; t<24000; ++t) {
            step();
            assert(sun == day*24000+6000);
            ++sun; // native daytime advance, independent from the simulation
        }
    }
    assert(writes == 96000 && saves == initial && mainQueue.empty() && serverQueue.empty());
    checkSync(true);
    checkSync(false);
    std::puts("PASS  48,000 ticks, native cycle on/off, 1,200 normal syncs or one forced update");
    press(2);
    step();
    assert(featureEnabled(F_ALWAYS_DAY) && sun%24000 == 6000 && !forceUpdate);

    // Neither a queued button press nor the automatic callback may change
    // another session, the Nether, the End or a world with guests.
    int before = writes;
    press(3);
    loader.Server = &other;
    step();
    loader.Server = &player;
    for (int dimension : {-1,1}) {
        player.dimension = dimension;
        press(3);
        step();
    }
    player.dimension = 0;
    keepInventory::remote = true; step(); keepInventory::remote = false;
    keepInventory::miniGame = true; step(); keepInventory::miniGame = false;
    world.client = 1; step(); world.client = 0;
    world.list.count = 2; step(); world.list.count = 1;
    loader.Player = nullptr; step(); loader.Player = &world;
    player.world = nullptr; step(); player.world = &world;
    loaded = false; press(3); step(); loaded = true;
    serverQueue.fill(); press(3); serverQueue.run();
    assert(serverQueue.empty() && writes == before && featureEnabled(F_ALWAYS_DAY));

    mainQueue.fill();
    press(3);
    step();
    assert(!featureEnabled(F_ALWAYS_DAY) && sun%24000 == 18000 && saves == initial && forceUpdate);
    mainQueue.run();
    step();
    mainQueue.run();
    assert(saves == initial+1 && std::strstr(disk,"Keep Inventory=1\nAlways Day=0\n"));
    assert(!std::strcmp(entries[8].name,names[8]));
    press(2);
    step();
    assert(sun%24000 == 6000 && !featureEnabled(F_ALWAYS_DAY));
    press(8);
    mainQueue.run();
    serverThread = true;
    night(nullptr);
    night(nullptr); // repeated dev command, only one write
    serverThread = false;
    mainQueue.run();
    assert(!featureEnabled(F_ALWAYS_DAY) && saves == initial+3);
    press(7);
    press(8);
    mainQueue.run();
    // A delayed night save cannot undo a more recent choice. Always Day
    // must keep working when Keep Inventory is off.
    mainQueue.fill();
    press(3);
    step();
    mainQueue.run();
    press(8);
    step();
    mainQueue.run();
    step();
    assert(sun%24000 == 6000 && std::strstr(disk,"Keep Inventory=0\nAlways Day=1\n"));
    press(8);
    mainQueue.run();
    assert(foodInfo::ticks > 96000);
    zm = nullptr;
    std::printf("PASS  %d Extras entries, 96,000 noon checks, solo overworld only, menu and dev night, deferred saves\n",NUM_FEATURES + 2);
}
} // namespace daylightTests
