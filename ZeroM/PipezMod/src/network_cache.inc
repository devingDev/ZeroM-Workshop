// Server-thread layout cache. Never retain a block state, inventory, chunk,
// item, level data or menu. A level pointer here is only a comparison key.
struct Layout {
    void *level;
    BlockPos origin;
    uint32_t settings, tick, last, used;
    // Include the boundary where the walk stopped. A newly loaded neighbour
    // can extend a network just as an unloaded chunk can break it.
    static const int LIMIT = 16;
    int8_t dx[LIMIT], dz[LIMIT];
    uint16_t loaded;
    uint8_t count, minY, maxY;
    int16_t minX, maxX, minZ, maxZ;
    uint16_t cost;  // number of live block reads on the last rebuild

    // Inclusive bounds cover the discovery frontier as well as the pipes.
    // Record the actual inspected blocks, including possible IO beside a chest.
    void include(int x, int y, int z)
    {
        x -= origin.x;
        z -= origin.z;
        if (x < minX) minX = (int16_t)x;
        if (x > maxX) maxX = (int16_t)x;
        if (z < minZ) minZ = (int16_t)z;
        if (z > maxZ) maxZ = (int16_t)z;
        if (y < minY) minY = (uint8_t)y;
        if (y > maxY) maxY = (uint8_t)y;
    }

    bool touches(const BlockPos &p) const
    {
        int x = p.x - origin.x, z = p.z - origin.z;
        return x >= minX && x <= maxX && z >= minZ && z <= maxZ &&
               p.y >= minY && p.y <= maxY && chunk(p.x >> 4,p.z >> 4) >= 0;
    }

    int chunk(int cx, int cz) const
    {
        int x = cx - (origin.x >> 4), z = cz - (origin.z >> 4);
        for (int i = 0; i < count; ++i)
            if (dx[i] == x && dz[i] == z)
                return i;
        return -1;
    }
};
struct MachineRoute {
    Layout layout;
    int mask, controller[3], water[3];
    // The last sampled BFS node has index at most 112, so it is at
    // most 113 blocks from the origin.
    static_assert(pipez::Routes::LIMIT * 7 / 8 + 1 <= 127, "sample offset");
    struct Link { int8_t x, z; uint8_t y, variant; } links[8];
    uint32_t scan, ports;
    uint8_t count, check, bank;
};
// Most routes have no stand-alone terminals. Keep the extra coordinates
// out of those 160 entries. Replacing a bank only costs its owner a rebuild.
struct TerminalBank { MachineRoute *owner; PipePorts ports; };
static TerminalBank terminals[32];
static unsigned nextBank;
// Several machines can observe exactly the same set of reachable pipe states.
// Store the full sorted set for comparison, never just a hash or the root.
struct RouteScan {
    static const int LIMIT = 64;
    void *level;
    BlockPos first;
    uint32_t serial, tick;
    int count, mask;
    struct Cell { int8_t x, z; uint8_t y, variant, channels; } cells[LIMIT];
};
struct StorageLayout {
    Layout layout;
    int nodes, stores, controllers, drives, originData;
    BlockPos controller, drive[16];
    Store store[MAX_STORES];
    uint16_t id[MAX_STORES];
    bool truncated;
};
struct PullLayout {
    Layout layout;
    int pipes, count;
    Dest dest[MAX_DESTS];
};
// One local player. Cache both positive and negative Journal lookups.
struct ControllerSearch { Layout layout; BlockPos pos; bool found; };
struct CacheStats { uint32_t hits, misses, reads, probes, invalidations; };
static const int MACHINE_SLOTS = 160;
static_assert(MACHINE_SLOTS <= 255, "one-based route index");
static MachineRoute machineRoutes[MACHINE_SLOTS];
static uint8_t routeHeads[128], routeNext[MACHINE_SLOTS];
static RouteScan scans[8];
static uint32_t scanSerial;
static StorageLayout storageLayouts[10];
static PullLayout pullLayouts[16];
static ControllerSearch controllerSearch[1];
struct SignalBlock { void *level; BlockPos pos; int id; };
static SignalBlock signals[8];
static CacheStats routeStats, storageStats, pullStats, searchStats;
static const unsigned CACHE_BYTES = sizeof machineRoutes + sizeof terminals + sizeof scans + sizeof storageLayouts +
    sizeof pullLayouts + sizeof controllerSearch + sizeof signals + sizeof routeHeads + sizeof routeNext;
// Allow the 64-bit host harness one extra KiB for wider pointers and alignment.
static_assert(CACHE_BYTES <= (sizeof(void *) == 8 ? 54u : 51u) * 1024u, "Pipez layout cache budget");
static uint32_t layoutUse, layoutChanges, worldChanges, observedWorld;

template<class T, size_t N>
static void invalidateLayouts(T (&entries)[N], CacheStats &stats, void *level, const BlockPos *at)
{
    for (auto &e : entries) {
        Layout &l = e.layout;
        if (l.level && (!level || l.level == level) && (!at || l.touches(*at))) {
            l.level = nullptr;
            ++stats.invalidations;
        }
    }
}

static unsigned layoutHash(int x, int y, int z)
{
    unsigned h = (unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^ (unsigned)z * 83492791u;
    return h ^ (h >> 16);
}

// A lever's power state is checked by pipeTick on every scheduled attempt.
// Remember only its block identity. Its first notification and any change
// of block still invalidate the layout. Collisions just cost an extra scan.
static bool signalOnly(void *level, const BlockPos &p)
{
    SignalBlock &s = signals[layoutHash(p.x,p.y,p.z) & 7];
    void *state = stateAt(level,p.x,p.y,p.z);
    int id = state ? wsids::localState(field<int>(state,8)) >> 4 : 0;
    if (id == 75) id = 76;  // unlit/lit redstone torch
    bool signal = id == 55 || id == 69 || id == 76 || id == 77 || id == 143;
    bool same = signal && s.level == level && s.id == id &&
                s.pos.x == p.x && s.pos.y == p.y && s.pos.z == p.z;
    s = {signal ? level : nullptr,p,id};
    return same;
}

// Place/remove pass the edited block. For neighbour callbacks, use the
// actual changed neighbour when known, otherwise the notified pipe.
static void layoutChanged(void *level, const BlockPos *at = nullptr, const BlockPos *from = nullptr)
{
    if (level && at && from && from->y >= 0 && from->y <= 255) {
        int x = from->x - at->x, y = from->y - at->y, z = from->z - at->z;
        if ((x == 0 && y == 0 && (z == 1 || z == -1)) ||
            (x == 0 && z == 0 && (y == 1 || y == -1)) ||
            (y == 0 && z == 0 && (x == 1 || x == -1))) {
            if (signalOnly(level,*from))
                return;
            at = from;
        }
    } else if (at)
        signals[layoutHash(at->x,at->y,at->z) & 7].level = nullptr;
    else {
        for (auto &s : signals) s.level = nullptr;
        for (auto &s : scans) if (!level || s.level == level) s.level = nullptr;
    }
    ++layoutChanges;
    invalidateLayouts(machineRoutes,routeStats,level,at);
    invalidateLayouts(storageLayouts,storageStats,level,at);
    invalidateLayouts(pullLayouts,pullStats,level,at);
    invalidateLayouts(controllerSearch,searchStats,level,at);
}

// Configurator pull faces belong to the direct pipe search only. Machine
// face settings are part of the machine's own route key.
static void pullChanged(void *level, const BlockPos &at)
{
    invalidateLayouts(pullLayouts,pullStats,level,&at);
}

// The player destructor may run outside a block tick. Only publish a request
// there, then discard the layouts on the server before reusing an address.
static void networkLeave(void *) { __atomic_add_fetch(&worldChanges, 1u, __ATOMIC_RELEASE); }
static void checkWorld()
{
    uint32_t world = __atomic_load_n(&worldChanges, __ATOMIC_ACQUIRE);
    if (observedWorld != world) {
        observedWorld = world;
        layoutChanged(nullptr);
    }
}

// A machine tick loop visits the same origins in the same order. Plain LRU
// misses on every request as soon as there is one more machine than slots.
// Reclaim dead layouts first. Among active layouts prefer the cheapest to
// rebuild and use a stable tie break, so a scan cannot evict the entire set.
template<class T, size_t N>
static T &allocateLayout(T (&entries)[N], void *level)
{
    for (auto &e : entries)
        if (!e.layout.level)
            return e;
    uint32_t now = 0;
    bool timed = networkTime(level, now);
    T *cheapest = entries;
    for (auto &e : entries) {
        Layout &l = e.layout;
        // Clocks can differ across dimensions. Do not dereference an old
        // level pointer. Use the access serial as the fallback in that case.
        if ((timed && l.level == level) ? now - l.last >= 40 : layoutUse - l.used >= 32 * N)
            return e;
        if (l.cost < cheapest->layout.cost)
            cheapest = &e;
    }
    return *cheapest;
}

static bool atOrigin(const Layout &l, void *level, int x, int y, int z)
{
    return l.level == level && l.origin.x == x && l.origin.y == y && l.origin.z == z;
}

template<class T, size_t N>
static T &layoutSlot(T (&entries)[N], void *level, int x, int y, int z)
{
    checkWorld();
    for (auto &e : entries) {
        if (atOrigin(e.layout,level,x,y,z)) {
            e.layout.used = ++layoutUse;
            return e;
        }
    }
    T &slot = allocateLayout(entries,level);
    slot.layout.level = nullptr;
    slot.layout.used = ++layoutUse;
    return slot;
}

// The larger machine table has a one-based index. Invalidation clears
// level only. Leave the slot linked until it is reused, so even a world
// change needs no separate index update. Compare the complete key on hits.
static MachineRoute &machineSlot(void *level, int x, int y, int z)
{
    checkWorld();
    uint8_t &head = routeHeads[layoutHash(x,y,z) & 127];
    for (int i = head; i; i = routeNext[i-1]) {
        MachineRoute &r = machineRoutes[i-1];
        if (atOrigin(r.layout,level,x,y,z)) {
            r.layout.used = ++layoutUse;
            return r;
        }
    }
    MachineRoute &r = allocateLayout(machineRoutes,level);
    int i = (int)(&r - machineRoutes);
    const BlockPos &old = r.layout.origin;
    uint8_t *link = &routeHeads[layoutHash(old.x,old.y,old.z) & 127];
    while (*link && *link != i+1)
        link = &routeNext[*link-1];
    if (*link)
        *link = routeNext[i];
    routeNext[i] = head;
    head = (uint8_t)(i+1);
    r.layout.origin = {x,y,z};
    r.layout.level = nullptr;
    r.layout.used = ++layoutUse;
    return r;
}

// ChunkSource is borrowed only for the duration of this query. Never call
// create/load to satisfy a route. Walk large layouts normally without caching.
struct LayoutQuery {
    Layout &l;
    CacheStats &stats;
    void *level, *source;
    uint32_t tick, change, elapsed, firstRead;
    bool enabled;

    LayoutQuery(Layout &layout, CacheStats &s, void *world)
        : l(layout), stats(s), level(world), source(chunkSource(world)), tick(0), change(layoutChanges), elapsed(0),
          enabled(source && networkTime(world,tick)) {}

    bool matches(uint32_t settings, unsigned lifetime)
    {
        elapsed = tick - l.last;
        if (!enabled || l.level != level || l.settings != settings || elapsed >= 40 || tick - l.tick >= lifetime)
            return false;
        for (int i = 0; i < l.count; ++i) {
            ++stats.probes;
            bool loaded = hasChunk(source, (l.origin.x >> 4) + l.dx[i], (l.origin.z >> 4) + l.dz[i]);
            if (loaded != !!(l.loaded & (1u << i)))
                return false;
        }
        l.last = tick;
        return true;
    }

    void start(int x, int y, int z, uint32_t settings)
    {
        firstRead = stats.reads;
        ++stats.misses;
        l.level = nullptr;
        l.tick = l.last = tick;
        l.origin = {x,y,z};
        l.settings = settings;
        l.count = l.loaded = 0;
        l.minX = l.maxX = l.minZ = l.maxZ = 0;
        l.minY = l.maxY = (uint8_t)y;
    }

    bool loaded(int x, int z)
    {
        if (!source)
            return true;  // no cache, same behaviour as the original native lookup
        int cx = x >> 4, cz = z >> 4;
        int i = l.chunk(cx,cz);
        if (i >= 0)
            return (l.loaded & (1u << i)) != 0;
        ++stats.probes;
        bool present = hasChunk(source,cx,cz);
        if (l.count == Layout::LIMIT) {
            enabled = false;
            return present;
        }
        i = l.count++;
        l.dx[i] = (int8_t)(cx - (l.origin.x >> 4));
        l.dz[i] = (int8_t)(cz - (l.origin.z >> 4));
        if (present)
            l.loaded |= (uint16_t)(1u << i);
        return present;
    }

    int read(int x, int y, int z)
    {
        if (y < 0 || y > 255)
            return -1;
        if (!l.level)
            l.include(x,y,z);
        if (!loaded(x,z))
            return -1;
        ++stats.reads;
        void *state = stateAt(level,x,y,z);
        return state ? wsids::localState(field<int>(state,8)) : 0;
    }
    int variant(int x, int y, int z)
    {
        int code = read(x,y,z);
        return (code >> 4) == PIPE_ID ? code & 15 : -1;
    }
    void publish()
    {
        if (enabled && change == layoutChanges) {
            uint32_t reads = stats.reads - firstRead;
            l.cost = reads > 65535 ? 65535 : (uint16_t)reads;
            l.level = level;
        }
    }
};

static void logCache(const char *kind, const CacheStats &stats)
{
    uint32_t queries = stats.hits + stats.misses;
    unsigned rate = queries ? (unsigned)((uint64_t)stats.hits * 100 / queries) : 0;
    LOG("cache %s hits %u/%u (%u%%) layout reads %u chunk checks %u invalidated %u",
        kind,stats.hits,queries,rate,stats.reads,stats.probes,stats.invalidations);
}
static void networkStatus(void *)
{
    LOG("layout caches %u bytes (server totals since load)", CACHE_BYTES);
    logCache("machines",routeStats);
    logCache("storage",storageStats);
    logCache("nearby controller",searchStats);
    logCache("pull",pullStats);
}
