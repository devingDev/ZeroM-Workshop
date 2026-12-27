// Minimal host doubles for the engine-owned inventory, game world and
// legacy menu. The milestone code, flags and equipment IDs are production.
#include "../src/machines.h"
#include "../../common/include/container_slots.h"
#include "../../common/include/pipez_api.h"
#include "../src/local_supply.h"
namespace persistence {
struct World { WorkshopMarks milestones; };
static World *active;
static bool ready = true;
}

enum { RUNNING = 1, CHARGING = 2 };
static int items[ITEMS_END];
static int inventoryReads, networkLookups;
static void *itemById(int id)
{
    assert(id >= 0 && id < ITEMS_END);
    if (id == ZM_BLOCK_PIPEZ || (id >= 1020 && id <= 1023)) ++networkLookups;
    return &items[id];
}
static void *ourItem(int id) { return itemById(id); }
static void *oreItem = itemById(ORE_ITEM_ID);
static void *machineItem = itemById(MACHINE_ITEM_ID);
static void *gasItem = itemById(GAS_ITEM_ID);
static void *workshopItem = itemById(WORKSHOP_ITEM_ID);
static Slot inventory[40];
static Slot readSlot(void *c, int index)
{
    assert(index >= 0 && index < (c == inventory ? 40 : 3));
    if (c == inventory) ++inventoryReads;
    return static_cast<Slot *>(c)[index];
}

static void useWorld(void *level) { persistence::active = static_cast<persistence::World *>(level); }
static void *clientLevel;
static bool isClient(void *level) { return !level || level == clientLevel; }
static void *playerLevel(int &, int &, int &) { return persistence::active; }
template<class T> static T field(void *, int) { return inventory; }
static int sizeOfInventory(void *) { return 64; } // deliberately larger than the supported scan
template<class T> static T vslot(void *, int index) { assert(index == C_GET_SIZE); return sizeOfInventory; }
typedef void (*Callback)(void *);
struct Entry { const char *name; Callback func; void *funcArg; bool enabled, isModEntry; };
struct Tab { const char *name; Entry *entries; int entry_count, current_selected_entry; };
static void tell(void *, const char *message) { assert(message && *message); }
static void onServerTick(Callback task, void *arg) { task(arg); }
struct Loader { void *Server; void (*runOnServerTick)(Callback, void *); };
static Loader host = {inventory, onServerTick};
static Loader *zm = &host;
#include "../src/quests.inc"

static void testStorageDiscovery()
{
    persistence::World world = {}, other = {};
    resetWorkshop();
    persistence::active = nullptr;
    storageDiscovery(nullptr, WORKSHOP_GRID_CRAFTED);
    clientLevel = &other;
    storageDiscovery(&other, WORKSHOP_GRID_CRAFTED);
    clientLevel = nullptr;
    host.Server = nullptr;
    storageDiscovery(&other, WORKSHOP_REMOTE_OPENED);
    host.Server = inventory;
    persistence::ready = false;
    storageDiscovery(&other, WORKSHOP_LOADED_DRIVE);
    persistence::ready = true;
    for (int invalid : {-1, 14, 15, 20, 1023}) storageDiscovery(&other, invalid);
    assert(!persistence::active && !other.milestones && !workshopRead(&workshopBook));

    const WorkshopMarks events[] = {
        Q_PIPE, Q_EXTRACT, Q_RF_PIPE, Q_FLUID_PIPE, Q_GAS_PIPE, Q_UNIVERSAL, Q_FILTER, Q_SINK,
        Q_CONTROLLER, Q_CABLE, Q_GRID, Q_IMPORTER, Q_EXPORTER, Q_DRIVE, 0, 0,
        Q_CONTROLLER | Q_GRID, Q_CONTROLLER | Q_GRID | Q_STORAGE_CRAFT,
        Q_CONTROLLER | Q_REMOTE, Q_DRIVE | Q_DISK
    };
    WorkshopItems known(0);
    WorkshopMarks network = 0;
    for (int i = 0; i < int(sizeof events / sizeof *events); ++i) {
        world.milestones = 0;
        resetWorkshop();
        WorkshopMarks item = workshopItemMark({known.pipe, i, 1}, known);
        assert(item == (i < 16 ? events[i] : 0));
        network |= item;
        storageDiscovery(&world, i);
        assert(world.milestones == events[i] && workshopRead(&workshopBook) == events[i]);
        if (events[i]) {
            assert(workshopNotices >= 1 && workshopNotices <= workshopCount);
            workshopNotices = 0;
            uint32_t generation = workshopBook.generation;
            storageDiscovery(&world, i);
            assert(!workshopNotices && workshopBook.generation == generation);
        }
    }
    for (int disk = 0; disk < 4; ++disk)
        assert(workshopItemMark({known.disk[disk], 0, 1, true}, known) == Q_DISK);
    // Pairing and carrying the remote do not earn opening a linked network.
    assert(!workshopItemMark({itemById(1030), 0, 1, true}, known));
    assert(!workshopItemMark({known.pipe, 9, 0}, known));
    assert(!workshopItemMark({known.pipe, -1, 1}, known));
    assert(!workshopItemMark({known.disk[0], 1, 1}, known));

    inventory[0] = {known.pipe, 9, 1};
    inventory[1] = {known.disk[3], 0, 1};
    inventory[39] = {known.pipe, 8, 1};
    inventoryReads = networkLookups = 0;
    checkWorkshop(&other, -1);
    assert(inventoryReads == 40 && networkLookups == 5);
    assert(other.milestones == (Q_CONTROLLER | Q_CABLE | Q_DISK));
    networkLookups = 0;
    checkWorkshop(&other, -1);
    assert(networkLookups == 1);
    other.milestones |= network;
    networkLookups = 0;
    checkWorkshop(&other, -1);
    assert(networkLookups == 0);
    memset(inventory, 0, sizeof inventory);
    storageDiscovery(&other, WORKSHOP_GRID_CRAFTED);
    storageDiscovery(&other, WORKSHOP_REMOTE_OPENED);
    assert(other.milestones == (network | Q_DISK | Q_STORAGE_CRAFT | Q_REMOTE));
    assert(world.milestones == (Q_DRIVE | Q_DISK));
    checkWorkshop(&world, -1);
    assert(workshopRead(&workshopBook) == world.milestones);
    world.milestones = WORKSHOP_ALL & ~(Q_STORAGE_CRAFT | Q_REMOTE | Q_POWER_STEEL);
    inventoryReads = networkLookups = 0;
    checkWorkshop(&world, -1);
    assert(!inventoryReads && !networkLookups);
    assert(workshopRead(&workshopBook) == world.milestones);
    // Keep old progress. W36 lacks the Sink and Cloche. W37 only lacks
    // the Cloche, so discovery must avoid any further registry lookups.
    world.milestones = UINT64_C(0x1fffffffffffffff);
    assert((WORKSHOP_ALL ^ world.milestones) == (Q_SINK | Q_CLOCHE));
    inventory[39] = {known.pipe, 7, 1};
    inventoryReads = networkLookups = 0;
    checkWorkshop(&world, -1);
    assert(inventoryReads == 40 && networkLookups == 1);
    assert(world.milestones == UINT64_C(0x3fffffffffffffff));
    inventory[39] = {workshopItem, V_CLOCHE, 1};
    inventoryReads = networkLookups = 0;
    checkWorkshop(&world, -1);
    assert(inventoryReads == 40 && !networkLookups);
    assert(world.milestones == WORKSHOP_ALL && workshopRead(&workshopBook) == WORKSHOP_ALL);
    inventoryReads = networkLookups = 0;
    checkWorkshop(&world, -1);
    assert(!inventoryReads && !networkLookups);
    memset(inventory, 0, sizeof inventory);
    persistence::active = nullptr;
    puts("PASS  Storage events, 14 placed variants, 4 disk tiers, Grid crafts, Wireless Grid and world isolation");
    puts("PASS  W36 and W37 keep all 61 and 62 previous discoveries, scans stop at 63");
    puts("PASS  Per-scan network lookups 5 then 1 then 0, inventory reads 40 then 0 when only event goals remain");
}

static void testMoreMachines()
{
    persistence::World world = {};
    WorkshopItems known(0);
    const struct { Slot slot; WorkshopMarks mark; } additions[] = {
        {{machineItem, M_SMELT, 1}, Q_SMELTER},
        {{ourItem(SPEED_UPGRADE), 0, 1}, Q_SPEED},
        {{ourItem(ENERGY_UPGRADE), 0, 1}, Q_ENERGY},
        {{ourItem(ADVANCED_CIRCUIT), 0, 1}, Q_ADV_CIRCUIT},
        {{ourItem(CONFIGURATOR), 0, 1}, Q_WRENCH},
        {{machineItem, M_BIO, 1}, Q_BIO_GEN},
        {{gasItem, M_PRC - M_GAS, 1}, Q_REACTION},
        {{gasItem, M_FLUID_TANK - M_GAS, 1}, Q_WATER_TANK},
        {{gasItem, M_CHEM_TANK - M_GAS, 1}, Q_GAS_TANK},
        {{gasItem, M_DISSOLVE - M_GAS, 1}, Q_DISSOLVE},
        {{gasItem, M_WASH - M_GAS, 1}, Q_WASHER},
        {{workshopItem, V_CLOCHE, 1}, Q_CLOCHE},
        {{oreItem, V_CASING, 6}, Q_REACTOR_SHELL},
        {{oreItem, V_OSMIUM_BLOCK, 1}, Q_OSMIUM_BLOCK},
        {{ourItem(STEEL_CASING), 0, 1}, Q_STEEL_CASING}
    };
    WorkshopMarks found = 0;
    int i = 0;
    for (const auto &entry : additions) {
        assert(workshopItemMark(entry.slot, known) == entry.mark);
        inventory[i++] = entry.slot;
        found |= entry.mark;
    }
    checkWorkshop(&world, -1);
    assert(world.milestones == found && workshopRead(&workshopBook) == found);
    assert(!workshopItemMark({oreItem, V_URANIUM, 1}, known));
    assert(!workshopItemMark({gasItem, 16, 1}, known));
    assert(!workshopItemMark({machineItem, -1, 1}, known));
    assert(!workshopItemMark({workshopItem, 1, 1}, known));
    assert(!workshopItemMark({workshopItem, V_CLOCHE + 1, 1}, known));
    assert(!workshopItemMark({gasItem, M_GAS - M_GAS, 1}, known));
    memset(inventory, 0, sizeof inventory);
    world.milestones = 0;
    checkWorkshop(&world, M_FLUID_TANK);
    checkWorkshop(&world, M_CHEM_TANK);
    assert(world.milestones == (Q_WATER_TANK | Q_GAS_TANK));
    checkWorkshop(&world, M_CLOCHE);
    assert(world.milestones == (Q_WATER_TANK | Q_GAS_TANK | Q_CLOCHE));
    Upgrades u = {};
    Slot c[3] = {};
    world.milestones = 0;
    recordWorkshopWork(M_BIO, u, c);
    recordWorkshopWork(M_GENERATOR, u, c);
    assert(world.milestones == Q_CONTROLLER);
    u.rate = 50;
    recordWorkshopWork(M_BIO, u, c);
    recordWorkshopWork(M_GENERATOR, u, c);
    assert(world.milestones == (Q_CONTROLLER | Q_BIO_GEN | Q_HEAT));
    u.status = RUNNING;
    recordWorkshopWork(M_CLOCHE, u, c, false);
    recordWorkshopWork(M_PRC, u, c);
    recordWorkshopWork(M_DISSOLVE, u, c);
    recordWorkshopWork(M_WASH, u, c);
    recordWorkshopOutput(M_SMELT, ourItem(STEEL_INGOT), 0, 1);
    assert(world.milestones == (Q_CONTROLLER | Q_BIO_GEN | Q_HEAT | Q_REACTION | Q_SUBSTRATE |
                                Q_DISSOLVE | Q_WASHER | Q_SMELTER | Q_STEEL | Q_CLOCHE));
    assert(!workshopItemMark({ourItem(STEEL_DUST), 0, 1}, known));
    recordWorkshopOutput(M_CRUSH, ourItem(STEEL_DUST), 0, 1);
    recordWorkshopOutput(M_INFUSE, ourItem(ENRICHED_IRON), 0, 1);
    assert(!(world.milestones & Q_POWER_STEEL));
    recordWorkshopOutput(M_INFUSE, ourItem(STEEL_DUST), 0, 1);
    assert((world.milestones & (Q_INFUSER | Q_POWER_STEEL)) == (Q_INFUSER | Q_POWER_STEEL));
    puts("PASS  Casing and osmium block from inventory, Carbon only after a second infusion");
    persistence::active = nullptr;
    puts("PASS  Extra machine and material discoveries from inventory, machine screens and production");
}

static void testTracking()
{
    testStorageDiscovery();
    testMoreMachines();
    resetWorkshop();
    persistence::World first = {}, next = {};
    WorkshopItems known(0);
    void *pipe = known.pipe;
    Slot samples[] = {
        {workshopItem, 0, 1}, {ourItem(STEEL_INGOT), 0, 1}, {machineItem, M_GENERATOR, 1},
        {machineItem, M_INFUSE, 1}, {ourItem(BASIC_CIRCUIT), 0, 1}, {machineItem, M_ENRICH, 1},
        {ourItem(BIO_FUEL), 0, 1}, {machineItem, M_SEPARATOR, 1}, {ourItem(SUBSTRATE), 0, 1},
        {gasItem, M_BUILDER - M_GAS, 1}, {ourItem(OSMIUM_CLUMP), 0, 1}, {ourItem(OSMIUM_SHARD), 0, 1},
        {ourItem(OSMIUM_CRYSTAL), 0, 1}, {gasItem, M_REACTOR - M_GAS, 1}, {ourItem(DECAY_CORE), 0, 1}
    };
    static_assert(sizeof samples / sizeof *samples == 15, "v32 slot milestones");
    for (int i = 0; i < 15; ++i) {
        assert(workshopItemMark(samples[i], known) == 1u << i);
        inventory[i] = samples[i];
    }
    for (int i = 0; i < 6; ++i) inventory[15 + i] = {ourItem(MEKA_HELM + i), 100, 1};
    checkWorkshop(&first, -1);
    assert(first.milestones == 0x1fffff && workshopRead(&workshopBook) == 0x1fffffu);
    assert(workshopItemMark({pipe, 9, 1}, known) == Q_CABLE);
    assert(!workshopItemMark({ourItem(BIO_FUEL), 1, 1}, known));
    inventory[21] = {pipe, 8, 1};
    inventory[22] = {pipe, 10, 1};
    inventory[39] = {ourItem(GRAVITY_UNIT), 640, 1};
    discover(nullptr);
    assert(workshopRead(&workshopBook) == (0x1fffffu | Q_CONTROLLER | Q_GRID | Q_GRAVITY));
    memset(inventory, 0, sizeof inventory);

    // A fresh world cannot inherit discoveries from the previous one.
    checkWorkshop(&next, -1);
    assert(!workshopRead(&workshopBook));
    Slot c[3] = {};
    Upgrades u = {};
    // RF and gas can work without a Storage Controller. Credit only the
    // jobs that actually ran on those lines.
    Upgrades cube = {};
    supply::Exchange tx = {};
    assert(tx.useCube(M_CUBE, cube, nullptr));
    auto *line = tx.start(nullptr, 0);
    assert(line && !tx.charging());
    recordWorkshopWork(M_GENERATOR, u, c, false, tx.charging());
    assert(!workshopRead(&workshopBook));
    // The first Heat Generator exchange is below one whole energy packet.
    // Credit the cube even when only its fractional charge increases.
    u.rate = GEN_JOULES_PER_TICK;
    line->energy += u.rate * IO_DELAY;
    assert(tx.charging());
    recordWorkshopWork(M_GENERATOR, u, c, false, tx.charging());
    tx.finish();
    assert(!tx.charging() && !cube.work && cube.cubeRemainder == u.rate * IO_DELAY);
    assert(workshopRead(&workshopBook) == (Q_HEAT | Q_CHARGE));
    u.rate = 100;
    line->energy -= u.rate * IO_DELAY;
    assert(!tx.charging());
    recordWorkshopWork(M_SEPARATOR, u, c, false, tx.charging());
    tx.finish();
    assert(workshopRead(&workshopBook) == (Q_HEAT | Q_CHARGE | Q_SEPARATOR));
    recordWorkshopWork(M_SEPARATOR, u, c, true);
    assert(workshopRead(&workshopBook) == (Q_HEAT | Q_CHARGE | Q_SEPARATOR | Q_CONTROLLER));
    puts("PASS  Direct generator charges a cube and runs a Separator without crediting a controller");
    u = {};
    next.milestones = 0;
    checkWorkshop(&next, -1);
    recordWorkshopWork(M_REACTOR, u, c);
    assert(workshopRead(&workshopBook) == Q_CONTROLLER);
    u.status = RUNNING;
    u.work = 1;
    recordWorkshopWork(M_REACTOR, u, c);
    recordWorkshopWork(M_BARREL, u, c);
    assert(workshopRead(&workshopBook) == (Q_CONTROLLER | Q_REACTOR));
    u.work = 0;
    recordWorkshopWork(M_REACTOR, u, c);
    recordWorkshopWork(M_BARREL, u, c);
    assert(workshopRead(&workshopBook) == (Q_CONTROLLER | Q_REACTOR | Q_BURN | Q_CORE));
    c[SLOT_OUT] = {ourItem(COAL_COKE), 0, 1};
    recordWorkshopWork(M_OVEN, u, c);
    assert(!(workshopRead(&workshopBook) & Q_STEEL));
    c[SLOT_OUT] = {ourItem(STEEL_INGOT), 0, 1};
    recordWorkshopWork(M_OVEN, u, c);
    assert((workshopRead(&workshopBook) & (Q_OVEN | Q_STEEL)) == (Q_OVEN | Q_STEEL));

    recordWorkshopOutput(M_ENRICH, ourItem(IRON_DUST), 0, 1);
    assert(!(workshopRead(&workshopBook) & Q_DOUBLE));
    recordWorkshopOutput(M_FACTORY, ourItem(OSMIUM_DUST), 0, 2);
    assert((workshopRead(&workshopBook) & (Q_FACTORY | Q_ENRICH | Q_DOUBLE)) == (Q_FACTORY | Q_ENRICH | Q_DOUBLE));
    recordWorkshopOutput(M_FACTORY + 3, ourItem(BIO_FUEL), 0, 4);
    recordWorkshopOutput(M_INFUSE, ourItem(BASIC_CIRCUIT), 0, 1);
    assert((workshopRead(&workshopBook) & (Q_BIO | Q_CIRCUIT)) == (Q_BIO | Q_CIRCUIT));
    recordWorkshopWork(M_BUILDER, u, c);
    recordWorkshopWork(M_PRC, u, c);
    recordWorkshopWork(M_GAS, u, c);
    assert(!(workshopRead(&workshopBook) & Q_GAS_POWER));
    u.rate = 100;
    recordWorkshopWork(M_GAS, u, c);
    recordWorkshopWork(M_SEPARATOR, u, c);
    c[SLOT_OUT] = {ourItem(IRON_DUST), 0, 1};
    recordWorkshopWork(M_PURIFY, u, c);
    assert(!(workshopRead(&workshopBook) & Q_CLUMP));
    c[SLOT_OUT] = {ourItem(OSMIUM_CLUMP), 0, 3};
    recordWorkshopWork(M_PURIFY, u, c);
    c[SLOT_OUT] = {ourItem(OSMIUM_SHARD), 0, 4};
    recordWorkshopWork(M_INJECT, u, c);
    c[SLOT_OUT] = {ourItem(OSMIUM_CRYSTAL), 0, 1};
    recordWorkshopWork(M_CRYSTAL, u, c);
    u.status = CHARGING;
    recordWorkshopWork(M_CUBE, u, c);
    creditWorkshop(Q_FLIGHT);
    uint32_t expected = Q_SUBSTRATE | Q_GAS_POWER | Q_SEPARATOR | Q_BUILDER | Q_DIG | Q_CHARGE |
                        Q_CLUMP | Q_SHARD | Q_CRYSTAL | Q_FLIGHT;
    assert((workshopRead(&workshopBook) & expected) == expected);
    checkWorkshop(&first, -1);
    creditWorkshop(next.milestones & UINT32_MAX);
    assert(first.milestones == 0x7fffffff && workshopRead(&workshopBook) == 0x7fffffffu);
    creditWorkshop(Q_WIRELESS);
    assert(first.milestones == 0xffffffffu && workshopRead(&workshopBook) == 0xffffffffu);
    persistence::active = nullptr;
    Tab legacy = {};
    setupQuests(legacy);
    assert(legacy.entry_count == 17);
    for (int i = 0; i < legacy.entry_count; ++i) {
        Entry &e = legacy.entries[i];
        auto *q = static_cast<const WorkshopQuest *>(e.funcArg);
        assert(q && q->marks == (i == 15 ? Q_SUIT : i == 16 ? Q_TOOLS : 1u << i));
        e.func(e.funcArg);
    }
}
