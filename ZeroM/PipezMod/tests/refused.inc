// The native quick move (0x8101B2F4, 0x810FE2D8) empties the source stack,
// writes the Grid slot, calls us, then clears the source slot if its stack
// has count 0. Anything handed back into that slot too early is deleted.
static void quickMove(int from)
{
    // The game holds on to the old stack object. Its count stays 0 even when
    // the slot has been given a different stack in the meantime.
    Stack old = inventory.slots[from];
    assert(old.item && old.count > 0);
    auto take = [&](int n) {
        old.count -= n;
        inventory.slots[from].count = old.count;
    };
    for (int i = 0; i < GRID_SLOTS && old.count; ++i) {
        Stack &d = screen.slots[i];
        int room = d.item && d.item == old.item && d.aux == old.aux && d.tag == old.tag ? limit(d.item) - d.count : 0;
        if (room <= 0) continue;
        int n = room < old.count ? room : old.count;
        take(n);
        d.count += n;
        gridApplyChange();
    }
    for (int i = 0; i < GRID_SLOTS && old.count; ++i) {
        if (screen.slots[i].item) continue;
        screen.slots[i] = old;
        take(old.count);
        gridApplyChange();
        break;
    }
    if (!old.count) inventory.slots[from] = {};
}

static int held(int id)
{
    int n = 0;
    for (const Stack &s : inventory.slots) if (s.item && itemIdOf(s.item) == id) n += s.count;
    for (const Stack &s : dropped) if (itemIdOf(s.item) == id) n += s.count;
    return n;
}

static void fillKinds(int n, int each)
{
    reset(true);
    world.erase({0,Y-1,0});  // only the disk
    storageWalk(&level,0,Y,0);
    for (int i = 0; i < n; ++i) assert(apiInsert(&level,400+i,0,each) == each);
    gridRefresh();
}

static void refusedDeposits()
{
    int trips = 0;
    // Every source slot, with the rest of the bag full or free, on a disk
    // that has run out of kinds and on one that has run out of space.
    for (int from = 0; from < 36; ++from)
        for (int full = 0; full < 2; ++full)
            for (int count : {1,37,64})
                for (int room : {-1,0,5}) {
                    if (room < 0) fillKinds(DISK_MAX_KINDS,1);
                    else fillKinds(1,1000 - room);
                    for (int i = 0; full && i < 36; ++i) inventory.slots[i] = stack(1,64);
                    inventory.slots[from] = stack(IRON,count);
                    warnings = 0;
                    quickMove(from);
                    int took = room < count ? room < 0 ? 0 : room : count;
                    assert(apiCount(&level,IRON,0) == took && warnings == (took < count));
                    nextTick();
                    assert(held(IRON) == count - took && dropped.empty());
                    assert(!full || took == count || inventory.slots[from].count == count - took);
                    // Kinds that are already stored still fit.
                    if (room < 0) {
                        inventory.slots[from] = stack(400,7);
                        quickMove(from);
                        assert(apiCount(&level,400,0) == 8 && held(400) == 0 && !queuedTask);
                    }
                    ++trips;
                }

    // A full task queue or another player's tick only delays the return.
    fillKinds(DISK_MAX_KINDS,1);
    inventory.slots[3] = stack(IRON,9);
    queueFull = true;
    quickMove(3);
    assert(nHeldReturns == 1 && !queuedTask && held(IRON) == 0);
    int stranger;
    flushReturns(&stranger);
    assert(nHeldReturns == 1);
    flushReturns(&player);
    assert(!nHeldReturns && held(IRON) == 9);

    // Kinds are no longer the limit of a normal disk, and an old one goes on.
    for (int old : {62,63,64,200,511}) {
        fillKinds(old,1);
        assert(apiInsert(&level,IRON,0,5) == 5 && disk.n == old+1 && disk.total == old+5);
        int kinds, total;
        assert(diskSummary(&diskItem,kinds,total) && kinds == old+1 && total == old+5);
        for (int i = 0; i < old; ++i) assert(apiCount(&level,400+i,0) == 1);
        assert(diskKindsFull(&level,itemById(1100),0) == (old+1 == DISK_MAX_KINDS));
    }
    fillKinds(DISK_MAX_KINDS,1);
    assert(diskKindsFull(&level,itemById(IRON),0) && !diskKindsFull(&level,itemById(400),0));
    std::printf("PASS  %d refused quick moves kept every item, 63-kind disks grow to %d kinds\n",trips,int(DISK_MAX_KINDS));
}
