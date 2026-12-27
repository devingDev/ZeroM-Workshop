// ---- grid: a 54-slot SimpleContainer shown in the chest screen; its slots are a view of the network ----
// Every change the player makes (take, put, shift-click) ends in Container::setChanged: we compare the
// slots with the last view and take the difference out of / put it into the network. The view is
// rebuilt from the network every GRID_REFRESH ticks while open (the grid block ticks for that).
// More than 54 kinds: the right stick scrolls the view one row up / down (hold to repeat; ZeroM mod API v8).
// Only ordinary stacks appear here. Never project a tagged stack as its plain counterpart.
static const uint32_t FN_SIMPLECONTAINER_CTOR = 0x813EA402;     // (this, int nameId, const wstring&, bool custom, int size)
static const uint32_t SIMPLECONTAINER_SIZE = 0x50;
static const uint32_t REFCOUNT_SIMPLECONTAINER_VT = 0x81D8AF3C; // std::_Ref_count<SimpleContainer> vtable
static const int P_GET_ITEM_IN_HAND = 329;   // Player vtable +0x524: (shared_ptr<ItemInstance>* out, this, hand)
static const int P_OPEN_CONTAINER = 404;                        // Player vtable +0x650 openContainer(shared_ptr<Container>*)
static const int SC_SLOTS = 26;
static const int GRID_SLOTS = 54, DRIVE_SLOTS = 9;

struct Grid {
    void *container;   // our SimpleContainer (we hold one shared_ptr use), null if none
    void *ctrl;
    bool open;
    bool busy;         // we are changing the slots ourselves: no diff
    bool warned;       // a quick move can ask all 54 slots about the same rejected stack
    void *player;
    int x, y, z;       // the grid block
    void *viewItem[GRID_SLOTS];
    int viewAux[GRID_SLOTS], viewCount[GRID_SLOTS];
    char16_t query[40];
    int sort;
    bool horizontal;
    int row;           // first row of kinds shown (scrolling)
    int rows;          // rows of kinds in the network at the last refresh
    int ticks;         // ticks since opened
    int lastDir;       // right stick: -1 up, 1 down, 0 centre
    int held;          // ticks it has been pushed
    bool wireless;     // opened by a Wireless Grid: x y z is the controller (any distance / dimension)
    void *level;       // the network's level
    void *wirelessIi;  // the Wireless Grid's ItemInstance: its inventoryTick runs the screen
};
static Grid grid;
static void **gridVtable = nullptr, **gridVtableFrom = nullptr;
static void *origStillValid = nullptr;

// Returns whether the slot has extra data, even when ID and aux match another item.
static bool readSlot(void *c, int i, void *&item, int &aux, int &count)
{
    SharedPtr it = {nullptr, nullptr, {0, 0}};
    vslot<void (*)(SharedPtr *, void *, unsigned)>(c, C_GET_ITEM)(&it, c, (unsigned)i);
    bool tagged = false;
    if (isEmptyStack(it)) {
        item = nullptr, aux = 0, count = 0;
    } else {
        item = field<void *>(it.ptr, II_ITEM), aux = auxOfStack(it.ptr), count = field<int>(it.ptr, II_COUNT);
        tagged = field<void *>(it.ptr, II_TAG) != nullptr;
    }
    release(it);
    return tagged;
}

static bool setSlot(void *c, int i, void *item, int aux, int count)
{
    if (!item || count <= 0) {
        SharedPtr old = {nullptr, nullptr, {0, 0}};
        vslot<void (*)(SharedPtr *, void *, unsigned)>(c, C_REMOVE_NO_UPDATE)(&old, c, (unsigned)i);
        release(old);
        return true;
    }
    alignas(8) unsigned char raw[0x48];   // only read by the copy
    sceClibMemset(raw, 0, sizeof raw);
    gameFn<void *(*)(void *, void *, int, int)>(FN_ITEMINSTANCE_CTOR)(raw, item, count, aux);
    SharedPtr st = {nullptr, nullptr, {0, 0}};
    gameFn<void (*)(SharedPtr *, void *)>(FN_ITEMINSTANCE_COPY)(&st, raw);
    bool ok = !isEmptyStack(st);
    if (ok)
        vslot<void (*)(void *, unsigned, SharedPtr *)>(c, C_SET_ITEM)(c, (unsigned)i, &st);
    release(st);
    return ok;
}

static void *levelOfPlayer(void *player) { return player ? field<void *>(player, 0xFC) : nullptr; }   // Entity::level

// puts n items into the player's inventory (stacking, then empty slots); returns how many did not fit
static int giveBack(void *player, void *item, int aux, int n)
{
    void *inv = field<void *>(player, 0x60C);
    int maxStack = vslot<int (*)(void *)>(item, ITEM_GET_MAX_STACK)(item);
    for (int pass = 0; pass < 2 && n > 0; pass++)
        for (int i = 0; i < 36 && n > 0; i++) {
            void *it;
            int a, c;
            if (readSlot(inv, i, it, a, c))
                continue;
            if (pass == 0 && it == item && a == aux && c < maxStack) {
                int k = maxStack - c < n ? maxStack - c : n;
                if (setSlot(inv, i, item, aux, c + k))
                    n -= k;
            } else if (pass == 1 && !it) {
                int k = maxStack < n ? maxStack : n;
                if (setSlot(inv, i, item, aux, k))
                    n -= k;
            }
        }
    return n;
}

// rebuild the view from the network: all kinds sorted by count (most first; ties by item id, so equal
// kinds don't swap places), one stack each, the 54 starting at row `grid.row`
// The native table has 2,256 entries. Split the old 32-bit ID array into
// signed IDs (-1 is unknown) and a permutation of up to 512 entries.
static int16_t gridIds[MAX_TYPES];
static uint16_t gridOrder[MAX_TYPES];

struct GridKey { void *item; int aux; char16_t name[48]; };
static GridKey gridKeys[MAX_TYPES];

static bool kindBefore(int a, int b)
{
#ifdef GRID_COUNT_COMPARISONS
    ++gridComparisons;
#endif
    if (grid.sort == 1) {
        for (int j = 0; j < 48; ++j) {
            char16_t ca = pipez::fold(gridKeys[a].name[j]), cb = pipez::fold(gridKeys[b].name[j]);
            if (ca != cb) return ca < cb;
            if (!ca) break;
        }
    } else if (types[a].count != types[b].count)
        return grid.sort == 2 ? types[a].count < types[b].count : types[a].count > types[b].count;
    int ia = gridIds[a], ib = gridIds[b];
    return ia != ib ? ia < ib : types[a].aux < types[b].aux;
}

// All counts are collected live. Reuse just the previous ordering, which
// is usually still correct when a player scrolls or machines add stock.
// For a changed ranking use a bounded merge sort. The totals index is
// finished in this path, so no extra allocation or recursion is needed.
static void rankGrid(int size)
{
    static int lastSize;
    if (size != lastSize) {
        for (int i = 0; i < size; ++i) gridOrder[i] = (uint16_t)i;
        lastSize = size;
    }
    int i = 1;
    while (i < size && !kindBefore(gridOrder[i],gridOrder[i-1])) ++i;
    if (i >= size) return;

    uint16_t *from = gridOrder, *to = typeScratch;
    for (int run = 1; run < size; run *= 2) {
        for (int start = 0; start < size; start += 2*run) {
            int mid = start+run < size ? start+run : size;
            int end = start+2*run < size ? start+2*run : size;
            int a = start, b = mid;
            for (int k = start; k < end; ++k) {
                bool right = b < end && (a == mid || kindBefore(from[b],from[a]));
                to[k] = right ? from[b++] : from[a++];
            }
        }
        uint16_t *swap = from;
        from = to;
        to = swap;
    }
    if (from != gridOrder)
        sceClibMemcpy(gridOrder,from,size * sizeof(*from));
}

static int visibleKinds(int nTypes)
{
    for (int k = 0; k < nTypes; ++k) {
        GridKey &key = gridKeys[k];
        if (key.item != types[k].item || key.aux != types[k].aux) {
            key.item = types[k].item;
            key.aux = types[k].aux;
            key.name[0] = 0;
            gridIds[k] = (int16_t)itemIdOf(key.item);
        }
        if ((grid.sort == 1 || grid.query[0]) && !key.name[0])
            appendItemName(key.name,0,48,key.item,key.aux);
    }
    rankGrid(nTypes);
    int n = 0;
    for (int i = 0; i < nTypes; ++i) {
        int k = gridOrder[i];
        if (types[k].count > 0 && (!grid.query[0] || pipez::contains(gridKeys[k].name,grid.query)))
            typeScratch[n++] = (uint16_t)k;
    }
    return n;
}

static void gridRefresh()
{
    void *level = grid.level;
    if (!grid.container || !level)
        return;
    storageWalk(level, grid.x, grid.y, grid.z);
    Totals t;
    int nTypes;
    storageTotals(level, t, nTypes);
    int n = visibleKinds(nTypes);
    // the view's last slot always stays empty: with every slot showing a kind (as at most one full stack)
    // there'd be no room to put anything in (quick move does nothing); so rows count one slot more
    grid.rows = (n + 1 + 8) / 9;
    int maxRow = grid.rows > 6 ? grid.rows - 6 : 0;
    if (grid.row > maxRow)
        grid.row = maxRow;
    if (grid.row < 0)
        grid.row = 0;
    grid.busy = true;
    for (int i = 0; i < GRID_SLOTS; i++) {
        int idx = grid.row * 9 + i;
        void *item = nullptr;
        int aux = 0, count = 0;
        if (idx < n && i != GRID_SLOTS - 1) {
            TypeCount &k = types[typeScratch[idx]];
            item = k.item, aux = k.aux;
            int maxStack = vslot<int (*)(void *)>(item, ITEM_GET_MAX_STACK)(item);
            count = k.count < maxStack ? k.count : maxStack;
        }
        if (item != grid.viewItem[i] || aux != grid.viewAux[i] || count != grid.viewCount[i]) {
            if (setSlot(grid.container, i, item, aux, count))
                grid.viewItem[i] = item, grid.viewAux[i] = aux, grid.viewCount[i] = count;
        }
    }
    grid.busy = false;
}

// right stick up / down while the grid is open: scroll one row (like the creative inventory)
static void gridScroll(int delta)
{
    int maxRow = grid.rows > 6 ? grid.rows - 6 : 0;
    int row = grid.row + delta;
    if (row < 0)
        row = 0;
    if (row > maxRow)
        row = maxRow;
    if (row == grid.row)
        return;
    grid.row = row;
    gridRefresh();
}

// polled every tick: one row at once, then after 6 ticks held every 3 ticks (every tick pushed all the way)
static void gridPollStick()
{
    if (zm->apiVersion < 8 || !zm->getSticks)
        return;
    uint32_t sticks = zm->getSticks();
    int rx = (sticks >> 16) & 255, ry = sticks >> 24;
    bool sideways = (rx < 40 || rx > 216) && ry >= 64 && ry <= 192;
    if (sideways && !grid.horizontal) {
        grid.sort = (grid.sort + (rx < 40 ? 2 : 1)) % 3;
        grid.row = 0;
        gridRefresh();
        LOG("grid order %d",grid.sort);
    }
    grid.horizontal = sideways;
    int dir = ry < 64 ? -1 : ry > 192 ? 1 : 0;
    bool full = ry < 16 || ry > 240;
    if (dir != grid.lastDir)
        grid.held = 0;
    if (dir && (grid.held == 0 || (grid.held >= 6 && (full || grid.held % 3 == 0))))
        gridScroll(dir);
    grid.held = dir ? grid.held + 1 : 0;
    grid.lastDir = dir;
}

// EU 1.84 checks ChestMenu::stillValid before both takeAll and clicked
// (0x8185F85A). ChestMenu calls Container slot 14 at 0x810FDA0E.
// Reconcile on the server thread before vanilla can remove the projected
// items. Never reorder, replace or grow a stack under the player's cursor.
static bool gridStillValid(void *self, void *player)
{
    if (!reinterpret_cast<bool (*)(void *, void *)>(origStillValid)(self, player))
        return false;
    if (self != grid.container)
        return containerSize(self) == DRIVE_SLOTS;  // Drive/filter, never a stale Grid
    if (!grid.open || !grid.level || !grid.player || !levelOfPlayer(grid.player) ||
        !field<void *>(grid.player, 0x60C))
        return false;
    if (grid.busy)
        return true;
    void *level = grid.level;
    int data = ourDataAt(level, grid.x, grid.y, grid.z);
    if (data != V_GRID && data != V_CONTROLLER)
        return false;
    storageWalk(level, grid.x, grid.y, grid.z);
    if (!snet.controllers)
        return false;
    Totals totals;
    int nTypes;
    storageTotals(level, totals, nTypes);
    grid.warned = false;
    grid.busy = true;
    for (int i = 0; i < GRID_SLOTS; ++i) {
        if (!grid.viewItem[i])
            continue;
        int available = 0;
        if (TypeCount *kind = stockKind(grid.viewItem[i],grid.viewAux[i])) {
            // A split stack may occupy several slots before the next refresh.
            available = kind->count < grid.viewCount[i] ? kind->count : grid.viewCount[i];
            kind->count -= available;
        }
        if (available == grid.viewCount[i])
            continue;
        if (available) {
            SharedPtr it = {};
            vslot<void (*)(SharedPtr *, void *, unsigned)>(self, C_GET_ITEM)(&it, self, (unsigned)i);
            bool matches = storageStack(it) && field<void *>(it.ptr, II_ITEM) == grid.viewItem[i] &&
                           auxOfStack(it.ptr) == grid.viewAux[i] && field<int>(it.ptr, II_COUNT) >= available;
            if (matches)
                field<int>(it.ptr, II_COUNT) = available;
            release(it);
            if (!matches) {
                grid.busy = false;
                return false;
            }
        } else {
            setSlot(self, i, nullptr, 0, 0);
            grid.viewItem[i] = nullptr;
            grid.viewAux[i] = 0;
        }
        grid.viewCount[i] = available;
    }
    grid.busy = false;
    return true;
}

static void gridWarnTagged()
{
    if (!grid.warned) {
        grid.warned = true;
        tell(grid.player, "Items with extra data need a chest or a direct Item Pipe.");
    }
}

// Slot::mayPlace on a normal chest does not consult Container::canPlaceItem.
// Give just the Grid's server slots a shared private copy, leaving player
// slots, the drive, the filter and ordinary chests unchanged.
static const uint32_t GRID_SLOT_VT = 0x81D53330;
static const int GRID_SLOT_METHODS = 20, GRID_SLOT_MAY_PLACE = 6;
static void **gridSlotMethods;
static bool gridMayPlace(void *, SharedPtr *stack)
{
    if (!stack || isEmptyStack(*stack) || storageStack(*stack))
        return true;
    if (grid.open)
        gridWarnTagged();
    return false;
}

static bool guardGridSlots(void *menu)
{
    if (!menu)
        return false;
    void **slots = field<void **>(menu, 0x18);
    void **end = field<void **>(menu, 0x18 + sizeof(void *));
    if (!slots || !end || end - slots < GRID_SLOTS)
        return false;
    void **original = static_cast<void **>(gameText(GRID_SLOT_VT));
    for (int i = 0; i < GRID_SLOTS; ++i)
        if (!slots[i] || *static_cast<void ***>(slots[i]) != original ||
            field<void *>(slots[i], 2 * sizeof(void *)) != grid.container)
            return false;
    if (!gridSlotMethods) {
        void **copy = static_cast<void **>(gameNew((GRID_SLOT_METHODS + 2) * sizeof(void *)));
        if (!copy)
            return false;
        sceClibMemcpy(copy, original - 2, (GRID_SLOT_METHODS + 2) * sizeof(void *));
        gridSlotMethods = copy + 2;
        gridSlotMethods[GRID_SLOT_MAY_PLACE] = reinterpret_cast<void *>(gridMayPlace);
    }
    for (int i = 0; i < GRID_SLOTS; ++i)
        *static_cast<void ***>(slots[i]) = gridSlotMethods;
    return true;
}

static void restoreGridMethods()
{
    // A closing menu may outlive module_stop. Restore the game-owned
    // tables themselves so no late callback can enter this module.
    if (gridSlotMethods)
        gridSlotMethods[GRID_SLOT_MAY_PLACE] = static_cast<void **>(gameText(GRID_SLOT_VT))[GRID_SLOT_MAY_PLACE];
    if (gridVtable && gridVtableFrom)
        sceClibMemcpy(gridVtable, gridVtableFrom, SC_SLOTS * sizeof(void *));
}

// Take the original stack (including all tags) out of the view and give it
// back to the player after the click.
static void returnGridItems(int i, int count, bool whole)
{
    SharedPtr it = {};
    if (whole)
        vslot<void (*)(SharedPtr *, void *, unsigned)>(grid.container, C_REMOVE_NO_UPDATE)(
            &it, grid.container, (unsigned)i);
    else
        vslot<void (*)(SharedPtr *, void *, unsigned, int)>(grid.container, C_REMOVE_ITEM)(
            &it, grid.container, (unsigned)i, count);
    returnLater(grid.player, it);
}

// the player changed the grid's slots: move the difference between the network and the player
static void gridApplyChange()
{
    void *level = grid.level;
    if (!level)
        return;
    void *curItem[GRID_SLOTS];
    int curAux[GRID_SLOTS], curCount[GRID_SLOTS];
    grid.busy = true;
    for (int i = 0; i < GRID_SLOTS; i++) {
        if (readSlot(grid.container, i, curItem[i], curAux[i], curCount[i])) {
            // Some native changes bypass mayPlace. Never fold such a stack
            // into an ID/aux delta, even if it replaced a matching item.
            returnGridItems(i, curCount[i], true);
            curItem[i] = nullptr, curAux[i] = curCount[i] = 0;
            gridWarnTagged();
        }
    }
    // every kind in the old or the new view, once
    void *kindItem[2 * GRID_SLOTS];
    int kindAux[2 * GRID_SLOTS], nKinds = 0;
    for (int i = 0; i < 2 * GRID_SLOTS; i++) {
        void *item = i < GRID_SLOTS ? grid.viewItem[i] : curItem[i - GRID_SLOTS];
        int aux = i < GRID_SLOTS ? grid.viewAux[i] : curAux[i - GRID_SLOTS];
        bool seen = !item;
        for (int k = 0; k < nKinds && !seen; k++)
            seen = kindItem[k] == item && kindAux[k] == aux;
        if (!seen)
            kindItem[nKinds] = item, kindAux[nKinds++] = aux;
    }
    storageWalk(level, grid.x, grid.y, grid.z);
    for (int k = 0; k < nKinds; k++) {
        void *item = kindItem[k];
        int aux = kindAux[k], before = 0, after = 0;
        for (int j = 0; j < GRID_SLOTS; j++) {
            if (grid.viewItem[j] == item && grid.viewAux[j] == aux)
                before += grid.viewCount[j];
            if (curItem[j] == item && curAux[j] == aux)
                after += curCount[j];
        }
        int delta = after - before;
        if (delta < 0) {   // taken out of the grid
            int got = storageExtract(level, item, aux, -delta);
            if (got < -delta)
                LOG("grid: %d items were no longer in the network", -delta - got);
        } else if (delta > 0) {   // put into the grid
            alignas(8) unsigned char raw[0x48];
            sceClibMemset(raw, 0, sizeof raw);
            gameFn<void *(*)(void *, void *, int, int)>(FN_ITEMINSTANCE_CTOR)(raw, item, 1, aux);
            int put = storageInsert(level, raw, delta);
            int rest = delta - put;
            if (rest > 0) {   // network full: out of the grid again, back to the player
                for (int j = GRID_SLOTS - 1; j >= 0 && rest > 0; j--)
                    if (curItem[j] == item && curAux[j] == aux) {
                        int n = curCount[j] < rest ? curCount[j] : rest;
                        returnGridItems(j, n, n == curCount[j]);
                        curCount[j] -= n;
                        rest -= n;
                        if (!curCount[j])
                            curItem[j] = nullptr, curAux[j] = 0;
                    }
                bool kinds = diskKindsFull(level, item, aux);
                LOG("grid: refused %d of %d x %d:%d (%s)", delta - put, delta, itemIdOf(item), aux,
                    kinds ? "disk kinds" : "full");
                tell(grid.player, !nDisks && !snet.nStores ? "No storage. Add a chest or a Storage Disk." :
                                  kinds ? "Disk has no room for another kind of item. Add a disk or chest." :
                                  "Storage is full.");
            }
        }
    }
    for (int i = 0; i < GRID_SLOTS; i++)
        grid.viewItem[i] = curItem[i], grid.viewAux[i] = curAux[i], grid.viewCount[i] = curCount[i];
    grid.busy = false;
}
