#pragma once
#include <stdint.h>

// ---- ids ----
#include "../../common/include/zerom_blocks.h"
#include "../../common/include/workshop_resources.h"
#include "../../common/include/reactor_shell.h"
static const int ORE_BLOCK_ID = ZM_BLOCK_ORES, MACHINE_BLOCK_ID = ZM_BLOCK_MACHINES, GAS_BLOCK_ID = ZM_BLOCK_INDUSTRY;    // reserved families in zerom_blocks.h
static const int ORE_ITEM_ID = ORE_BLOCK_ID + 0x300, MACHINE_ITEM_ID = MACHINE_BLOCK_ID + 0x300, GAS_ITEM_ID = GAS_BLOCK_ID + 0x300;   // 1048, 1049, 1050
static const int WORKSHOP_ITEM_ID = ZM_BLOCK_WORKSHOP + 0x300;
enum OreVariant { V_ORE = 0, V_OSMIUM_BLOCK = 1, V_CASING = 2, V_URANIUM = 3, V_STEEL_BLOCK = 4, V_TITANIUM_BLOCK = 5, V_MELT_BRICK = 11 /* 9, 10 and 12 to 14: in a reactor or Big Smeltery */, V_OVEN_BRICK = 6 /* 7 and 8: in an oven, see common/include/reactor_shell.h */ };
// Workshop variants 1..4 are the mouth of the big Coke Oven. Their sprites are casing textures for the machine banks.
enum WorkshopVariant { V_OVEN = 0, V_CLOCHE = 5, V_FARM = 6, V_GRAVE = 7, V_SOLAR = 8, V_STAR = 9, V_DRILL = 10, V_SOLAR2 = 11, V_SOLAR3 = 12, V_SOLAR4 = 13, V_FOUNDRY = 14 };
enum MachineType { M_ENRICH = 0, M_CRUSH = 1, M_SMELT = 2, M_GENERATOR = 3, M_INFUSE = 4,
                   M_FACTORY = 5,   // 5..13 = 5 + base * 3 + tier: Enriching / Crushing / Smelting, 3 / 5 / 7 lanes
                   M_BIO = 14,      // Bio-Generator
                   M_SEPARATOR = 15, M_GAS = 16, M_REACTOR, M_BUILDER, M_BARREL,
                   M_CUBE, M_ADV_CUBE, M_ELITE_CUBE, M_ULT_CUBE, M_PURIFY, M_INJECT, M_DISSOLVE, M_WASH, M_CRYSTAL,
                   M_PRC, M_FLUID_TANK, M_CHEM_TANK, M_OVEN, M_CLOCHE, M_FARM,
                   NUM_MACHINES,
                   M_GRAVE = NUM_MACHINES, M_SOLAR, M_STAR, M_DRILL, M_FOUNDRY };   // block entities of ours, but no machines: a gravestone, the solar panels, the drill and the Big Smeltery
static bool isCube(int t) { return t >= M_CUBE && t <= M_ULT_CUBE; }
static bool chemical(int t) { return t >= M_PURIFY && t <= M_CRYSTAL; }
static_assert(M_OVEN - M_GAS == 16, "block 282 variants");
static bool isGenerator(int t) { return t == M_GENERATOR || t == M_BIO || t == M_GAS; }
static bool usesGas(int t) { return t == M_SEPARATOR || t == M_GAS; }
static bool industrial(int t) { return t >= M_REACTOR && t < NUM_MACHINES; }
static bool networkBar(int t) { return isGenerator(t) || t == M_SEPARATOR || industrial(t); }
// One fuel burns for 30 seconds: 1,920,000 FE, a bucket of water, a waste for every 320,000 FE.
static const int REACTOR_J = 8000, REACTOR_CYCLES = 60, REACTOR_WASTE = 10, REACTOR_SIP = 3, REACTOR_WATER = 50;
static_assert(REACTOR_CYCLES / REACTOR_SIP * REACTOR_WATER == 1000 && REACTOR_CYCLES % REACTOR_WASTE == 0, "a bucket and whole wastes per fuel");
static const int BUILDER_COST = 3000, BUILDER_BLOCKS = 2;      // J per block, blocks per exchange
static const int QUARRY_SIDE = 7, QUARRY_LAYER = QUARRY_SIDE * QUARRY_SIDE, DECAY_CYCLES = 120;
static constexpr int cubeCapacity(int type) { return 160 << (2 * (type - M_CUBE)); } // kFE
static_assert(cubeCapacity(M_ULT_CUBE) <= 255 * QUARRY_LAYER, "cube charge exceeds save range");
static const int WATER = 9, FLOWING_WATER = 8, BUCKET = 325, WATER_BUCKET = 326;
static const int GAS_CAPACITY = 8000, WATER_CAPACITY = 1000;
static const int NUM_FACTORIES = 9, MAX_LANES = 7;
static bool isFactory(int t) { return t >= M_FACTORY && t < M_FACTORY + NUM_FACTORIES; }
static int baseOf(int t) { return isFactory(t) ? (t - M_FACTORY) / 3 : t; }   // the machine a factory does the work of
static int lanesOf(int t) { return isFactory(t) ? 3 + 2 * ((t - M_FACTORY) % 3) : 1; }
// Registered item IDs are save data. Append new entries immediately before ITEMS_END.
enum : int {
    OSMIUM_INGOT = 1100, OSMIUM_DUST, IRON_DUST, GOLD_DUST, STEEL_INGOT, ENRICHED_CARBON, ENRICHED_REDSTONE,
    ENRICHED_DIAMOND, ENRICHED_IRON, STEEL_DUST, INFUSED_ALLOY, REINFORCED_ALLOY, BASIC_CIRCUIT, ADVANCED_CIRCUIT,
    STEEL_CASING, SPEED_UPGRADE, ENERGY_UPGRADE, MUFFLING_UPGRADE, BIO_FUEL, FISSILE_FUEL, NUCLEAR_WASTE, QUARRY_CARD,
    IRON_CLUMP, IRON_DIRTY_DUST, IRON_SHARD, IRON_SLURRY, IRON_CLEAN_SLURRY, IRON_CRYSTAL,
    GOLD_CLUMP, GOLD_DIRTY_DUST, GOLD_SHARD, GOLD_SLURRY, GOLD_CLEAN_SLURRY, GOLD_CRYSTAL,
    OSMIUM_CLUMP, OSMIUM_DIRTY_DUST, OSMIUM_SHARD, OSMIUM_SLURRY, OSMIUM_CLEAN_SLURRY, OSMIUM_CRYSTAL,
    CONFIGURATOR, SUBSTRATE, COAL_COKE, DECAY_CORE,
    MEKA_HELM, MEKA_CHEST, MEKA_LEGS, MEKA_BOOTS, MEKA_PICK, MEKA_BLADE, GRAVITY_UNIT, MOB_CARD, ITEMS_END
};
static const int FIRST_ITEM = OSMIUM_INGOT, NUM_ITEMS = ITEMS_END - OSMIUM_INGOT;
// vanilla
static const int STONE = 1, COBBLESTONE = 4, SAND = 12, GRAVEL = 13, GOLD_ORE = 14, IRON_ORE = 15, COAL_ORE = 16,
                 GLASS = 20, LAPIS_ORE = 21, PISTON = 33, DIAMOND_ORE = 56, FURNACE = 61, REDSTONE_ORE = 73,
                 GLOWSTONE = 89, EMERALD_ORE = 129, REDSTONE_BLOCK = 152, QUARTZ_ORE = 153, COAL_BLOCK = 173,
                 ANCIENT_DEBRIS = ZM_BLOCK_DEBRIS, COAL = 263, DIAMOND = 264, IRON_INGOT = 265, GOLD_INGOT = 266,
                 WHEAT_SEEDS = 295, WHEAT = 296, REDSTONE = 331,
                 CACTUS = 81, CARVED_PUMPKIN = 86, PUMPKIN = 257 + 0x300,   // stems grow block 257
                 SUGAR_CANE = 338, MELON_SLICE = 360, PUMPKIN_SEEDS = 361, MELON_SEEDS = 362,
                 NETHER_WART = 372, CARROT = 391, POTATO = 392, BEETROOT = 434, BEETROOT_SEEDS = 435,
                 GLOWSTONE_DUST = 348, DYE = 351, BLAZE_ROD = 369, EMERALD = 388, QUARTZ = 406, NETHERITE_SCRAP = 1011, STAR_CORE_ITEM = 1387,   // BeyondMod
                 FLOWING_LAVA = 10, LAVA = 11, CHEST = 54, IRON_BLOCK = 42, SANDSTONE = 24, WOOL = 35,
                 MOSSY_COBBLESTONE = 48, STONE_BRICKS = 98, QUARTZ_BLOCK = 155, STRING = 287, BLAZE_POWDER = 377;

// string ids ("ZK" + n); items: STR_ITEMS + 2 * index (name), + 1 (description)
enum : uint32_t {
    STR_ORE_BLOCK = 0x5A4B0001, STR_ORE_BLOCK_DESC, STR_ORE, STR_ORE_DESC, STR_OSMIUM_BLOCK, STR_OSMIUM_BLOCK_DESC,
    STR_MACHINE, STR_MACHINE_DESC, STR_ENRICH, STR_ENRICH_DESC, STR_CRUSH, STR_CRUSH_DESC, STR_SMELT, STR_SMELT_DESC,
    STR_GENERATOR, STR_GENERATOR_DESC, STR_INFUSE, STR_INFUSE_DESC, STR_BIO, STR_BIO_DESC,
    STR_SEPARATOR, STR_SEPARATOR_DESC, STR_GAS, STR_GAS_DESC,
    STR_REACTOR, STR_REACTOR_DESC, STR_BUILDER, STR_BUILDER_DESC, STR_BARREL, STR_BARREL_DESC,
    STR_CASING, STR_CASING_DESC, STR_URANIUM, STR_URANIUM_DESC,
    STR_CUBE, STR_CUBE_DESC,
    STR_ADV_CUBE, STR_ADV_CUBE_DESC,
    STR_ELITE_CUBE, STR_ELITE_CUBE_DESC,
    STR_ULT_CUBE, STR_ULT_CUBE_DESC,
    STR_PURIFY, STR_PURIFY_DESC,
    STR_INJECT, STR_INJECT_DESC,
    STR_DISSOLVE, STR_DISSOLVE_DESC,
    STR_WASH, STR_WASH_DESC,
    STR_CRYSTAL, STR_CRYSTAL_DESC,
    STR_PRC, STR_PRC_DESC, STR_FLUID_TANK, STR_FLUID_TANK_DESC, STR_CHEM_TANK, STR_CHEM_TANK_DESC,
    STR_FACTORY = 0x5A4B0040 /* + 2 * k, + 1 */,
    STR_OVEN = 0x5A4B0080, STR_OVEN_DESC, STR_CLOCHE, STR_CLOCHE_DESC, STR_FARM, STR_FARM_DESC, STR_GRAVE, STR_GRAVE_DESC,
    STR_SOLAR, STR_SOLAR_DESC, STR_STAR, STR_STAR_DESC, STR_DRILL, STR_DRILL_DESC, STR_STEEL_BLOCK, STR_STEEL_BLOCK_DESC,
    STR_SOLAR2, STR_SOLAR2_DESC, STR_SOLAR3, STR_SOLAR3_DESC, STR_SOLAR4, STR_SOLAR4_DESC, STR_TITANIUM_BLOCK, STR_TITANIUM_BLOCK_DESC, STR_OVEN_BRICK, STR_OVEN_BRICK_DESC, STR_MELT_BRICK, STR_MELT_BRICK_DESC, STR_FOUNDRY, STR_FOUNDRY_DESC,
    STR_ITEMS = 0x5A4B0100
};

// ---- tuning ----
static const int IO_DELAY = 10;                 // ticks between two network exchanges of a machine
static const int CLOCHE_STEPS = 600 / IO_DELAY, CLOCHE_J_PER_TICK = 20, CLOCHE_WATER = 100;
static const int CLOCHE_STOCK = 64, CLOCHE_RETRY = 200 / IO_DELAY;
static_assert(CLOCHE_STEPS * IO_DELAY == 600 && CLOCHE_RETRY < 256, "cloche exchange interval");
static const int OP_TICKS = 100;                // ticks per processed item (1 buffer tick each)
static const int J_PER_TICK = 50;               // a working machine: 5,000 J per item
static const int BUFFER_TICKS = 400;            // a machine's own energy buffer (20,000 J)
static const int INPUT_TICKS = 3;               // the buffer takes at most 3 ticks of work per tick from the network
                                                // (150 J/t): it fills over ~7 s, visibly, like Mekanism's
static const int GEN_JOULES_PER_TICK = 200;     // Heat Generator burning fuel (runs four machines)
static const int LAVA_JOULES_PER_TICK = 10;     // per lava block touching a generator
static const int BIO_JOULES_PER_TICK = 350;     // Bio-Generator (Mekanism 10), one Bio Fuel = 100 ticks
static const int BIO_FUEL_TICKS = 100;
static const int ETHYLENE_J = 1000, ETHYLENE_TURN = 20;      // J per mB, mB per exchange: 800 FE/t. Two Bio Fuel as gas give more than burnt
static int genJoulesPerTick(int type) { return type == M_BIO ? BIO_JOULES_PER_TICK : GEN_JOULES_PER_TICK; }
static const int NET_CAPACITY = 400000;         // J per network (its Storage Controller)
static const int PULL = 16;                     // items kept in an input slot from the network
static const int INFUSE_MAX = 1000;             // per material in the Infuser
static const int VEINS_PER_CHUNK = 8, VEIN_SIZE = 8, VEIN_MIN_Y = 2, VEIN_MAX_Y = 60;

static const uint32_t BE_LEVEL = 0x10, BE_POS = 0x14, BE_BURN = 0x64, BE_BURN_MAX = 0x68, BE_COOK = 0x6C, BE_COOK_MAX = 0x70;
static const int SLOT_IN = 0, SLOT_SECOND = 1, SLOT_OUT = 2;   // the furnace's slots
typedef void (*AddRecipeFn)(void *recipes, void *result, const char16_t *types, ...);

struct BlockPos { int x, y, z; };
static const int DX[6] = {0, 0, 0, 0, -1, 1}, DY[6] = {-1, 1, 0, 0, 0, 0}, DZ[6] = {0, 0, -1, 1, 0, 0};

// A snapshot never owns NBT. Anything carrying a tag must stay out of
// ID/aux-only transfers and plain recipe outputs.
struct Slot { void *item; int aux, count; bool tagged; };
enum InfuseType { INF_NONE = 0, INF_CARBON, INF_REDSTONE, INF_DIAMOND, NUM_INF };
// ---- machine and network state ----
static const int MAX_NETS = 32;
// A waiting machine refreshes its request on each exchange. These are hints
// for live controllers only. They never represent stored gas or enter saves.
enum GasJob { GAS_PURIFY, GAS_INJECT, GAS_DISSOLVE, GAS_REACTION, GAS_JOBS };
struct GasDemand {
    uint32_t until[GAS_JOBS];
    uint8_t pending, next, waitingSeen, burnerTick;
    // Opaque identities for one active request and its successor per job.
    // Never dereferenced. The pending bit and short lifetime gate both.
    uintptr_t owner[GAS_JOBS], waiting[GAS_JOBS];

    void clear(int job) {
        pending &= ~(1 << job);
        waitingSeen &= ~(1 << job);
        owner[job] = waiting[job] = 0;
        until[job] = 0;
    }
};
struct NetEnergy {
    bool used;
    int dim, x, y, z, energy, hydrogen, oxygen, ethylene, water;
    GasDemand demand;
    // Nonzero only in the short-lived view of a directly attached bank.
    // The permanent controller records retain their original bounds.
    int cubeJ, tankMB;
    int maxEnergy() const { return cubeJ ? cubeJ : NET_CAPACITY; }
    int maxGas() const { return tankMB ? tankMB : GAS_CAPACITY; }
    int energyGauge() const { return (int)((int64_t)energy * 1000 / maxEnergy()); }
};
struct Tank {
    int type, amount;
    uint16_t parked[NUM_INF - 1];  // only inactive materials, indexed from INF_CARBON

    int amountOf(int material) const {
        if (material <= INF_NONE || material >= NUM_INF) return 0;
        return material == type ? amount : parked[material - 1];
    }
    void select(int material) {
        if (material <= INF_NONE || material >= NUM_INF || material == type) return;
        if (type > INF_NONE && type < NUM_INF) parked[type - 1] = (uint16_t)amount;
        type = material;
        amount = parked[type - 1];
        parked[type - 1] = 0;
    }
};
static const int RESERVE_CAP = 16000;
struct Reserve { int water, hydrogen, oxygen, ethylene; };
static const int PACKET_J = 2500;    // one kFE
namespace persistence { struct TankLink; }
enum { UP_SPEED, UP_ENERGY, UP_MUFFLING, NUM_UP };
static const int UP_ITEM[NUM_UP] = {SPEED_UPGRADE, ENERGY_UPGRADE, MUFFLING_UPGRADE};
static const int UP_MAX[NUM_UP] = {8, 8, 4};
static const char *const UP_NAMES[NUM_UP] = {"Speed", "Energy", "Muffling"};
// Per-machine record ("Upgrades" for history): the machine's extra slots (a game SimpleContainer, made when
// the machine is first opened or loaded), the upgrade counts (read from extra slots 0-2), per-side config.
// Menu layout: furnace slots 0-2, inventory 3-38, extra slot k = menu slot 39 + k (extraSlotsOf per type).
static const int EXTRA_ROOM = 48;    // slots of the container itself: a gravestone holds 41
static const int MAX_EXTRA = 32, MENU_EXTRA_FIRST = 39, SIDES = 6;
enum { SIDE_AUTO = 0 };   // later: SIDE_INPUT, SIDE_OUTPUT, SIDE_OFF... (saved now, used later)
// extra 0..2: upgrade slots (not on the generator's screen), 3..10: pull filter (one item each: the machine
// pulls only those from the network; empty = it pulls nothing, so placing it next to cables takes nothing)
static const int FILTER_FIRST = NUM_UP, NUM_FILTERS = 8;
// factories: lane inputs at extra 11..17, outputs at 18..24 (all 7 in the menu; the screen shows the tier's lanes)
static const int LANE_IN = FILTER_FIRST + NUM_FILTERS, LANE_OUT = LANE_IN + MAX_LANES;
static int extraSlotsOf(int type) { return type == M_FARM ? LANE_OUT + MAX_LANES : type >= M_GAS ? 0 : isFactory(type) ? LANE_OUT + MAX_LANES : LANE_IN; }
// The local renderer only needs coordinates and a direction. Each live
// machine can link its own entry into the position index without a new
// allocation, a scan of the level, or an extra block ID. Save clones keep
// the facing code but never participate in rendering.
struct MachineFront {
    MachineFront *next;
    int x, y, z;
    uint8_t code;  // ((dimension + 1) << 3) | face, zero = legacy north
    bool linked;
};
struct Upgrades {
    bool legacy, source, gasPolled;   // renewable water (generator: lava), first Separator exchange
    bool idleFactory;    // all active input lanes were empty at the last scan
    Tank tank;
    Reserve reserve;
    int water, rate;
    int work;   // per-machine progress, or stored 1,000 FE packets for an Energy Cube
    int status, channels;   // transient display and routing data
    int n[NUM_UP];          // installed upgrades (from the extra slots)
    float debt;             // energy fraction carried between ticks
    void *extra, *extraCtrl;   // SimpleContainer + its shared_ptr control block (we hold one use)
    int8_t sides[SIDES];    // per-side config (down, up, north, south, west, east), 0 = auto
    int16_t lane[MAX_LANES];   // factory: progress of each lane. Mob Farm: [FARM_TRAINING] kills since its card last gained one
    int working;            // factory: lanes that worked last tick (energy shown)
    uint8_t sortTick;       // factory: lanes are spread every 8 ticks
    uint8_t cropRetry, cropPause; // cloche: exchanges before recount and last full stock
    MachineFront front;
    persistence::TankLink *tankLink; // server only, never cloned or serialized
    int cubeRemainder;               // joules below one whole kFE
};
// The farm uses the first two upgrade slots, its filter's first slot (Aim) and the lane outputs.
static int upgradeSlotsOf(int type) { return type == M_FARM ? UP_MUFFLING : type < 0 || type >= M_GAS || isGenerator(type) ? 0 : NUM_UP; }
// 10^(k/8) for k = -8..16: Mekanism's upgrade factors (max 8 upgrades, multiplier 10)
static const float TENTH_POW[25] = {0.1f, 0.1334f, 0.1778f, 0.2371f, 0.3162f, 0.4217f, 0.5623f, 0.7499f, 1.0f, 1.3335f,
                                    1.7783f, 2.3714f, 3.1623f, 4.2170f, 5.6234f, 7.4989f, 10.0f, 13.335f, 17.783f, 23.714f,
                                    31.623f, 42.170f, 56.234f, 74.989f, 100.0f};
static float tenPow8(int k) { return TENTH_POW[(k < -8 ? -8 : k > 16 ? 16 : k) + 8]; }
// operation length, energy per working tick (buffer ticks of 50 J) and buffer size of a machine
static int opTicksOf(const Upgrades *u)
{
    int t = (int)(100 * (u ? tenPow8(-u->n[UP_SPEED]) : 1.0f) + 0.5f);
    return t < 1 ? 1 : t;
}
static float usageOf(const Upgrades *u) { return u ? tenPow8(2 * u->n[UP_SPEED] - u->n[UP_ENERGY]) : 1.0f; }
static int capacityOf(const Upgrades *u) { return (int)(400 * (u ? tenPow8(u->n[UP_ENERGY]) : 1.0f)); }
struct Op { int recipe; void *out; int outAux, outCount, inf, infAmount; };
