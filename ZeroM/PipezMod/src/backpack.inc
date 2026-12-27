// ---- Backpack (item 1016): 27 slots that travel with the item ----
// The contents live in the item's own tag as the game's "Items" list, written and read by the functions
// every chest and shulker box uses. Whole stacks keep their enchantments, damage and names.
//
// Rules that keep items from being lost or doubled:
//  * every change is written to the item at once, so dying or losing power never needs a "close" event
//  * the bag's own slot is locked while it is open, and before each click we check that the very same
//    ItemInstance is still in that slot. If it isn't, the screen closes and nothing is written.
//  * bags, shulker boxes and Storage Disks stay out. That also keeps the item small enough to send.
//  * a refused stack goes back on the next tick, never inside the click (see returns.inc)
static const int BACKPACK_ID = 1016;   // 1024..1086 belong to block items
static const int BAG_SLOTS = 27;
static const uint32_t FN_SAVE_ITEMS = 0x81129E24;   // (CompoundTag*, list*, bool also when empty) writes "Items"
static const uint32_t FN_LOAD_ITEMS = 0x8112A222;   // (CompoundTag*, list*) reads it
static const uint32_t FN_TAG_TYPE = 0x8110280E;     // int (CompoundTag*, const wstring&): 9 is a list
static const uint32_t SIMPLECONTAINER_ITEMS = 0x28; // the container's NonNullList
static const int SLOT_MAY_PLACE = 6, SLOT_MAY_PICKUP = 16, MENU_SLOT_METHODS = 20;
static const int SHULKER_FIRST = 219, SHULKER_LAST = 234;

struct Backpack {
    void *container, *ctrl;   // the view (we hold one reference)
    SharedPtr stack;          // the bag itself (one more)
    void *player;
    int slot;                 // its place in the player's inventory
    bool open, busy, warned, resync;
};
static Backpack bag;
static void *backpackItem;
static void **bagSlotMethods, **bagLockMethods;

static bool bagAccepts(void *ii)
{
    void *item = field<void *>(ii, II_ITEM);
    int id = itemIdOf(item);
    return item != backpackItem && diskTier(item) < 0 && (id < SHULKER_FIRST || id > SHULKER_LAST);
}

// Is the same bag still where it was opened?
static bool bagHeld()
{
    void *inv = bag.player && bag.stack.ptr ? field<void *>(bag.player, 0x60C) : nullptr;
    if (!inv)
        return false;
    SharedPtr now = {};
    vslot<void (*)(SharedPtr *, void *, unsigned)>(inv, C_GET_ITEM)(&now, inv, (unsigned)bag.slot);
    bool same = now.ptr == bag.stack.ptr && !isEmptyStack(now);
    release(now);
    return same;
}

static bool bagSave()
{
    void *ii = bag.stack.ptr;
    if (!field<void *>(ii, II_TAG)) {
        void *tag = gameNew(0x30);
        if (!tag) {
            LOG("backpack: no memory for its tag");
            return false;
        }
        gameFn<void *(*)(void *)>(FN_COMPOUND_CTOR)(tag);
        gameFn<void (*)(void *, void *)>(FN_II_SET_TAG)(ii, tag);
    }
    gameFn<void (*)(void *, void *, bool)>(FN_SAVE_ITEMS)(field<void *>(ii, II_TAG),
        static_cast<char *>(bag.container) + SIMPLECONTAINER_ITEMS, true);
    return true;
}

static void bagDrop()
{
    SharedPtr view = {bag.container, bag.ctrl, {0, 0}}, stack = bag.stack;
    bag = {};
    release(view);    // the menu may still hold it
    release(stack);
}

static bool bagStillValid() { return bag.open && bagHeld(); }

static void bagWarn()
{
    if (bag.warned)   // a quick move asks all 27 slots about the same stack
        return;
    bag.warned = true;
    tell(bag.player, "A Backpack can't hold Backpacks, shulker boxes or Storage Disks.");
}

static void bagResync(void *)
{
    bag.resync = false;
    if (bag.open)
        resyncView(bag.player);
}
// The screen already shows its own guess about a move we refused.
static void bagResyncLater()
{
    if (!bag.resync)
        bag.resync = zm->runOnServerTick(bagResync, nullptr) == 0;
}

static void bagChanged()
{
    // First hand back what may never be inside, even if the bag itself is what moved: a quick move
    // empties the source before it writes the target. Such items are never part of the saved contents.
    bag.busy = true;
    for (int i = 0; i < BAG_SLOTS; ++i) {
        SharedPtr it = {};
        vslot<void (*)(SharedPtr *, void *, unsigned)>(bag.container, C_GET_ITEM)(&it, bag.container, (unsigned)i);
        bool refused = !isEmptyStack(it) && !bagAccepts(it.ptr);
        release(it);
        if (!refused)
            continue;
        // Something went round mayPlace.
        vslot<void (*)(SharedPtr *, void *, unsigned)>(bag.container, C_REMOVE_NO_UPDATE)(&it, bag.container, (unsigned)i);
        returnLater(bag.player, it);
        bagWarn();
    }
    bag.busy = false;
    if (bagHeld())
        bagSave();
}

static void bagClosed()
{
    void *player = bag.player;
    if (bag.open && bagHeld())
        bagSave();
    bagDrop();            // the menu still holds its own reference
    flushReturns(player);
}

static bool bagMayPlace(void *, SharedPtr *stack)
{
    if (!stack || isEmptyStack(*stack) || bagAccepts(stack->ptr))
        return true;
    if (bag.open) {
        bagWarn();
        bagResyncLater();
    }
    return false;
}
static bool bagLocked(void *, void *)
{
    if (bag.open)
        bagResyncLater();
    return false;
}

static void **menuSlotMethods()
{
    void **copy = static_cast<void **>(gameNew((MENU_SLOT_METHODS + 2) * sizeof(void *)));
    if (!copy)
        return nullptr;
    sceClibMemcpy(copy, static_cast<void **>(gameText(GRID_SLOT_VT)) - 2, (MENU_SLOT_METHODS + 2) * sizeof(void *));
    return copy + 2;
}

// Guard the 27 slots of the view and lock the bag's own. False leaves the menu unguarded: don't use it.
static bool bagGuard(void *menu)
{
    void **slots = menu ? field<void **>(menu, 0x18) : nullptr;
    void **end = menu ? field<void **>(menu, 0x18 + sizeof(void *)) : nullptr;
    if (!slots || !end || end - slots < BAG_SLOTS + 36 || field<void *>(menu, 0xD4) != bag.container)
        return false;
    void *original = gameText(GRID_SLOT_VT), *inv = field<void *>(bag.player, 0x60C);
    auto is = [&](void *slot, void *container, int index) {
        return slot && *static_cast<void **>(slot) == original && field<int>(slot, sizeof(void *)) == index &&
               field<void *>(slot, 2 * sizeof(void *)) == container;
    };
    for (int i = 0; i < BAG_SLOTS; ++i)
        if (!is(slots[i], bag.container, i))
            return false;
    // Inventory 9-35, then the hotbar. The off hand has no slot here, so nothing can move it.
    void *own = bag.slot >= 36 ? nullptr : slots[BAG_SLOTS + (bag.slot < 9 ? 27 + bag.slot : bag.slot - 9)];
    if (bag.slot < 36 && !is(own, inv, bag.slot))
        return false;
    if (!bagSlotMethods && !(bagSlotMethods = menuSlotMethods()))
        return false;
    if (!bagLockMethods && !(bagLockMethods = menuSlotMethods()))
        return false;
    bagSlotMethods[SLOT_MAY_PLACE] = reinterpret_cast<void *>(bagMayPlace);
    bagLockMethods[SLOT_MAY_PLACE] = bagLockMethods[SLOT_MAY_PICKUP] = reinterpret_cast<void *>(bagLocked);
    for (int i = 0; i < BAG_SLOTS; ++i)
        *static_cast<void ***>(slots[i]) = bagSlotMethods;
    if (own)
        *static_cast<void ***>(own) = bagLockMethods;
    return true;
}

static void bagOpen(void *player, void *ii)
{
    void *inv = field<void *>(player, 0x60C);
    if (!inv || !ii)
        return;
    bagDrop();   // a view left by another player or world: all of it is saved already
    int size = containerSize(inv);
    for (int i = 0; i < size && !bag.stack.ptr; ++i) {
        SharedPtr it = {};
        vslot<void (*)(SharedPtr *, void *, unsigned)>(inv, C_GET_ITEM)(&it, inv, (unsigned)i);
        if (it.ptr == ii && !isEmptyStack(it))
            bag.stack = it, bag.slot = i;
        else
            release(it);
    }
    if (!bag.stack.ptr)
        return;
    bag.player = player;
    char16_t title[40];
    title[0] = 0;
    stackName(title, 0, 40, ii);
    bag.container = makeViewContainer(title[0] ? title : u"Backpack", BAG_SLOTS, &bag.ctrl);
    if (!bag.container) {
        bagDrop();
        return;
    }
    if (void *tag = field<void *>(ii, II_TAG))
        gameFn<void (*)(void *, void *)>(FN_LOAD_ITEMS)(tag, static_cast<char *>(bag.container) + SIMPLECONTAINER_ITEMS);
    bag.open = true;
    SharedPtr sp = {bag.container, bag.ctrl, {0, 0}};
    bool ok = vslot<bool (*)(void *, SharedPtr *)>(player, P_OPEN_CONTAINER)(player, &sp);
    bool safe = ok && bagGuard(openMenuOf(player));
    LOG("backpack in slot %d (%s)", bag.slot, safe ? "ok" : ok ? "not guarded, closed" : "refused");
    if (safe)
        return;
    if (ok)
        vslot<void (*)(void *)>(player, P_CLOSE_CONTAINER)(player);
    bagDrop();
}

// Extras may sort the bag: our view, open, and still the same bag.
static bool bagSortable(void *container) { return container && container == bag.container && bagStillValid(); }

// How many stacks. Runs on the client thread and only reads.
static int bagUsed(void *ii)
{
    void *tag = ii ? field<void *>(ii, II_TAG) : nullptr;
    if (!tag)
        return 0;
    GameString key(u"Items");
    if (gameFn<int (*)(void *, GameWString *)>(FN_TAG_TYPE)(tag, &key.s) != 9)
        return 0;
    void *list = gameFn<void *(*)(void *, GameWString *)>(FN_TAG_GET)(tag, &key.s);
    if (!list)
        return 0;
    void **first = field<void **>(list, 2 * sizeof(void *)), **last = field<void **>(list, 3 * sizeof(void *));
    return first && last > first ? int(last - first) : 0;
}
