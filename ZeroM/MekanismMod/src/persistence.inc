// Included after the container and upgrade helpers. All game pointers are local to this process.
// Bind inventories to the lifetime of the actual block entity, including the game's save clones.
// A level's controller pools follow LevelData instead of the seed (two worlds can share one).
#include "save_data.h"
namespace persistence {
static void *saveRef, *loadRef, *cloneRef, *destroyRef;
static void *worldLoadRef, *worldCopyRef, *worldSaveRef, *worldDestroyRef;

static void dispose(void *p) { gameFn<void (*)(void *)>(0x81B06A84, false)(p); }

static bool ready;
#include "save_index.h"
#include "legacy.inc"

static void *tagOf(void *parent, const char16_t *name) {
    GameString key(name);
    return gameFn<void *(*)(void *, GameWString *)>(0x81102C98)(parent, &key.s);
}
static void put(void *parent, const char16_t *name, void *tag) {
    GameString key(name);
    gameFn<void (*)(void *, GameWString *, void *)>(0x81102E58)(parent, &key.s, tag);
}
static void putInts(void *parent, const char16_t *name, const int *src, unsigned count) {
    void *tag = gameNew(0xC);
    if (!tag)
        return;
    int *data = static_cast<int *>(gameFn<void *(*)(size_t)>(0x81B06B94, false)(count * sizeof(int)));
    if (!data) {
        dispose(tag);
        return;
    }
    sceClibMemcpy(data, src, count * sizeof(int));
    gameFn<void *(*)(void *)>(0x81251830)(tag);
    field<int *>(tag, 4) = data;
    field<unsigned>(tag, 8) = count;
    put(parent, name, tag);
}
static const int *ints(void *parent, const char16_t *name, unsigned &count) {
    void *tag = tagOf(parent, name);
    if (!tag || field<void *>(tag, 0) != gameText(0x81D26D24))
        return nullptr;
    count = field<unsigned>(tag, 8);
    return field<int *>(tag, 4);
}
static void copySlots(const Upgrades *src, Upgrades *dst) {
    // The game can serialize the clone after the player has changed the live slots.
    for (unsigned i = 0; i < EXTRA_ROOM; ++i) {
        SharedPtr stack = {}, copy = {};
        vslot<void (*)(SharedPtr *, void *, unsigned)>(src->extra, C_GET_ITEM)(&stack, src->extra, i);
        if (!isEmptyStack(stack)) {
            gameFn<void (*)(SharedPtr *, void *)>(FN_ITEMINSTANCE_COPY)(&copy, stack.ptr);
            vslot<void (*)(void *, unsigned, SharedPtr *)>(dst->extra, C_SET_ITEM)(dst->extra, i, &copy);
            release(copy);
        }
        release(stack);
    }
}
static void *saveInventory(Upgrades *u) {
    void *child = gameNew(0x30);
    if (!child)
        return nullptr;
    gameFn<void *(*)(void *)>(0x81102BE0)(child);
    // Let the game's own item codec preserve enchantments, names and nested NBT.
    if (u->extra)
        gameFn<void *(*)(void *, void *)>(0x8112A100)(child, static_cast<char *>(u->extra) + SC_ITEMS);
    return child;
}
static void loadInventory(void *child, Upgrades *u) {
    if (tagOf(child, u"Items") && extrasOf(u))
        gameFn<void (*)(void *, void *)>(0x8112A222)(child, static_cast<char *>(u->extra) + SC_ITEMS);
}
static bool isCompound(void *tag) { return field<void *>(tag, 0) == gameText(0x81D0211C); }

static BlockPos savedPosition(void *be) { return field<BlockPos>(be, BE_POS); }
#include "save_hooks.inc"

static bool install() {
    // A game-owned allocation survives a reload. It contains no mod function pointers.
    if (!machineBlock || field<uint32_t>(machineBlock, MACHINE_EXTRA) != VT_MAGIC)
        return false;
    Records *&store = field<Records *>(machineBlock, MACHINE_EXTRA + 8);
    if (!store) {
        store = static_cast<Records *>(gameNew(sizeof(Records)));
        if (!store)
            return false;
        sceClibMemset(store, 0, sizeof(Records));
    }
    records = store;
    struct Binding { void **ref; uint32_t addr; const void *fn; };
    const Binding hooks[] = {
        {&destroyRef, 0x811FC838, (const void *)destroyHook},
        {&cloneRef, 0x811FF9C6, (const void *)cloneHook},
        {&saveRef, 0x811FD8FA, (const void *)saveHook},
        {&loadRef, 0x811FD3F8, (const void *)loadHook},
        {&worldDestroyRef, 0x812A3A0C, (const void *)worldDestroyHook},
        {&worldCopyRef, 0x812A37E0, (const void *)worldCopyHook},
        {&worldSaveRef, 0x812A3C3C, (const void *)worldSaveHook},
        {&worldLoadRef, 0x812A1B32, (const void *)worldLoadHook}
    };
    for (const Binding &h : hooks) {
        if (!*h.ref)
            *h.ref = zm->hookGameFunction(h.addr, h.fn);
        if (!*h.ref) {
            LOG("save hook failed at %08X", (unsigned)h.addr);
            return false;
        }
    }
    return true;
}
} // namespace persistence
