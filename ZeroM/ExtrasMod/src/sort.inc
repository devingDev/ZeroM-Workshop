// R on the bag or on a chest screen. The loader checks the visible screen,
// the server checks its own menu and does the whole move in one tick.
// The player's menu sends the changed slots back to the screen itself.
#include "sorting.h"
#include "../../common/include/container_slots.h"

namespace sorting {
using zitems::field;

struct Shared { void *ptr, *ctrl; uint32_t pad[2]; };
struct Control { void **methods; int uses, weak; };  // the game's shared_ptr block
static const uint32_t MENU = 0x628, INVENTORY = 0x60C, CHEST_CONTAINER = 0xD4;
// Vtable address points. Both menus keep their container at CHEST_CONTAINER.
static const uint32_t CHEST_MENU = 0x81CFF4A4, SHULKER_MENU = 0x81D53388;
static const int BAG_FIRST = 9, BAG_SLOTS = 27, GET_MAX_STACK = 10;

template<class F> static F method(void *object, int slot)
{
    return reinterpret_cast<F>((*static_cast<void ***>(object))[slot]);
}

static void release(Shared &p)
{
    Control *c = static_cast<Control *>(p.ctrl);
    if (c && __atomic_fetch_sub(&c->uses,1,__ATOMIC_ACQ_REL) == 1) {
        method<void (*)(void *)>(c,0)(c);
        if (__atomic_fetch_sub(&c->weak,1,__ATOMIC_ACQ_REL) == 1) method<void (*)(void *)>(c,1)(c);
    }
    p = {};
}

// A Storage Grid, Disk Drive or filter is a view of something else. Those
// containers carry a vtable we made, so accept only the game's own.
static bool native(void *container)
{
    uintptr_t vt = *static_cast<uintptr_t *>(container);
    if (vt >= zm->gameTextBase && vt - zm->gameTextBase < zitems::IDA_DATA - zitems::IDA_TEXT) return true;
    // An open Backpack is a view too, but its slots are the real stacks.
    auto bag = zm->apiVersion >= 9 ? reinterpret_cast<bool (*)(void *)>(zm->getService("pipez.bag.v1")) : nullptr;
    return bag && bag(container);
}

struct Slots {
    void *container;
    int first, size;
    Shared held[MAX_SLOTS];  // one reference each until the move is complete
    Item items[MAX_SLOTS];

    Shared get(int i) const
    {
        Shared s = {};
        method<void (*)(Shared *,void *,unsigned)>(container,C_GET_ITEM)(&s,container,unsigned(first + i));
        return s;
    }
    static bool empty(const Shared &s)
    {
        return !s.ptr || field<int>(s.ptr,8) <= 0 || !field<void *>(s.ptr,0x10);
    }
    void read()
    {
        for (int i = 0; i < size; ++i) {
            held[i] = get(i);
            items[i] = {};
            if (empty(held[i])) continue;
            void *stack = held[i].ptr, *item = field<void *>(stack,0x10);
            int id = zitems::itemIdOf(item);
            items[i] = {id > 0 ? id : -1,field<int>(stack,0x1C),field<int>(stack,8),
                        method<int (*)(void *)>(item,GET_MAX_STACK)(item),!field<void *>(stack,0x14)};
        }
    }
    void put(int i, int from)
    {
        if (from >= 0) {
            method<void (*)(void *,unsigned,Shared *)>(container,C_SET_ITEM)(container,unsigned(first + i),&held[from]);
            return;
        }
        Shared old = {};
        method<void (*)(Shared *,void *,unsigned)>(container,C_REMOVE_NO_UPDATE)(&old,container,unsigned(first + i));
        release(old);
    }
    bool holds(int i, int from, int count) const
    {
        Shared now = get(i);
        bool same = from < 0 ? empty(now) : now.ptr == held[from].ptr && field<int>(now.ptr,8) == count;
        release(now);
        return same;
    }
    // Every original stack stays referenced, so a refused write can be undone.
    bool move(const Place *places)
    {
        for (int i = 0; i < size; ++i)
            if (places[i].from >= 0) field<int>(held[places[i].from].ptr,8) = places[i].count;
        for (int i = 0; i < size; ++i) if (places[i].from != i) put(i,places[i].from);
        bool ok = true;
        for (int i = 0; i < size; ++i) if (!holds(i,places[i].from,places[i].count)) ok = false;
        if (!ok) {
            for (int i = 0; i < size; ++i) if (items[i].id) field<int>(held[i].ptr,8) = items[i].count;
            for (int i = 0; i < size; ++i) put(i,items[i].id ? i : -1);
        }
        method<void (*)(void *)>(container,C_SET_CHANGED)(container);
        return ok;
    }
    void close() { for (int i = 0; i < size; ++i) release(held[i]); }
};

static void run(void *chest)
{
    ServerPlayer *player = static_cast<ServerPlayer *>(zm->Server);
    // Every player on a host runs this queue. With a guest around, the one
    // running it now may not be the one who pressed R.
    if (!player || !featureEnabled(F_SORT) || !keepInventory::soloHost(player,false) || !player->isAlive() || player->isSpectator()) return;
    static Slots slots;  // server thread only
    if (chest) {
        void *menu = field<void *>(player,MENU);
        void *kind = menu ? field<void *>(menu,0) : nullptr;
        if (!kind || (kind != zitems::gameText(CHEST_MENU) && kind != zitems::gameText(SHULKER_MENU))) return;
        slots.container = field<void *>(menu,CHEST_CONTAINER);
        if (!slots.container || !native(slots.container)) return;
        slots.first = 0;
        slots.size = method<int (*)(void *)>(slots.container,C_GET_SIZE)(slots.container);
        if (slots.size < 1 || slots.size > MAX_SLOTS) return;
    } else {
        slots.container = field<void *>(player,INVENTORY);
        if (!slots.container) return;
        slots.first = BAG_FIRST;  // the hotbar keeps its order
        slots.size = BAG_SLOTS;
    }
    slots.read();
    Place places[MAX_SLOTS];
    int changed = plan(slots.items,slots.size,places);
    bool ok = changed <= 0 || slots.move(places);
    slots.close();
    LOG("Sort %s: %d slots changed%s",chest ? "chest" : "bag",changed,ok ? "" : ", undone");
}

// Called by the loader's input hook on a fresh press of R.
static void request(int chest)
{
    if (zm && zm->Server && featureEnabled(F_SORT))
        zm->runOnServerTick(run,reinterpret_cast<void *>(intptr_t(chest)));
}

static bool install()
{
    return zm->apiVersion >= 9 && zm->registerService &&
           zm->registerService("extras.sort.v1",reinterpret_cast<void *>(request)) == 0;
}
} // namespace sorting
