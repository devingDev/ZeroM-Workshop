static bool isIo(int data) { return data == V_IMPORTER || data == V_EXPORTER; }
static bool touchesIo(LayoutQuery &q, int x, int y, int z)
{
    for (int d = 0; d < 6; d++)
        if (isIo(q.variant(x + DX[d], y + DY[d], z + DZ[d])))
            return true;
    return false;
}

static int storeIndex(int x, int y, int z)
{
    for (int i = 0; i < snet.nStores; i++)
        if (snet.stores[i].x == x && snet.stores[i].y == y && snet.stores[i].z == z)
            return i;
    return -1;
}

// block ids whose containers are never storage (other mods' machines, pipez_api.h excludeBlock)
static int excluded[8], nExcluded = 0;
static bool notStorage(int id)
{
    for (int i = 0; i < nExcluded; i++)
        if (excluded[i] == id)
            return true;
    return false;
}

// A dropper under the crafting table is a reusable 3x3 template.
static bool templateAt(void *level,int x,int y,int z)
{
    return blockIdAt(level,x,y,z) == 158 && blockIdAt(level,x,y+1,z) == 58 &&
           ourDataAt(level,x,y+2,z) == V_GRID;
}

static bool templateDropper(LayoutQuery &q, int id, int x, int y, int z)
{
    return id == 158 && (q.read(x,y+1,z) >> 4) == 58 && q.variant(x,y+2,z) == V_GRID;
}

// The API can select an item route even on an idle tick. A direct walk by any
// consumer replaces that selection, just as it replaces the shared snet.
struct StorageSelection {
    void *level;
    BlockPos origin;
    bool pending;
    uint32_t world, change;
    Layout *layout;  // points into our fixed cache, never a game object
    uint32_t serial;
};
static StorageSelection storageSelection;

static bool storesIntact(LayoutQuery &q, const StorageLayout &s)
{
    const BlockPos &p = s.layout.origin;
    if (q.variant(p.x,p.y,p.z) != s.originData)
        return false;
    if (s.controllers && s.originData != V_CONTROLLER &&
        q.variant(s.controller.x,s.controller.y,s.controller.z) != V_CONTROLLER)
        return false;
    for (int i = 0; i < s.drives; ++i) {
        const BlockPos &d = s.drive[i];
        if (q.variant(d.x,d.y,d.z) != V_DRIVE)
            return false;
    }
    for (int i = 0; i < s.stores; ++i) {
        const Store &e = s.store[i];
        int id = q.read(e.x,e.y,e.z) >> 4;
        if (id != s.id[i] || templateDropper(q,id,e.x,e.y,e.z))
            return false;
    }
    return true;
}

// Breadth-first over storage blocks (data 8..15). A spend verifies the
// preceding quote's endpoints while rebuilding, before overwriting each
// cache entry. A lost path must not silently switch the source of a craft.
static bool storageWalk(void *level, int sx, int sy, int sz, bool fresh = false)
{
    StorageLayout &s = layoutSlot(storageLayouts,level,sx,sy,sz);
    LayoutQuery q(s.layout,storageStats,level);
    storageSelection = {level, {sx, sy, sz}, false, observedWorld, layoutChanges, &s.layout, s.layout.used};
    snet.nNodes = snet.nStores = snet.controllers = 0;
    nDisks = 0;
    if (!fresh && q.matches(0,56 + (layoutHash(sx,sy,sz) & 15)) && storesIntact(q,s)) {
        ++storageStats.hits;
        snet.nNodes = s.nodes;  // the node array is only used during discovery
        snet.nStores = s.stores;
        snet.controllers = s.controllers;
        snet.ctrl = s.controller;
        sceClibMemcpy(snet.stores,s.store,s.stores * sizeof(Store));
        // Only the drive positions are cached. A new disk, removal or open
        // drive menu changes availability on the very next item operation.
        for (int i = 0; i < s.drives; ++i) {
            const BlockPos &p = s.drive[i];
            collectDisks(level,p.x,p.y,p.z);
        }
        return !s.truncated;
    }
    q.start(sx,sy,sz,0);
    bool changed = false;
    int quotedDrives = s.drives;
    s.drives = 0;
    s.truncated = false;
    s.originData = q.variant(sx,sy,sz);
    if (s.originData < 0)
        return false;
    snet.nodes[snet.nNodes++] = {sx, sy, sz};
    for (int i = 0; i < snet.nNodes; i++) {
        BlockPos p = snet.nodes[i];
        int pd = i ? q.variant(p.x, p.y, p.z) : s.originData;
        if (pd == V_CONTROLLER && !snet.controllers++)
            snet.ctrl = p;
        else if (pd == V_DRIVE) {
            if (s.drives < (int)(sizeof s.drive / sizeof *s.drive)) {
                if (fresh) {
                    const BlockPos &old = s.drive[s.drives];
                    if (s.drives >= quotedDrives || p.x != old.x || p.y != old.y || p.z != old.z)
                        changed = true;
                }
                s.drive[s.drives++] = p;
            } else
                q.enabled = false;
            collectDisks(level, p.x, p.y, p.z);
        }
        for (int d = 0; d < 6; d++) {
            int x = p.x + DX[d], y = p.y + DY[d], z = p.z + DZ[d];
            int code = q.read(x,y,z), id = code >> 4;
            if (id <= 0)
                continue;
            int od = id == PIPE_ID ? code & 15 : -1;
            if (pipez::storageBlock(od) || od == V_UNIVERSAL || od == V_PIPE) {
                if (!s.truncated && !inList(snet.nodes, snet.nNodes, x, y, z)) {
                    if (snet.nNodes < MAX_NODES)
                        snet.nodes[snet.nNodes++] = {x, y, z};
                    else
                        s.truncated = true; // another controller could lie beyond the frontier
                }
                continue;
            }
            if (od >= 0 || snet.nStores >= MAX_STORES || storeIndex(x, y, z) >= 0 || notStorage(id) || bigMachine::part(code) ||
                templateDropper(q,id,x,y,z))
                continue;   // importers / exporters work on their containers: those are no storage; nor are
                            // other mods' machines (excludeBlock)
            SharedPtr c = containerAtAny(level, x, y, z);
            if (c.ptr && !touchesIo(q,x,y,z)) {
                // a double chest answers for both halves: keep only one of them
                bool compound = nameHas(rttiName(c.ptr), "Compound"), dup = false;
                for (int k = 2; compound && k < 6; k++) {
                    int j = storeIndex(x + DX[k], y, z + DZ[k]);
                    dup |= j >= 0 && snet.stores[j].compound && s.id[j] == id;
                }
                if (!dup) {
                    if (fresh) {
                        const Store &old = s.store[snet.nStores];
                        if (snet.nStores >= s.stores || old.x != x || old.y != y || old.z != z ||
                            old.compound != compound || s.id[snet.nStores] != id)
                            changed = true;
                    }
                    s.id[snet.nStores] = (uint16_t)id;
                    snet.stores[snet.nStores++] = {x, z, uint8_t(y), uint8_t(opposite(d)), compound};
                }
            }
            release(c);
        }
    }
    if (fresh && (s.nodes != snet.nNodes || s.stores != snet.nStores || quotedDrives != s.drives))
        changed = true;
    s.nodes = snet.nNodes;
    s.stores = snet.nStores;
    s.controllers = snet.controllers;
    s.controller = snet.ctrl;
    sceClibMemcpy(s.store,snet.stores,s.stores * sizeof(Store));
    q.publish();
    return !s.truncated && !changed;
}

static int auxOfStack(void *ii) { return field<int>(ii, 0x1C); }

// The storage protocol and disks encode only an item ID, aux and count.
// Named, enchanted, linked and filled stacks must stay whole. The native
// item pipe uses ItemInstance::copy and can still carry them directly.
static bool storageStack(const SharedPtr &it)
{
    return !isEmptyStack(it) && !field<void *>(it.ptr, II_TAG);
}

// One-based indexes keep the first-seen order of types[] without searching
// every previous kind for every slot. At most half full, even on a full Grid.
// Reuse the Grid's sort workspace. No index survives a refresh or a new walk.
static uint16_t typeScratch[2 * MAX_TYPES];
static_assert((MAX_TYPES & (MAX_TYPES - 1)) == 0 && MAX_TYPES < 65536, "storage type index size");
// The totals index stays valid until the next inventory walk or Grid sort.
static unsigned stockBucket(void *item, int aux)
{
    unsigned hash = (unsigned)(reinterpret_cast<uintptr_t>(item) >> 2) ^ (unsigned)aux * 0x9E3779B9u;
    unsigned mask = 2 * MAX_TYPES - 1;
    unsigned bucket = (hash ^ (hash >> 16)) & mask;
    while (typeScratch[bucket]) {
        const TypeCount &kind = types[typeScratch[bucket] - 1];
        if (kind.item == item && kind.aux == aux)
            break;
        bucket = (bucket + 1) & mask;
    }
    return bucket;
}

static TypeCount *stockKind(void *item, int aux)
{
    unsigned key = typeScratch[stockBucket(item,aux)];
    return key ? &types[key - 1] : nullptr;
}

static void countStock(void *item, int aux, int count, int &nTypes)
{
    unsigned bucket = stockBucket(item,aux);
    if (typeScratch[bucket]) {
        types[typeScratch[bucket] - 1].count += count;
    } else if (nTypes < MAX_TYPES) {
        types[nTypes] = {item, aux, count};
        typeScratch[bucket] = (uint16_t)++nTypes;
    }
}

// A Journal quote borrows the first keys in types[] until the next scan.
// Store identity values only, never pointers to dereference across calls.
struct CraftQuote {
    uint32_t serial, tick;
    int keys, disks;
    uintptr_t containers[MAX_STORES], diskItems[MAX_DISKS];
};
static CraftQuote craftQuote;

static void storageTotals(void *level, Totals &t, int &nTypes, const PipeCraftItem *wanted = nullptr, int keys = 0)
{
    t = {snet.nStores, 0, 0, 0, 0, 0, 0, 0};
    sceClibMemset(typeScratch, 0, sizeof typeScratch);
    craftQuote.keys = 0;
    nTypes = 0;
    // Reserve requested kinds before unrelated items fill the Grid's type cap.
    for (int i = 0; i < keys; ++i)
        countStock(itemById(wanted[i].id),wanted[i].aux,0,nTypes);
    int requested = nTypes;
    for (int s = 0; s < snet.nStores; s++) {
        SharedPtr c = containerAt(level, snet.stores[s].x, snet.stores[s].y, snet.stores[s].z);
        if (wanted)
            craftQuote.containers[s] = reinterpret_cast<uintptr_t>(c.ptr);
        if (!c.ptr) {
            release(c);
            continue;
        }
        int size = (int)vslot<unsigned (*)(void *)>(c.ptr, C_GET_SIZE)(c.ptr);
        t.slots += size;
        for (int i = 0; i < size; i++) {
            SharedPtr it = {nullptr, nullptr, {0, 0}};
            vslot<void (*)(SharedPtr *, void *, unsigned)>(c.ptr, C_GET_ITEM)(&it, c.ptr, (unsigned)i);
            if (!isEmptyStack(it)) {
                t.used++;   // tagged stacks occupy space, but are not available stock
                if (!field<void *>(it.ptr, II_TAG)) {
                    int n = field<int>(it.ptr, II_COUNT);
                    t.items += n;
                    countStock(field<void *>(it.ptr, II_ITEM), auxOfStack(it.ptr), n, nTypes);
                }
            }
            release(it);
        }
        release(c);
    }
    for (int i = 0; i < nDisks; i++) {
        DiskAccess a;
        static DiskData d;   // 6 KB: too large for the stack, server thread only
        bool opened = diskOpen(level, disks[i], a);
        if (wanted)
            craftQuote.diskItems[i] = opened ? reinterpret_cast<uintptr_t>(a.it.ptr) : 0;
        if (opened && diskRead(a.it.ptr, d)) {
            t.disks++;
            t.diskUsed += d.total;
            t.diskCap += DISK_CAPACITY[disks[i].tier];
            t.items += d.total;
            for (int j = 0; j < d.n; j++) {
                void *item = itemById(d.id[j]);
                if (!item)
                    continue;   // an item that no longer exists (a removed mod): kept on the disk
                countStock(item, d.aux[j], d.count[j], nTypes);
            }
        }
        diskClose(a, false);
    }
    t.types = nTypes;
    craftQuote.keys = requested;
}

#include "stock_view.inc"

// puts up to `count` items like `stack` (an ItemInstance*) into the network: containers that already
// hold that item first, then any. Returns how many went in. Needs storageWalk first.
static int storageInsert(void *level, void *stack, int count)
{
    if (!stack || count <= 0 || !field<void *>(stack, II_ITEM) || field<void *>(stack, II_TAG))
        return 0;
    void *item = field<void *>(stack, II_ITEM);
    int aux = auxOfStack(stack), left = count;
    int maxStack = vslot<int (*)(void *)>(item, ITEM_GET_MAX_STACK)(item);   // also <= every container's 64
    if (maxStack < 1 || maxStack > 64)
        maxStack = maxStack < 1 ? 1 : 64;
    int id = nDisks ? itemIdOf(item) : -1;
    bool open = false, newLine = false;     // free space somewhere, a disk that can take a new kind
    for (int pass = 0; pass < 2 && left > 0 && id >= 0 && (pass == 0 || newLine); pass++)
        for (int i = 0; i < nDisks && left > 0; i++) {
            DiskAccess a;
            static DiskData d;
            DiskPayload payload;
            bool changed = false;
            if (diskOpen(level, disks[i], a) && diskRead(a.it.ptr, d, &payload)) {
                int k = diskFind(d, id, aux), room = DISK_CAPACITY[disks[i].tier] - d.total;
                open |= room > 0;
                newLine |= room > 0 && d.n < DISK_MAX_KINDS;
                if (k < 0 && pass == 1 && d.n < DISK_MAX_KINDS && room > 0) {
                    k = d.n++;
                    d.id[k] = id, d.aux[k] = aux, d.count[k] = 0;
                }
                if (k >= 0 && room > 0) {
                    int put = left < room ? left : room;
                    d.count[k] += put;
                    d.total += put;
                    changed = diskWrite(a.it.ptr, d, payload);
                    if (changed)
                        left -= put;
                }
            }
            diskClose(a, changed);
        }
    // Containers that hold the kind come first, then any with room. Each is read once. The native insert walks
    // every slot at about 14 us each, so it is only asked where something could fit.
    static uint8_t store[MAX_STORES];
    sceClibMemset(learning.partial,0,sizeof learning.partial);
    for (int pass = 0; pass < 2 && left > 0; pass++)
        for (int s = 0; s < snet.nStores && left > 0; s++) {
            if (pass == 1 && !(store[s] & STORE_ROOM)) continue;
            SharedPtr dst = containerAt(level, snet.stores[s].x, snet.stores[s].y, snet.stores[s].z);
            if (pass == 0) store[s] = dst.ptr ? (uint8_t)readStore(dst.ptr, item, aux, maxStack, open) : 0;
            // at most one stack per call: addItem puts the whole stack into an empty slot and the
            // container clamps it to its limit (the rest would be lost)
            while (dst.ptr && left > 0 && (pass == 1 || store[s] == (STORE_HAS | STORE_ROOM))) {
                int chunk = left < maxStack ? left : maxStack;
                int accepted = offerStack(dst.ptr, dst.ptr, stack, chunk, snet.stores[s].face);
                left -= accepted;
                if (accepted < chunk)
                    break;
            }
            release(dst);
        }
    if (left < count) stockAdded(level, item, aux);
    else if (!open) learnedRoom(level);
    return count - left;
}

// After a refused insert: is there a disk with free space that only lacks a
// free line for this kind?
static bool diskKindsFull(void *level, void *item, int aux)
{
    int id = itemIdOf(item);
    bool found = false;
    for (int i = 0; i < nDisks && !found; ++i) {
        DiskAccess a;
        static DiskData d;
        if (diskOpen(level, disks[i], a) && diskRead(a.it.ptr, d))
            found = d.n >= DISK_MAX_KINDS && d.total < DISK_CAPACITY[disks[i].tier] && diskFind(d, id, aux) < 0;
        diskClose(a, false);
    }
    return found;
}

// Optional destination for direct exports. A refused delivery stops this
// kind for this exchange. Never send a refund through a second network search.
struct ExportTarget {
    void *container;
    int face;
    bool stopped;
    void *diskSample;

    int deliver(void *sample, int count)
    {
        int sent = offerStack(container, container, sample, count, face);
        stopped = sent < count;
        return sent;
    }
};

// Take up to count, containers last-to-first then disks. When exporting,
// got counts what the destination kept, including partial stack deliveries.
static int storageExtract(void *level, void *item, int aux, int count, ExportTarget *target = nullptr)
{
    int got = 0;
    bool learn = true;      // a search that finds nothing has seen every kind
    sceClibMemset(learning.present,0,sizeof learning.present);
    for (int s = snet.nStores - 1; s >= 0 && got < count && !(target && target->stopped); s--) {
        SharedPtr c = containerAt(level, snet.stores[s].x, snet.stores[s].y, snet.stores[s].z);
        learn &= !(target && c.ptr == target->container);
        if (c.ptr && !(target && c.ptr == target->container)) {
            bool changed = false;
            int size = (int)vslot<unsigned (*)(void *)>(c.ptr, C_GET_SIZE)(c.ptr);
            for (int i = size - 1; i >= 0 && got < count && !(target && target->stopped); i--) {
                SharedPtr it = {nullptr, nullptr, {0, 0}};
                vslot<void (*)(SharedPtr *, void *, unsigned)>(c.ptr, C_GET_ITEM)(&it, c.ptr, (unsigned)i);
                if (storageStack(it) &&
                    field<void *>(it.ptr, II_ITEM) == item && auxOfStack(it.ptr) == aux) {
                    int original = field<int>(it.ptr, II_COUNT);
                    int n = original;
                    if (n > count - got)
                        n = count - got;
                    SharedPtr removed = {nullptr, nullptr, {0, 0}};
                    vslot<void (*)(SharedPtr *, void *, unsigned, int)>(c.ptr, C_REMOVE_ITEM)(&removed, c.ptr, (unsigned)i, n);
                    if (!isEmptyStack(removed)) {
                        int taken = field<int>(removed.ptr, II_COUNT);
                        int sent = target ? target->deliver(removed.ptr, taken) : taken;
                        if (sent < taken) {
                            // We still own the removed stack. Restore its original
                            // slot synchronously, even if copying it just failed.
                            field<int>(removed.ptr, II_COUNT) = original - sent;
                            vslot<void (*)(void *, unsigned, SharedPtr *)>(c.ptr, C_SET_ITEM)(c.ptr, (unsigned)i, &removed);
                        }
                        got += sent;
                        changed = true;
                    }
                    release(removed);
                    learn = false;
                } else if (learn && storageStack(it)) {
                    learnKind((uintptr_t)field<void *>(it.ptr, II_ITEM), auxOfStack(it.ptr));
                }
                release(it);
            }
            if (changed)
                vslot<void (*)(void *)>(c.ptr, C_SET_CHANGED)(c.ptr);
        }
        release(c);
    }
    int id = nDisks && got < count && !(target && target->stopped) ? itemIdOf(item) : -1;
    for (int i = nDisks - 1; i >= 0 && got < count && id >= 0 && !(target && target->stopped); i--) {
        DiskAccess a;
        static DiskData d;
        DiskPayload payload;
        bool changed = false;
        if (diskOpen(level, disks[i], a) && diskRead(a.it.ptr, d, &payload)) {
            int k = diskFind(d, id, aux);
            if (k >= 0) learn = false;
            for (int n = 0; learn && n < d.n; ++n) learnKind((uintptr_t)d.id[n] << 2, d.aux[n]);
            // A debit always fits in this already validated IntArrayTag.
            // Keep the last item on disk until the hopper accepts it.
            if (k >= 0 && payload.data && payload.length && *payload.length >= 1u + 3u * (unsigned)d.n) {
                int n = d.count[k] < count - got ? d.count[k] : count - got;
                if (target)
                    n = target->deliver(target->diskSample, n);
                if (!n) {
                    diskClose(a, false);
                    break;
                }
                d.count[k] -= n;
                d.total -= n;
                if (!d.count[k]) {   // kind gone: close the gap
                    d.n--;
                    d.id[k] = d.id[d.n], d.aux[k] = d.aux[d.n], d.count[k] = d.count[d.n];
                }
                writePayload(payload.data, d);
                *payload.length = 1u + 3u * (unsigned)d.n;
                changed = true;
                got += n;
            }
        }
        diskClose(a, changed);
    }
    if (got) stockTaken(level);
    else if (learn && !(target && target->stopped)) learnedKinds(level);
    return got;
}

// ---- importer / exporter ----
static int containerSize(void *c) { return (int)vslot<unsigned (*)(void *)>(c, C_GET_SIZE)(c); }

// importer: moves up to IO_ITEMS items from the containers next to it into the network
static void importRun(void *level, int x, int y, int z)
{
    storageWalk(level, x, y, z);
    if (!snet.controllers || (!snet.nStores && !nDisks))
        return;
    int left = IO_ITEMS;
    for (int d = 0; d < 6 && left > 0; d++) {
        int sx = x + DX[d], sy = y + DY[d], sz = z + DZ[d];
        if (ourDataAt(level, sx, sy, sz) >= 0)
            continue;
        SharedPtr c = containerAt(level, sx, sy, sz);
        if (c.ptr) {
            int size = containerSize(c.ptr), first = 0, last = size - 1;
            if (nameHas(rttiName(c.ptr), "Furnace"))
                first = last = 2;   // the result only
            bool changed = false;
            for (int i = first; i <= last && left > 0; i++) {
                SharedPtr it = {nullptr, nullptr, {0, 0}};
                vslot<void (*)(SharedPtr *, void *, unsigned)>(c.ptr, C_GET_ITEM)(&it, c.ptr, (unsigned)i);
                if (storageStack(it) && !knownFull(level, field<void *>(it.ptr, II_ITEM))) {
                    int n = field<int>(it.ptr, II_COUNT);
                    int put = storageInsert(level, it.ptr, n < left ? n : left);
                    if (put > 0) {
                        SharedPtr removed = {nullptr, nullptr, {0, 0}};
                        vslot<void (*)(SharedPtr *, void *, unsigned, int)>(c.ptr, C_REMOVE_ITEM)(&removed, c.ptr, (unsigned)i, put);
                        release(removed);
                        left -= put;
                        changed = true;
                    }
                }
                release(it);
            }
            if (changed)
                vslot<void (*)(void *)>(c.ptr, C_SET_CHANGED)(c.ptr);
        }
        release(c);
    }
}

// Scan each target once. Multiple stacks of a kind are one request, even
// when that kind is absent from the network. A full chest makes no requests.
// Keep only slot numbers and immutable kind keys during this one exchange.
struct ExportRequest {
    void *item;
    int aux, slot, room, limit;
};
static int stockTarget(void *level, void *dst, int face, int left)
{
    // The largest native inventory is a double chest. Split larger custom
    // containers into windows to keep local scratch bounded.
    ExportRequest requests[54];
    int size = containerSize(dst);
    for (int base = 0; base < size && left > 0; base += 54) {
        int kinds = 0, empty = 0;
        for (int i = base; i < size && i < base + 54; ++i) {
            SharedPtr it = {};
            vslot<void (*)(SharedPtr *, void *, unsigned)>(dst, C_GET_ITEM)(&it, dst, (unsigned)i);
            if (isEmptyStack(it)) {
                ++empty;
            } else if (storageStack(it)) {
                void *item = field<void *>(it.ptr, II_ITEM);
                int aux = auxOfStack(it.ptr);
                int k = 0;
                while (k < kinds && (requests[k].item != item || requests[k].aux != aux))
                    ++k;
                if (k == kinds) {
                    int limit = vslot<int (*)(void *)>(item, ITEM_GET_MAX_STACK)(item);
                    requests[kinds++] = {item, aux, i, 0, limit < 1 ? 1 : limit > 64 ? 64 : limit};
                }
                int room = requests[k].limit - field<int>(it.ptr, II_COUNT);
                if (room > 0) requests[k].room += room;
            }
            release(it);
        }
        for (int k = 0; k < kinds && left > 0; ++k) {
            const ExportRequest &r = requests[k];
            int room = r.room + empty * r.limit;
            if (!room || knownMissing(level, r.item, r.aux))
                continue;
            SharedPtr it = {};
            vslot<void (*)(SharedPtr *, void *, unsigned)>(dst, C_GET_ITEM)(&it, dst, (unsigned)r.slot);
            if (storageStack(it) && field<void *>(it.ptr, II_ITEM) == r.item && auxOfStack(it.ptr) == r.aux) {
                ExportTarget target = {dst, face, false, it.ptr};
                // Sided inventories may refuse items even when a slot looks free.
                while (room && left && !target.stopped) {
                    int want = left < room ? left : room;
                    if (want > r.limit) want = r.limit;
                    int sent = storageExtract(level, r.item, r.aux, want, &target);
                    left -= sent;
                    room -= sent;
                    if (sent < want)
                        break;
                }
            }
            release(it);
        }
    }
    return left;
}

static void exportRun(void *level, int x, int y, int z)
{
    storageWalk(level, x, y, z);
    if (!snet.controllers || (!snet.nStores && !nDisks))
        return;
    int left = IO_ITEMS;
    for (int d = 0; d < 6 && left > 0; d++) {
        int tx = x + DX[d], ty = y + DY[d], tz = z + DZ[d];
        if (ourDataAt(level, tx, ty, tz) >= 0)
            continue;
        SharedPtr c = containerAt(level, tx, ty, tz);
        if (c.ptr)
            left = stockTarget(level, c.ptr, opposite(d), left);
        release(c);
    }
}
