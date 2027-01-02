#ifndef PIPEZ_API_H
#define PIPEZ_API_H
/* pipez_api.h: PipezMod's storage network for other mods (ZeroM API v9 services).
 *
 *   const PipezStorageApi *api = (const PipezStorageApi *)zm->getService(PIPEZ_STORAGE_SERVICE);
 *   if (api && api->version >= 1 && api->open(level, x, y, z, ctrl) > 0) {   // a cable next to your block
 *       int n = api->count(level, 15, 0);           // iron ore in the network
 *       if (api->extract(level, 15, 0, 1) == 1) ...
 *       api->insert(level, 265, 0, 2);              // two vanilla iron ingots
 *   }
 *
 * Server thread only (block ticks, runOnServerTick tasks). `open` walks the network once; count /
 * extract / insert / kinds work on the network of the last `open` (the walk is shared with PipezMod's
 * own blocks, so call `open` again in every tick before using the others). Items are given by item id
 * + aux. Stacks with NBT stay in their containers and are excluded from counts and transfers.
 * The pointer is gone when ZeroM reloads the
 * mods: ask getService again in each tick, don't keep it. */
#include <stdint.h>

#define PIPEZ_STORAGE_SERVICE "pipez.storage"
/* The public service accepts current game numbers. Only the five bundled
 * code modules use a second view for their private recipe symbols. */
#ifdef ZEROM_WORKSHOP_RUNTIME
#define PIPEZ_LOCAL_STORAGE "workshop.storage.symbols"
#else
#define PIPEZ_LOCAL_STORAGE PIPEZ_STORAGE_SERVICE
#endif

enum PipeChannel {
    PIPE_ITEMS = 1, PIPE_RF = 2, PIPE_FLUID = 4, PIPE_GAS = 8,
    PIPE_ALL = 15, PIPE_WATER_SOURCE = 16, PIPE_NO_PULL = 32, PIPE_NO_PUSH = 64
};

enum PipeFace {
    FACE_AUTO, FACE_INPUT, FACE_OUTPUT, FACE_RF, FACE_FLUID, FACE_GAS, FACE_OFF, FACE_COUNT
};

/* A terminal never bridges paths. Relative horizontal offsets cover even
 * the last neighbour of a 128-block route. Each bit in faces is an entry
 * face at the terminal, so the owner can apply its current face settings. */
typedef struct PipePort {
    int16_t dx, dz;
    uint8_t y, faces;
} PipePort;
enum { PIPE_BANK_SIZE = 4, PIPE_POWER_PORTS = 8 };
typedef struct PipePorts {
    PipePort power[PIPE_POWER_PORTS], fluid[PIPE_BANK_SIZE], gas[PIPE_BANK_SIZE];
} PipePorts;

/* Exact plain stacks only. The caller expands recipes accepting several aux
 * values into their individual stock keys. No wildcard can spend a tag. */
typedef struct PipeCraftItem { int id, aux, count; } PipeCraftItem;
enum { PIPE_CRAFT_RADIUS = 8, PIPE_CRAFT_KEYS = 112 };

typedef struct PipezStorageApi {
    uint32_t version;   /* 7: PipePorts holds eight cubes, it held two */
    /* true when x y z holds a storage network block (Storage Controller, Cable, Grid, Importer,
     * Exporter, Disk Drive: named Pipez network family, variants 8..13) */
    int (*isNetworkBlock)(void *level, int x, int y, int z);
    /* walk the network that contains the network block at x y z. Returns the number of Storage
     * Controllers in it (0: no controller, the network does nothing; -1: x y z is no network block).
     * ctrl (3 ints, may be NULL) gets the position of the first controller found. */
    int (*open)(void *level, int x, int y, int z, int *ctrl);
    /* items of that kind in the opened network (containers + storage disks) */
    int (*count)(void *level, int itemId, int aux);
    /* take up to n items out; returns how many came out */
    int (*extract)(void *level, int itemId, int aux, int n);
    /* put up to n items in (disks first, then containers); returns how many went in */
    int (*insert)(void *level, int itemId, int aux, int n);

    /* ---- version 2 ---- */
    /* containers in blocks with this id (e.g. machines with their own block entity) are never network
     * storage, even when they touch a cable. Up to 8 ids; calling it again with the same id does nothing. */
    void (*excludeBlock)(int blockId);

    /* v3: start at a machine. Return the channels reaching one controller plus
     * PIPE_WATER_SOURCE for a fluid path to renewable water. Opens item storage
     * only for PIPE_ITEMS. The machine itself never bridges two networks. */
    int (*route)(void *level, int x, int y, int z, int *controller);
    /* v4: six machine face modes, in Direction order. */
    int (*routeSides)(void *level, int x, int y, int z, int *controller, const int8_t *sides);
    /* v5: also report a stand-alone fluid line to a source. The controller
     * coordinates are valid only for (result & PIPE_ALL). Optional ports
     * describe cubes and tanks for channels WITHOUT a controller, including
     * direct neighbours, in BFS order. A Space Drill follows the cubes. Ignore rows for connected channels.
     * Zero faces ends a row. Ports never authorize item transfers. */
    int (*routeResources)(void *level, int x, int y, int z, int *controller, const int8_t *sides,
                          PipePorts *ports);

    /* v6: quote up to PIPE_CRAFT_KEYS exact item/aux pairs in one inventory
     * pass. Coordinates are the player's feet, floored. Returns 1 with the
     * nearest controller (3 ints) and counts, or 0 with counts cleared.
     * A network with multiple controllers cannot authorize a craft. */
    int (*craftStock)(void *level, int x, int y, int z, int *ctrl, PipeCraftItem *items, int n);
    /* Synchronous, immediately after craftStock in the same server tick.
     * Spend up to nine quoted units. The delivery callback may update the
     * caller's own inventory only, without re-entering Pipez. Both functions
     * return 1 for success, 0 for no change, -1 if rollback failed. */
    int (*craftSpend)(void *level, const int *ctrl, const PipeCraftItem *items, int n,
                      int (*deliver)(void *), void *context);
} PipezStorageApi;

#endif
