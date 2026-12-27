// ---- the storage network for other mods (ZeroM API v9 service "pipez.storage", common/include/pipez_api.h) ----
static int apiIsNetworkBlock(void *level, int x, int y, int z) { return level && isNetAt(level, x, y, z) ? 1 : 0; }
static int apiOpen(void *level, int x, int y, int z, int *ctrl)
{
    storageSelection = {};
    if (!level || !isNetAt(level, x, y, z))
        return -1;
    storageWalk(level, x, y, z);
    if (ctrl && snet.controllers > 0)
        ctrl[0] = snet.ctrl.x, ctrl[1] = snet.ctrl.y, ctrl[2] = snet.ctrl.z;
    return snet.controllers;
}
// A successful route selects a controller immediately. Visit its chests and
// drives only when there is actual item work, once per selection.
static bool storageReady(void *level)
{
    checkWorld();
    if (!level || level != storageSelection.level || storageSelection.world != observedWorld)
        return false;
    // An unrelated edit must not cancel a live transaction. If the selected
    // entry was dropped, replaced or never cacheable, fail closed on edits.
    const Layout *l = storageSelection.layout;
    if (storageSelection.change != layoutChanges && (!l || l->level != level || l->used != storageSelection.serial))
        return false;
    if (storageSelection.pending) {
        BlockPos p = storageSelection.origin;
        storageWalk(level, p.x, p.y, p.z);
        if (!snet.controllers || snet.ctrl.x != p.x || snet.ctrl.y != p.y || snet.ctrl.z != p.z) {
            storageSelection = {};
            return false;   // never substitute a different controller for a removed one
        }
    }
    return snet.controllers > 0;
}
static int apiCount(void *level, int itemId, int aux)
{
    void *item = itemById(itemId);
    if (!item || !storageReady(level))
        return 0;
    Totals t;
    int nTypes = 0;
    storageTotals(level, t, nTypes);
    TypeCount *kind = stockKind(item,aux);
    return kind ? kind->count : 0;
}
static int apiExtract(void *level, int itemId, int aux, int n)
{
    craftQuote.keys = 0;
    void *item = itemById(itemId);
    return item && n > 0 && storageReady(level) ? storageExtract(level, item, aux, n) : 0;
}
static void *apiStack = nullptr;   // one raw ItemInstance, built again for each insert (storageInsert copies it)
static int apiInsert(void *level, int itemId, int aux, int n)
{
    craftQuote.keys = 0;
    void *item = itemById(itemId);
    if (!item || n <= 0 || !storageReady(level))
        return 0;
    if (!apiStack && !(apiStack = gameNew(0x48)))
        return 0;
    gameFn<void *(*)(void *, void *, int, int)>(FN_ITEMINSTANCE_CTOR)(apiStack, item, 1, aux);
    return storageInsert(level, apiStack, n);
}
// The service for machines: automation may trust what a failed search saw less than half a second ago.
static int machineExtract(void *level, int itemId, int aux, int n)
{
    void *item = itemById(itemId);
    return item && storageReady(level) && knownMissing(level,item,aux) ? 0 : apiExtract(level,itemId,aux,n);
}
static int machineInsert(void *level, int itemId, int aux, int n)
{
    void *item = itemById(itemId);
    return item && storageReady(level) && knownFull(level,item) ? 0 : apiInsert(level,itemId,aux,n);
}
static void apiExcludeBlock(int id)
{
    if (!notStorage(id) && nExcluded < 8) {
        excluded[nExcluded++] = id;
        storageSelection = {};
        invalidateLayouts(storageLayouts,storageStats,nullptr,nullptr);
    }
}

static uint32_t faceSettings(const int8_t *sides)
{
    static_assert(FACE_COUNT <= 8, "three bits per face");
    uint32_t settings = 0;
    for (int i = 0; sides && i < 6; ++i)
        if (sides[i] > FACE_AUTO && sides[i] < FACE_COUNT)
            settings |= (uint32_t)sides[i] << (3 * i);
    return settings;
}

static bool routeIntact(LayoutQuery &q, MachineRoute &r)
{
    if ((r.mask & PIPE_ALL) && q.variant(r.controller[0],r.controller[1],r.controller[2]) != V_CONTROLLER)
        return false;
    if (r.mask & PIPE_WATER_SOURCE) {
        int code = q.read(r.water[0],r.water[1],r.water[2]);
        if (!pipez::renewableWater(code))
            return false;
    }
    // The block callbacks handle edits immediately. Also sample the path for
    // world changes with suppressed notifications, without polling every pipe.
    unsigned samples = q.elapsed >= 8 && r.count > 4 ? 2 : 1;
    for (unsigned i = 0; r.count && i < samples; ++i) {
        const auto &p = r.links[r.check];
        r.check = r.check + 1 == r.count ? 0 : r.check + 1;
        const BlockPos &o = r.layout.origin;
        if (q.variant(o.x + p.x,p.y,o.z + p.z) != p.variant)
            return false;
    }
    return true;
}

static bool nodeBefore(const pipez::Routes::Node &a, const pipez::Routes::Node &b)
{
    return a.x != b.x ? a.x < b.x : a.z != b.z ? a.z < b.z : a.y < b.y;
}

// Refresh a shared observation only after a real, complete search. The
// exact same cells and per-cell directional channels imply the same
// reachable interior. Routes with other sides or a different network
// shape never extend one another's lifetime.
static uint32_t noteScan(LayoutQuery &q, MachineRoute &r, const pipez::Routes &graph)
{
    if (!q.enabled || bigMachine::outline([&](int x, int y, int z) { return q.read(x,y,z); },q.l.origin.x,q.l.origin.y,q.l.origin.z).high /* more than six entrances */ || graph.count < 8 || graph.count > RouteScan::LIMIT)
        return 0;
    uint8_t order[RouteScan::LIMIT];
    const BlockPos &o = q.l.origin;
    r.ports = 0;
    for (int i = 0; i < graph.count; ++i) {
        const auto &p = graph.nodes[i];
        for (int d = 0; d < 6; ++d)
            if (o.x+DX[d] == p.x && o.y+DY[d] == p.y && o.z+DZ[d] == p.z)
                r.ports |= (unsigned)(p.variant + 1) << (5 * d);
        int k = i;
        while (k && nodeBefore(p,graph.nodes[order[k-1]])) {
            order[k] = order[k-1];
            --k;
        }
        order[k] = (uint8_t)i;
    }
    const auto &a = graph.nodes[order[0]];
    RouteScan *slot = scans;
    for (auto &s : scans) {
        if (slot->level && (!s.level || q.tick - s.tick > q.tick - slot->tick))
            slot = &s;
        if (s.level != q.level || s.count != graph.count || s.mask != r.mask ||
            s.first.x != a.x || s.first.y != a.y || s.first.z != a.z)
            continue;
        int i = 0;
        for (; i < s.count; ++i) {
            const auto &p = graph.nodes[order[i]];
            const auto &c = s.cells[i];
            if (p.x-a.x != c.x || p.z-a.z != c.z || p.y != c.y || p.variant != c.variant || p.mask != c.channels)
                break;
        }
        if (i == s.count) {
            s.tick = q.tick;
            return s.serial;
        }
    }
    if (slot->level) {
        // Prefer a summary that lost all its users during an edit. Rebuilding
        // a split line should not evict another factory's active summary.
        for (auto &s : scans) {
            bool used = false;
            for (const auto &m : machineRoutes)
                if (m.layout.level == s.level && m.scan == s.serial) {
                    used = true;
                    break;
                }
            if (!used) {
                slot = &s;
                break;
            }
        }
    }
    slot->first = {a.x,a.y,a.z};
    slot->level = q.level;
    slot->tick = q.tick;
    slot->count = graph.count;
    slot->mask = r.mask;
    for (int i = 0; i < graph.count; ++i) {
        const auto &p = graph.nodes[order[i]];
        slot->cells[i] = {(int8_t)(p.x-a.x),(int8_t)(p.z-a.z),(uint8_t)p.y,(uint8_t)p.variant,(uint8_t)p.mask};
    }
    slot->serial = ++scanSerial;
    return slot->serial;
}

static bool routeCurrent(LayoutQuery &q, MachineRoute &r, uint32_t settings, unsigned lifetime)
{
    if (q.tick - q.l.tick < lifetime)
        return q.matches(settings,lifetime) && routeIntact(q,r);
    if (!r.scan || q.l.level != q.level)
        return false;
    for (const auto &s : scans) {
        if (s.level != q.level || s.serial != r.scan || q.tick - s.tick > 10)
            continue;
        if (!q.matches(settings,lifetime + 10) || !routeIntact(q,r))
            return false;
        // Recheck all six entrances at this machine. A different machine
        // cannot observe a new path connected only to this one.
        const BlockPos &p = q.l.origin;
        uint32_t ports = 0;
        for (int d = 0; d < 6; ++d) {
            int data = q.variant(p.x+DX[d],p.y+DY[d],p.z+DZ[d]);
            ports |= (unsigned)(data + 1) << (5 * d);
        }
        if (ports != r.ports)
            return false;
        q.l.tick = s.tick;  // never renew using another cache hit
        return true;
    }
    return false;
}

static int apiRouteResources(void *level, int x, int y, int z, int *ctrl, const int8_t *sides,
                             PipePorts *ports = nullptr)
{
    static pipez::Routes graph;
    storageSelection = {};
    if (ports) *ports = {};
    if (!level || !ctrl)
        return 0;
    MachineRoute &r = machineSlot(level,x,y,z);
    LayoutQuery q(r.layout,routeStats,level);
    uint32_t settings = faceSettings(sides);
    // Machines exchange every 10 ticks. Isolated blocks have no path to
    // validate. Their six possible neighbours are still watched for edits.
    unsigned lifetime = (r.count ? 40u : 100u) + (layoutHash(x,y,z) & 15);
    bool retained = r.bank && terminals[r.bank-1].owner == &r;
    if ((!ports || !r.bank || retained) && routeCurrent(q,r,settings,lifetime)) {
        ++routeStats.hits;
    } else {
        q.start(x,y,z,settings);
        PipePorts found;
        r.mask = graph.find([&q](int a, int b, int c) { return q.read(a,b,c); },
                             x,y,z,r.controller,sides,r.water,&found);
        if ((!(r.mask & PIPE_RF) && found.power[0].faces) ||
            (!(r.mask & PIPE_FLUID) && found.fluid[0].faces) ||
            (!(r.mask & PIPE_GAS) && found.gas[0].faces)) {
            if (!retained)
                r.bank = 1 + nextBank++ % (sizeof terminals / sizeof terminals[0]);
            terminals[r.bank-1] = {&r,found};
        } else {
            if (retained) terminals[r.bank-1].owner = nullptr;
            r.bank = 0;
        }
        unsigned capacity = sizeof r.links / sizeof *r.links;
        r.count = (unsigned)graph.count < capacity ? (unsigned)graph.count : capacity;
        r.check = 0;
        for (unsigned i = 0; i < r.count; ++i) {
            auto &n = graph.nodes[i * graph.count / r.count];
            r.links[i] = {(int8_t)(n.x-x),(int8_t)(n.z-z),(uint8_t)n.y,(uint8_t)n.variant};
        }
        r.scan = noteScan(q,r,graph);
        q.publish();
    }
    if (ports && r.bank) *ports = terminals[r.bank-1].ports;
    if (r.mask & PIPE_ALL)
        ctrl[0] = r.controller[0], ctrl[1] = r.controller[1], ctrl[2] = r.controller[2];
    if (r.mask & PIPE_ITEMS)
        storageSelection = {level, {ctrl[0], ctrl[1], ctrl[2]}, true, observedWorld, layoutChanges, &r.layout, r.layout.used};
    return r.mask;
}
// Versions 3 and 4 promise valid controller coordinates on every success.
static int apiRouteSides(void *level, int x, int y, int z, int *ctrl, const int8_t *sides)
{
    const int mask = apiRouteResources(level,x,y,z,ctrl,sides);
    return (mask & PIPE_ALL) ? mask : 0;
}
static int apiRoute(void *level, int x, int y, int z, int *ctrl)
{
    return apiRouteSides(level,x,y,z,ctrl,nullptr);
}

#include "craft_storage.inc"
