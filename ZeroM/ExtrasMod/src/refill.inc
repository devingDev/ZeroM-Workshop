// The last block of a stack placed, a tool worn out, the last bread eaten: the next one from the bag
// takes its place in the hand. Server thread, once per tick, after the tick's packets are done. EU 1.84.
#include "refill.h"

namespace refill {
using zitems::field;
using sorting::Shared;
static const uint32_t DROP = 0x81334A1C;    // shared_ptr<ItemEntity> Player::drop(bool all)
static const int INVENTORY = 0x60C, OWN_MENU = 0x624, MENU = 0x628;
static const int ITEMS = 4, ARMOUR = 0x18, OFFHAND = 0x2C, SELECTED = 0x80, CARRIED = 0x94;
static void *dropRef;
static bool dropped;
static Held last;

struct Slot { void *stack, *ctrl; uint32_t pad; };

static Item read(void *stack)
{
    void *item = stack ? field<void *>(stack,0x10) : nullptr;
    if (!item || field<int>(stack,8) <= 0) return {0,0,0,false,true};
    const int id = zitems::itemIdOf(item);
    return {id > 0 ? id : 0,field<int>(stack,0x1C),field<int>(stack,8),
            field<int>(item,zitems::ITEM_MAX_DAMAGE) > 0,!field<void *>(stack,0x14)};
}
static int total(void *inventory, const Item *bag, const Item &want)
{
    int n = 0;
    for (int i = 0; i < BAG_END; ++i) if (some(bag[i]) && same(bag[i],want)) n += bag[i].count;
    const Slot *armour = field<Slot *>(inventory,ARMOUR), *other = field<Slot *>(inventory,OFFHAND);
    for (int i = 0; armour && i < 4; ++i) {
        const Item worn = read(armour[i].stack);
        if (some(worn) && same(worn,want)) n += worn.count;
    }
    const Item extra[] = {other ? read(other->stack) : Item{0,0,0,false,true},read(field<void *>(inventory,CARRIED))};
    for (const Item &e : extra) if (some(e) && same(e,want)) n += e.count;
    return n;
}
static void bring(void *inventory, int from, int to)
{
    Shared stack = {}, old = {};
    sorting::method<void (*)(Shared *, void *, unsigned)>(inventory,C_REMOVE_NO_UPDATE)(&old,inventory,unsigned(to));
    sorting::method<void (*)(Shared *, void *, unsigned)>(inventory,C_REMOVE_NO_UPDATE)(&stack,inventory,unsigned(from));
    sorting::method<void (*)(void *, unsigned, Shared *)>(inventory,C_SET_ITEM)(inventory,unsigned(to),&stack);
    sorting::method<void (*)(void *)>(inventory,C_SET_CHANGED)(inventory);
    sorting::release(stack);
    sorting::release(old);
}

static void tick(void *owner)
{
    auto *player = static_cast<ServerPlayer *>(owner);
    const bool threw = dropped;
    dropped = false;
    void *inventory = player && player == zm->Server && featureEnabled(F_REFILL) ? field<void *>(player,INVENTORY) : nullptr;
    const Slot *items = inventory ? field<Slot *>(inventory,ITEMS) : nullptr;
    const int slot = inventory ? field<int>(inventory,SELECTED) : -1;
    if (!items || unsigned(slot) >= HOTBAR) {
        last = {};
        return;
    }
    const bool free = player->isAlive() && field<void *>(player,MENU) == field<void *>(player,OWN_MENU);
    Item bag[BAG_END];
    for (int i = 0; i < BAG_END; ++i) bag[i] = read(items[i].stack);
    if (last.player == player && some(last.item) && !some(bag[last.slot]) &&
        usedUp(last,player,free,threw,bag[last.slot],total(inventory,bag,last.item))) {
        const int from = choose(bag,last.item);
        if (from >= 0) {
            bring(inventory,from,last.slot);
            bag[last.slot] = bag[from];
            bag[from] = {0,0,0,false,true};
            LOG("Refill: slot %d from bag slot %d, %d x item %d",last.slot,from,bag[last.slot].count,last.item.id);
        }
    }
    last = {player,slot,some(bag[slot]) ? total(inventory,bag,bag[slot]) : 0,bag[slot],free};
}

static void *drop(void *entity, void *player, bool all)
{
    if (player && player == zm->Server) dropped = true;   // thrown away on purpose
    return ZEROM_NEXT(drop,dropRef,entity,player,all);
}
static bool install()
{
    dropRef = zm->hookGameFunction(DROP,reinterpret_cast<const void *>(drop));
    return dropRef != nullptr;
}
} // namespace refill
