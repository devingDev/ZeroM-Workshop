// Shared doubles for game-owned objects. Both the standalone adapter
// tests and the controller integration test run the production server code.
using ZeroMTask = void (*)(void *);
#include "../../ZeroM-base/include/task_queue.h"
static TaskSlot tasks[4];
static TaskQueue queue = TASK_QUEUE_INIT(tasks);
static int submit(ZeroMTask task, void *arg) { return taskSubmit(&queue,task,arg); }

struct Slot { void *item; int aux, count; bool tagged; };
struct Reference { Slot value; int users; };
struct SharedPtr { Reference *p; };
struct Inventory {
    SharedPtr items[40];
    int size, changed;
} inventory;
struct ServerPlayer {
    bool dead, sleeping, spectator, creative;
    bool isCreative() const { return creative; }
    bool isAlive() const { return !dead; }
    bool isSleeping() const { return sleeping; }
    bool isSpectator() const { return spectator; }
} local, other;
struct Level {
    std::vector<ServerPlayer *> list;
    std::vector<ServerPlayer *> &players() { return list; }
} world;
namespace persistence { static bool ready; }
struct Loader {
    void *Server, *Player;
    int (*runOnServerTick)(ZeroMTask,void *);
} loader = {&local, &local, submit};
static Loader *zm = &loader;
static int registry[2048], absent, allocations, sets, writes, clears, checks;
static int failAlloc, failWrite, alive, reads;
static bool haveInventory, client;
static int itemIdOf(void *item) { return item ? *static_cast<int *>(item) : -1; }
static void *itemById(int id)
{
    assert(id > 0 && id < 2048);
    registry[id] = id;
    return id == absent ? nullptr : &registry[id];
}
static int maxStackOf(void *item)
{
    assert(item);
    int id = itemIdOf(item);
    return (id >= 1020 && id <= 1023) || id == 1030 || id == 1016 || id == 1017 || id == 1018 || id == 1151 || (id >= 276 && id <= 279) ||
           (id >= 310 && id <= 313) || id == 1140 || id == 443 || id == 1386 || (id >= 1144 && (id < 1380 || id > 1382) && id != 1456) ? 1 : 64;
}
static SharedPtr sharedStack(void *item, int n, int aux)
{
    if (++allocations == failAlloc) return {};
    assert(n > 0 && n <= 64 && item);
    ++alive;
    return {new Reference{{item,aux,n,false},1}};
}
static void release(SharedPtr &p)
{
    if (p.p) {
        assert(p.p->users > 0);
        if (!--p.p->users) { delete p.p; --alive; }
        p.p = nullptr;
    }
}
static SharedPtr copy(SharedPtr p)
{
    if (p.p) ++p.p->users;
    return p;
}
static int &stackCount(const SharedPtr &p) { return p.p->value.count; }
static std::vector<Slot> shelfThings;
static SharedPtr shelfStack(int i)
{
    if (i < 0 || i >= int(shelfThings.size())) return {};
    SharedPtr made = sharedStack(shelfThings[i].item,1,shelfThings[i].aux);
    if (made.p) made.p->value.tagged = shelfThings[i].tagged;
    return made;
}
static Slot stackView(const SharedPtr &p) { return p.p ? p.p->value : Slot{}; }
static void get(SharedPtr *out, void *c, unsigned slot)
{
    // The four armour slots are deliberately inaccessible through this adapter.
    assert(c == &inventory && slot < 36 && !out->p);
    ++reads;
    *out = copy(inventory.items[slot]);
}
static Slot readSlot(void *c, int i)
{
    SharedPtr p = {};
    get(&p,c,i);
    Slot result = stackView(p);
    release(p);
    return result;
}
static void removeWhole(SharedPtr *out, void *c, unsigned slot)
{
    assert(c == &inventory && slot < 36 && !out->p);
    ++clears;
    if (++writes == failWrite) return;
    *out = inventory.items[slot];
    inventory.items[slot] = {};
}
static void set(void *c, unsigned slot, SharedPtr *p)
{
    assert(c == &inventory && slot < 36 && p->p && p->p->users);
    ++sets;
    if (++writes == failWrite) return;
    SharedPtr next = copy(*p);
    release(inventory.items[slot]);
    inventory.items[slot] = next;
}
static int sizeOfInventory(void *c) { assert(c == &inventory); return inventory.size; }
static void dirty(void *c) { assert(c == &inventory); ++inventory.changed; }
static bool isClient(void *level) { return !level || client; }
static void *playerLevel(int &x, int &y, int &z)
{
    x = -1; y = 64; z = 15;
    return &world;
}
static void checkWorkshop(void *level, int machine)
{
    assert(level == &world && machine == -1 && inventory.changed > 0);
    ++checks;
}
template<class T> static T field(void *obj, int offset)
{
    assert(obj == &local && offset == 0x60C);
    return haveInventory ? &inventory : nullptr;
}
template<class T> static T vslot(void *obj, int slot)
{
    void *fn = nullptr;
    assert(obj == &inventory);
    switch (slot) {
    case 6: fn = reinterpret_cast<void *>(sizeOfInventory); break;
    case 8: fn = reinterpret_cast<void *>(get); break;
    case 10: fn = reinterpret_cast<void *>(removeWhole); break;
    case 11: fn = reinterpret_cast<void *>(set); break;
    case 13: fn = reinterpret_cast<void *>(dirty); break;
    default: assert(false);
    }
    return reinterpret_cast<T>(fn);
}
// The shared harness also has a tracking-only inventory. Bind these
// container calls here.
template<class T> static T vslot(void *obj, ContainerSlot slot)
{
    return vslot<T>(obj,int(slot));
}

// Pipez owns its container and disk rollback tests. This double checks the
// server API boundary, including the precise debit requested by Quick Craft.
struct StoreFixture {
    PipezStorageApi api;
    PipeCraftItem slots[12];
    int used, quotes, spends, rejects;
    bool connected, installed;
    int &count(int id, int aux)
    {
        for (int i=0; i<used; ++i)
            if (slots[i].id == id && slots[i].aux == aux) return slots[i].count;
        assert(used < 12);
        slots[used] = {id,aux,0};
        return slots[used++].count;
    }
} network;
static int quoteStock(void *level, int x, int y, int z, int *ctrl, PipeCraftItem *items, int n)
{
    assert(level == &world && x == -1 && y == 64 && z == 15 && n > 0 && n <= PIPE_CRAFT_KEYS);
    ++network.quotes;
    if (!network.connected) return 0;
    ctrl[0] = 1; ctrl[1] = 63; ctrl[2] = 17;
    for (int i=0; i<n; ++i) {
        auto &key = items[i];
        assert(key.id > 0 && key.aux >= 0 && !key.count);
        for (int k=0; k<i; ++k)
            assert(key.id != items[k].id || key.aux != items[k].aux);
        for (int k=0; k<network.used; ++k)
            if (key.id == network.slots[k].id && key.aux == network.slots[k].aux)
                key.count = network.slots[k].count;
    }
    return 1;
}
static int spendStock(void *level, const int *ctrl, const PipeCraftItem *items, int n,
                      int (*deliver)(void *), void *context)
{
    assert(network.connected && level == &world && ctrl[0] == 1 && ctrl[1] == 63 && ctrl[2] == 17);
    assert(n > 0 && n <= 9 && network.quotes > network.spends);
    ++network.spends;
    if (network.rejects) return network.rejects == 1 ? 0 : -1;
    int total = 0;
    for (int i=0; i<n; ++i) {
        const auto &s = items[i];
        int &available = network.count(s.id,s.aux);
        assert(s.count > 0 && s.count <= available);
        for (int j=0; j<i; ++j) assert(s.id != items[j].id || s.aux != items[j].aux);
        available -= s.count;
        total += s.count;
    }
    assert(total <= 9);
    int status = deliver(context);
    if (status != 1)
        for (int i=0; i<n; ++i) network.count(items[i].id,items[i].aux) += items[i].count;
    return status;
}
static const PipezStorageApi *storage() { return network.installed ? &network.api : nullptr; }

static WorkshopRecipes recipeBook;
#define LOG(...) do { if (false) std::printf(__VA_ARGS__); } while (false)
static const char *workText(int) { return "Idle"; }
#include "../src/quick_craft.inc"
static int orders, ordersDone;
namespace autocraft {
static void toggle(int, void *, const int *) { ++orders; }
static void finished(int) { ++ordersDone; }
}
#undef LOG
using namespace quickCraft;
using Contents = std::array<Stack,SLOTS>;
static Contents contents()
{
    Contents items;
    for (int i=0; i<SLOTS; ++i) items[i] = describe(readSlot(&inventory,i));
    return items;
}
static void soleOwner()
{
    int used = 0;
    for (auto &p : inventory.items) if (p.p) {
        assert(p.p->users == 1);
        ++used;
    }
    assert(alive == used);
}
static void reset(int recipe, int times = 1)
{
    soleOwner();
    for (auto &p : inventory.items) release(p);
    assert(!alive && queue.head == queue.tail);
    quickCraft::cancel();
    inventory = {};
    inventory.size = 40;
    local = {};
    world.list = {&local};
    zm->Player = zm->Server = &local;
    absent = failAlloc = failWrite = checks = 0;
    haveInventory = persistence::ready = true;
    network = {};
    network.installed = true;
    network.api.version = 6;
    network.api.craftStock = quoteStock;
    network.api.craftSpend = spendStock;
    client = false;
    RecipeList list = recipeList(&recipeBook.recipes[recipe]);
    for (int row=0; row<list.size; ++row) {
        const auto &item = recipeBook.items[list.item[row]];
        void *type = itemById(item.id);
        if (maxStackOf(type) == 1) {
            for (int n=0; n<times*list.count[row]; ++n)
                inventory.items[35-row-n*RECIPE_KINDS] = sharedStack(type,1,workshopAux(&item));
        } else inventory.items[35-row] = sharedStack(type,times*list.count[row],workshopAux(&item));
    }
    allocations = writes = 0;
}
static BenchStatus call(int index, BenchAction action = BENCH_CRAFT)
{
    bench.request(index,action);
    taskRunBatch(&queue);
    soleOwner();
    return benchStatus(bench.reply,index);
}
