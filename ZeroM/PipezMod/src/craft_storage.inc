// Journal Quick Craft, server thread only. The UI requests a quote. There is
// no tick job, persistent player reference or polling of nearby inventories.
static bool searchController(void *level, int x, int y, int z, BlockPos &result)
{
    const int radius = PIPE_CRAFT_RADIUS;
    if (x < -30000000 || x > 30000000 || z < -30000000 || z > 30000000 || y < -radius || y > 255 + radius)
        return false;
    ControllerSearch &s = layoutSlot(controllerSearch,level,x,y,z);
    LayoutQuery q(s.layout,searchStats,level);
    if (!q.enabled)
        return false; // never fall back to a lookup that could load a chunk
    if (q.matches(0,40) && (!s.found || q.variant(s.pos.x,s.pos.y,s.pos.z) == V_CONTROLLER)) {
        ++searchStats.hits;
        result = s.pos;
        return s.found;
    }

    q.start(x,y,z,0);
    int best = radius * radius;
    s.found = false;
    // Visit each shell once. Stop when every remaining block is farther
    // away. Break equal Euclidean distances by world X, Y, Z in that order.
    for (int r = 0; r*r <= best; ++r) {
        for (int dx = -r; dx <= r; ++dx)
            for (int dy = -r; dy <= r; ++dy) {
                int d = dx*dx + dy*dy;
                if (d > best || y+dy < 0 || y+dy > 255)
                    continue;
                bool edge = dx == -r || dx == r || dy == -r || dy == r;
                for (int dz = -r; dz <= r; dz += edge ? 1 : 2*r) {
                    int distance = d + dz*dz;
                    if (distance > best || q.variant(x+dx,y+dy,z+dz) != V_CONTROLLER)
                        continue;
                    BlockPos p = {x+dx,y+dy,z+dz};
                    if (!s.found || distance < best ||
                        (p.x != s.pos.x ? p.x < s.pos.x : p.y != s.pos.y ? p.y < s.pos.y : p.z < s.pos.z)) {
                        s.found = true;
                        s.pos = p;
                        best = distance;
                    }
                }
            }
    }
    q.publish();
    result = s.pos;
    return s.found && s.layout.level == level;
}

static bool craftNetwork(void *level, const BlockPos &p, bool fresh)
{
    // A disconnected or ambiguous nearest controller cannot authorize a
    // withdrawal from a different network, even if that network has stock.
    if (storageWalk(level,p.x,p.y,p.z,fresh) && snet.controllers == 1 &&
        snet.ctrl.x == p.x && snet.ctrl.y == p.y && snet.ctrl.z == p.z)
        return true;
    storageSelection = {};
    return false;
}

static int apiCraftStock(void *level, int x, int y, int z, int *ctrl, PipeCraftItem *items, int n)
{
    craftQuote.keys = 0;
    storageSelection = {};
    if (n < 0 || n > PIPE_CRAFT_KEYS || (n && !items))
        return 0;
    for (int i = 0; i < n; ++i)
        items[i].count = 0;
    if (!level || !ctrl)
        return 0;
    for (int i = 0; i < n; ++i)
        if (items[i].id <= 0 || items[i].aux < 0 || !itemById(items[i].id))
            return 0;
    BlockPos p;
    if (!searchController(level,x,y,z,p) || !craftNetwork(level,p,false))
        return 0;
    if (n) {
        Totals totals;
        int kinds;
        storageTotals(level,totals,kinds,items,n);
        for (int i = 0; i < n; ++i) {
            TypeCount *kind = stockKind(itemById(items[i].id),items[i].aux);
            if (kind)
                items[i].count = kind->count;
        }
    }
    ctrl[0] = p.x;
    ctrl[1] = p.y;
    ctrl[2] = p.z;
    craftQuote.serial = storageSelection.serial;
    craftQuote.tick = controllerSearch[0].layout.last;
    craftQuote.disks = nDisks;
    return 1;
}

// Each occupied square of the 3x3 recipe can require at most one unit.
// Consequently we can touch at most nine chest slots and disk lines total.
struct CraftDebit {
    static const int LIMIT = 9;
    struct Need { void *item; int id, aux, left; } needs[LIMIT];
    struct Slot {
        void *container;
        unsigned index;
        Need *need;
        int original, take;
        SharedPtr saved;

        bool matches(const SharedPtr &it, int count) const
        {
            return !count ? isEmptyStack(it) : storageStack(it) && field<void *>(it.ptr, II_ITEM) == need->item &&
                   auxOfStack(it.ptr) == need->aux && field<int>(it.ptr, II_COUNT) == count;
        }
        bool contains(int count) const
        {
            SharedPtr now = {};
            vslot<void (*)(SharedPtr *,void *,unsigned)>(container,C_GET_ITEM)(&now,container,index);
            bool ok = matches(now,count);
            release(now);
            return ok;
        }
        bool remove()
        {
            SharedPtr out = {};
            vslot<void (*)(SharedPtr *,void *,unsigned,int)>(container,C_REMOVE_ITEM)(&out,container,index,take);
            bool ok = matches(out,take) && contains(original-take);
            release(out);
            return ok;
        }
        bool restore()
        {
            vslot<void (*)(void *,unsigned,SharedPtr *)>(container,C_SET_ITEM)(container,index,&saved);
            return contains(original);
        }
    } slots[LIMIT];
    SharedPtr containers[LIMIT];
    struct Drive { DiskAccess access; DiskPayload payload; } drives[LIMIT];
    struct Line { int *count; int take; } lines[LIMIT];
    int nNeeds, remaining, nSlots, nContainers, nDrives, nLines;

    bool request(const PipeCraftItem *items, int n, int keys)
    {
        for (int i = 0; i < n; ++i) {
            const PipeCraftItem &r = items[i];
            if (r.id <= 0 || r.aux < 0 || r.count <= 0 || r.count > LIMIT - remaining)
                return false;
            void *item = itemById(r.id);
            TypeCount *kind = item ? stockKind(item,r.aux) : nullptr;
            if (!kind || kind >= types + keys || r.count > kind->count)
                return false;
            for (int j = 0; j < i; ++j)
                if (needs[j].item == item && needs[j].aux == r.aux)
                    return false;
            needs[nNeeds++] = {item,r.id,r.aux,r.count};
            remaining += r.count;
        }
        return true;
    }
    int reserve(Need &key, int available)
    {
        int take = key.left < available ? key.left : available;
        key.left -= take;
        remaining -= take;
        return take;
    }

    // Preflight every input before the first write. Keep independent native
    // copies because removeItem can mutate the original stack in place.
    bool stage(void *level)
    {
        for (int s = snet.nStores-1; s >= 0 && remaining; --s) {
            const Store &p = snet.stores[s];
            SharedPtr &owner = containers[nContainers++];
            owner = containerAt(level,p.x,p.y,p.z);
            // A double chest may get a new CompoundContainer wrapper on
            // each lookup. Its block pair was checked on the fresh walk.
            if (!owner.ptr || (!p.compound && reinterpret_cast<uintptr_t>(owner.ptr) != craftQuote.containers[s]))
                return false;
            int before = nSlots;
            for (int i = containerSize(owner.ptr)-1; i >= 0 && remaining; --i) {
                SharedPtr it = {};
                vslot<void (*)(SharedPtr *,void *,unsigned)>(owner.ptr,C_GET_ITEM)(&it,owner.ptr,(unsigned)i);
                if (storageStack(it)) {
                    for (int j = 0; j < nNeeds; ++j) {
                        Need &key = needs[j];
                        if (!key.left || key.item != field<void *>(it.ptr,II_ITEM) || key.aux != auxOfStack(it.ptr))
                            continue;
                        int count = field<int>(it.ptr,II_COUNT);
                        Slot &slot = slots[nSlots++];
                        slot = {owner.ptr,(unsigned)i,&key,count,reserve(key,count),{}};
                        gameFn<void (*)(SharedPtr *,void *)>(FN_ITEMINSTANCE_COPY)(&slot.saved,it.ptr);
                        if (!slot.matches(slot.saved,count)) {
                            release(it);
                            return false;
                        }
                        break;
                    }
                }
                release(it);
            }
            if (before == nSlots)
                release(containers[--nContainers]);
        }
        for (int i = nDisks-1; i >= 0 && remaining; --i) {
            Drive &drive = drives[nDrives++];
            if (!diskOpen(level,disks[i],drive.access) ||
                reinterpret_cast<uintptr_t>(drive.access.it.ptr) != craftQuote.diskItems[i])
                return false;
            int before = nLines;
            if (readDiskPayload(drive.access.it.ptr,drive.payload) && drive.payload.data) {
                int *data = drive.payload.data;
                for (int j = 0; j < nDrives-1; ++j)
                    if (drives[j].payload.data == data)
                        return false;
                // readDiskPayload validated the raw array length. diskRead
                // skips zero counts, so take addresses from the actual tag.
                for (int k = 0; k < data[0] && remaining; ++k) {
                    int *line = data + 1 + 3*k;
                    if (line[2] <= 0)
                        continue;
                    for (int j = 0; j < nNeeds; ++j) {
                        Need &key = needs[j];
                        if (key.left && wsids::gameItem(key.id) == line[0] && key.aux == line[1]) {
                            lines[nLines++] = {line+2,reserve(key,line[2])};
                            break;
                        }
                    }
                }
            }
            if (before == nLines)
                diskClose(drives[--nDrives].access,false);
        }
        return !remaining;
    }

    // No disk or NBT write until all fallible operations, including the bag
    // callback, have succeeded. Debits can only shorten an existing array.
    void commitDisks()
    {
        for (int i = 0; i < nLines; ++i)
            *lines[i].count -= lines[i].take;
        for (int i = 0; i < nDrives; ++i) {
            DiskPayload &payload = drives[i].payload;
            int *a = payload.data;
            int keep = 0;
            for (int k = 0; k < a[0]; ++k) {
                if (a[3+3*k] <= 0)
                    continue;
                if (k != keep)
                    for (int j = 1; j <= 3; ++j)
                        a[j+3*keep] = a[j+3*k];
                ++keep;
            }
            a[0] = keep;
            *payload.length = 1u + 3u * (unsigned)keep;
        }
    }
    int finish(bool staged, int (*deliver)(void *), void *context)
    {
        int result = 0, written = 0;
        if (staged) {
            while (written < nSlots && staged)
                staged = slots[written++].remove();
            if (staged)
                result = deliver(context);
            if (result == 1)
                commitDisks();
            else
                for (int i = written-1; i >= 0; --i)
                    if (!slots[i].restore())
                        result = -1;
        }
        for (int i = 0; i < nSlots; ++i)
            release(slots[i].saved);
        for (int i = 0; i < nContainers; ++i) {
            void *c = containers[i].ptr;
            if (written && c)
                vslot<void (*)(void *)>(c,C_SET_CHANGED)(c);
            release(containers[i]);
        }
        for (int i = 0; i < nDrives; ++i)
            diskClose(drives[i].access,result == 1);
        return result == 0 || result == 1 ? result : -1;
    }
};

static int apiCraftSpend(void *level, const int *ctrl, const PipeCraftItem *items, int n,
                         int (*deliver)(void *), void *context)
{
    int keys = craftQuote.keys;
    craftQuote.keys = 0; // a quote authorizes exactly one attempt
    checkWorld();
    const StorageSelection &s = storageSelection;
    const BlockPos p = s.origin;
    if (!keys || !level || !ctrl || !items || n <= 0 || n > CraftDebit::LIMIT || !deliver ||
        level != s.level || s.world != observedWorld || s.change != layoutChanges || s.pending ||
        s.serial != craftQuote.serial || !s.layout || s.layout->used != s.serial ||
        p.x != ctrl[0] || p.y != ctrl[1] || p.z != ctrl[2])
        return 0;
    LayoutQuery search(controllerSearch[0].layout,searchStats,level);
    if (search.tick != craftQuote.tick || !search.matches(0,40))
        return 0;
    if (s.layout->level) {
        LayoutQuery network(*s.layout,storageStats,level);
        if (!network.matches(0,72))
            return 0; // never change the inventory set on a chunk transition
    }
    CraftDebit debit = {};
    // Rebuild on the write path to catch removed interior cables even if a
    // world operation suppressed the usual neighbour notifications.
    if (!debit.request(items,n,keys) || !craftNetwork(level,p,true) || nDisks != craftQuote.disks)
        return 0;
    return debit.finish(debit.stage(level),deliver,context);
}
