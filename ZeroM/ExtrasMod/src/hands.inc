// Torch from the pickaxe, quick eat, put away, steadier aim, tool warning, and the slot the item wheel picked. EU 1.84.
#include "hands.h"
#include "../../common/include/pipez_api.h"

namespace hands {
using zitems::field;
using zitems::gameFn;
using sorting::Shared;
using refill::Slot;
using refill::BAG_END;
using refill::HOTBAR;
static const uint32_t TURN = 0x8116EC48;            // Entity::turn(this, float, float), once per tick from Input::tick
static const uint32_t RELEASE = 0x817CB90A;         // MultiPlayerGameMode::releaseUsingItem(this, shared player *), L is up
static const uint32_t PICKAXE_CHECK = 0x813600CE;   // PickaxeItem::canDestroySpecial, in the table of every pickaxe
static const uint32_t BOW_ANIMATION = 0x810AAE9E, TRIDENT_ANIMATION = 0x8144CAFC;
static const int USE_ON = 5, CHECK = 15, ANIMATION = 28, GET_MAX_STACK = 10, MODE_USE = 4;
static const int INSTABUILD = 0x728, FOOD_LEVEL = 0x62C, LEVEL = 0xFC;
static const int USE_ITEM = 0x530, CLIENT_USING = 0x940, MINECRAFT = 0x8FC, HIT = 0x104, HIT_TYPE = 0xC, MODE = 4;
static const int HIT_ENTITY = 2;
static HandView view;

static void tell(int note, int uses, int slot = 0)
{
    static uint8_t count;
    __atomic_store_n(&view.note,uint32_t(++count) << 24 | uint32_t(note) << 16 | uint32_t(slot & 15) << 12 | uint32_t(uses < 4095 ? uses : 4095),__ATOMIC_RELEASE);
}
static Slot *bagOf(void *player, void *&inventory, int &hand)
{
    inventory = player ? field<void *>(player,refill::INVENTORY) : nullptr;
    Slot *items = inventory ? field<Slot *>(inventory,refill::ITEMS) : nullptr;
    hand = inventory ? field<int>(inventory,refill::SELECTED) : -1;
    return unsigned(hand) < HOTBAR ? items : nullptr;
}
static void swap(Slot &a, Slot &b) { const Slot t = a; a = b; b = t; }

// ---- torch from the pickaxe ----
// L with a pickaxe on a block that has no use of its own. The torches stand in for the pickaxe during this one call, on
// the server and in the player's own view, so the game places, counts and sounds as always.
typedef int (*UseOn)(void *, void **, void *, const tree::Pos *, int, void *, float, float, float, bool);
enum { MAX_TABLES = 16, ITEM_IDS = 2255 };
static struct Table { void **game, **own; } tables[MAX_TABLES];
static int tableCount;
static bool torchReady;

static int torches(const Slot *items, int hand)
{
    int best = -1, least = 0;
    for (int i = 0; i < BAG_END; ++i) {
        const refill::Item it = refill::read(items[i].stack);
        if (i != hand && it.id == TORCH && it.count > 0 && (best < 0 || it.count < least)) { best = i; least = it.count; }
    }
    return best;
}
static int place(void *self, void **who, void *level, const tree::Pos *pos, int hand, void *side, float x, float y, float z, bool test)
{
    void **own = *static_cast<void ***>(self), **game = own;
    for (int i = 0; i < tableCount; ++i) if (tables[i].own == own) game = tables[i].game;
    const int done = reinterpret_cast<UseOn>(game[USE_ON])(self,who,level,pos,hand,side,x,y,z,test);
    void *player = who ? *who : nullptr;
    if (!done || hand || !player || !featureEnabled(F_TORCH) || (player != zm->Server && player != zm->Player)) return done;
    void *inventory;
    int slot;
    Slot *items = bagOf(player,inventory,slot);
    if (!items || !items[slot].stack || field<void *>(items[slot].stack,0x10) != self) return done;
    const int from = torches(items,slot);
    if (from < 0) return done;
    void *stack = items[from].stack, *torch = field<void *>(stack,0x10);
    const int count = field<int>(stack,8);
    swap(items[slot],items[from]);
    const int placed = sorting::method<UseOn>(torch,USE_ON)(torch,who,level,pos,hand,side,x,y,z,test);
    if (items[slot].stack == stack && field<uint8_t>(player,INSTABUILD)) field<int>(stack,8) = count;
    swap(items[slot],items[from]);
    return placed ? done : placed;
}
static void giveBack(void *)
{
    for (int id = 256; id < ITEM_IDS; ++id) if (void *item = zitems::itemById(id))
        for (int i = 0; i < tableCount; ++i) if (*static_cast<void ***>(item) == tables[i].own) *static_cast<void ***>(item) = tables[i].game;
}
// From the first server tick: by then every mod has made its pickaxes.
static void prepare()
{
    if (torchReady) return;
    torchReady = true;
    if (zm->apiVersion < 8 || !zm->onUnload || zm->onUnload(giveBack,nullptr) != 0) return;
    int n = 0;
    void *check = gameFn<void *>(PICKAXE_CHECK);
    for (int id = 256; id < ITEM_IDS; ++id) {
        void *item = zitems::itemById(id);
        void **game = item ? *static_cast<void ***>(item) : nullptr;
        if (!game || game[CHECK] != check) continue;
        int t = 0;
        while (t < tableCount && tables[t].game != game) ++t;
        if (t == tableCount) {
            void **own = t < MAX_TABLES ? zitems::copyVtable(game,zitems::ITEM_VTABLE_SLOTS) : nullptr;
            if (!own) continue;
            own[USE_ON] = reinterpret_cast<void *>(place);
            tables[t] = {game,own};
            ++tableCount;
        }
        __atomic_store_n(static_cast<void ***>(item),tables[t].own,__ATOMIC_RELEASE);
        ++n;
    }
    LOG("torch: %d pickaxes, %d kinds",n,tableCount);
}

// ---- quick eat ----
// The food changes places with the item in the hand, is eaten the normal way, and the item comes back.
enum Stage { IDLE, SERVED, EATING, DONE };
static struct Dinner { void *player, *kept; int hand, from, id, stage, ticks; } dinner;
static int stage() { return __atomic_load_n(&dinner.stage,__ATOMIC_ACQUIRE); }
static void enter(int s) { dinner.ticks = 0; __atomic_store_n(&dinner.stage,s,__ATOMIC_RELEASE); }

static void serve(void *owner)                      // server
{
    auto *player = static_cast<ServerPlayer *>(owner);
    void *inventory;
    int hand;
    Slot *items = player && player == zm->Server && player->isAlive() && stage() == IDLE ? bagOf(player,inventory,hand) : nullptr;
    if (!items || field<void *>(player,refill::MENU) != field<void *>(player,refill::OWN_MENU)) return;
    const int level = field<int>(player,FOOD_LEVEL);
    if (level >= FULL || field<uint8_t>(player,INSTABUILD)) { tell(NOTE_NOT_HUNGRY,0); return; }
    Meal meals[BAG_END];
    for (int i = 0; i < BAG_END; ++i) {
        foodInfo::Food f = {};
        const refill::Item it = refill::read(items[i].stack);
        const bool food = it.count > 0 && foodInfo::read(items[i].stack,f);
        meals[i] = {it.id,it.aux,food ? f.hunger : 0,f.modifier,f.always};
    }
    const int from = bestMeal(meals,BAG_END,level);
    if (from < 0) { tell(NOTE_NO_FOOD,0); return; }
    dinner.player = player;
    dinner.kept = items[hand].stack;
    dinner.hand = hand;
    dinner.from = from;
    dinner.id = meals[from].id;
    if (from != hand) {
        swap(items[hand],items[from]);
        sorting::method<void (*)(void *)>(inventory,C_SET_CHANGED)(inventory);
    }
    LOG("Quick eat: item %d from slot %d, food %d",dinner.id,from,level);
    enter(SERVED);
}
static void clearTable(void *owner)                 // server, every tick
{
    if (stage() == IDLE) return;
    auto *player = static_cast<ServerPlayer *>(owner);
    void *inventory;
    int hand;
    if (player != dinner.player || !player->isAlive()) { enter(IDLE); return; }
    if (stage() != DONE || (player->isUsingItem() && ++dinner.ticks < 20)) return;
    Slot *items = bagOf(player,inventory,hand);
    // Only when the item still lies where it was put. The player may have moved it.
    if (items && dinner.from != dinner.hand && items[dinner.from].stack == dinner.kept) {
        swap(items[dinner.hand],items[dinner.from]);
        sorting::method<void (*)(void *)>(inventory,C_SET_CHANGED)(inventory);
    }
    refill::last = {};
    enter(IDLE);
}
static void chew(Player *player)                    // the player's own view, every tick
{
    const int now = stage();
    if (now != SERVED && now != EATING) return;
    void *inventory;
    int hand;
    Slot *items = bagOf(player,inventory,hand);
    const bool stay = items && hand == dinner.hand && ++dinner.ticks < (now == SERVED ? 20 : 100);
    if (now == EATING) {
        if (!stay || !field<uint8_t>(player,CLIENT_USING)) enter(DONE);
        return;
    }
    if (!stay) { enter(DONE); return; }
    const refill::Item it = refill::read(items[hand].stack);
    void *game = field<void *>(player,MINECRAFT);
    void *mode = game ? field<void *>(game,MODE) : nullptr;
    if (it.id != dinner.id || !it.count || !mode) return;           // the new hand has not arrived yet
    Shared me = {player,field<void *>(player,8),{}};
    if (me.ctrl) __atomic_add_fetch(&static_cast<sorting::Control *>(me.ctrl)->uses,1,__ATOMIC_ACQ_REL);
    sorting::method<int (*)(void *, Shared *, void *, int, bool)>(mode,MODE_USE)(mode,&me,field<void *>(player,LEVEL),0,false);
    sorting::release(me);
    if (field<uint8_t>(player,CLIENT_USING)) enter(EATING);
}
static void *releaseRef;
static void letGo(void *mode, void **player)        // L is not held during a quick meal, so the game wants to stop it
{
    if (stage() == EATING && player && *player == zm->Player) return;
    ZEROM_NEXT(letGo,releaseRef,mode,player);
}
static void eat()
{
    if (zm->Server && featureEnabled(F_EAT)) zm->runOnServerTick(serve,zm->Server);
}

// ---- put away ----
static bool stackable(void *stack, refill::Item &it)
{
    it = refill::read(stack);
    return it.id > 0 && it.count > 0 && it.plain && sorting::method<int (*)(void *)>(field<void *>(stack,0x10),GET_MAX_STACK)(field<void *>(stack,0x10)) > 1;
}
static Shared remove(void *inventory, int slot)
{
    Shared old = {};
    sorting::method<void (*)(Shared *, void *, unsigned)>(inventory,C_REMOVE_NO_UPDATE)(&old,inventory,unsigned(slot));
    return old;
}
static int intoChest(void *inventory, Slot *items, void *chest)     // only kinds that already lie in it
{
    static sorting::Slots slots;                    // server thread only
    slots.container = chest;
    slots.first = 0;
    slots.size = sorting::method<int (*)(void *)>(chest,C_GET_SIZE)(chest);
    if (slots.size < 1 || slots.size > sorting::MAX_SLOTS) return 0;
    slots.read();
    int moved = 0;
    for (int b = HOTBAR; b < BAG_END; ++b) {
        refill::Item it;
        void *stack = items[b].stack;
        if (!stackable(stack,it)) continue;
        int &left = field<int>(stack,8), home = 0, space = -1;
        for (int i = 0; i < slots.size; ++i) {
            const sorting::Item &there = slots.items[i];
            if (!there.id) { if (space < 0) space = i; continue; }
            if (there.id != it.id || there.aux != it.aux || !there.plain) continue;
            home = 1;
            int &count = field<int>(slots.held[i].ptr,8);
            const int n = there.limit - count < left ? there.limit - count : left;
            if (n > 0) { count += n; left -= n; moved += n; }
        }
        if (!left) {
            Shared used = remove(inventory,b);
            sorting::release(used);
        } else if (home && space >= 0) {
            sorting::release(slots.held[space]);
            slots.held[space] = remove(inventory,b);
            slots.put(space,space);
            if (slots.holds(space,space,left)) {
                moved += left;
                slots.items[space] = {it.id,it.aux,left,sorting::method<int (*)(void *)>(field<void *>(stack,0x10),GET_MAX_STACK)(field<void *>(stack,0x10)),true};
            } else sorting::method<void (*)(void *, unsigned, Shared *)>(inventory,C_SET_ITEM)(inventory,unsigned(b),&slots.held[space]);
        }
    }
    slots.close();
    if (moved) sorting::method<void (*)(void *)>(chest,C_SET_CHANGED)(chest);
    return moved;
}
static int intoStorage(ServerPlayer *player, void *inventory, Slot *items)      // all but food and torches
{
    auto *api = static_cast<const PipezStorageApi *>(zm->getService(PIPEZ_STORAGE_SERVICE));
    if (!api || api->version < 6 || !api->craftStock) return -1;
    auto down = [](double v) { const int i = int(v); return v < i ? i - 1 : i; };
    PipeCraftItem any = {TORCH,0,0};
    int at[3];
    void *level = player->getLevel();
    if (api->craftStock(level,down(player->getX()),down(player->getY()),down(player->getZ()),at,&any,1) != 1 ||
        api->open(level,at[0],at[1],at[2],nullptr) != 1) return -1;
    int moved = 0;
    for (int b = HOTBAR; b < BAG_END; ++b) {
        refill::Item it;
        foodInfo::Food f;
        void *stack = items[b].stack;
        if (!stackable(stack,it) || it.id == TORCH || foodInfo::read(stack,f)) continue;
        const int n = api->insert(level,it.id,it.aux,it.count);
        if (n <= 0) continue;
        moved += n;
        if (n >= it.count) {
            Shared used = remove(inventory,b);
            sorting::release(used);
        } else field<int>(stack,8) = it.count - n;
    }
    return moved;
}
static void put(void *chest)                        // server
{
    auto *player = static_cast<ServerPlayer *>(zm->Server);
    void *inventory;
    int hand;
    Slot *items = player && featureEnabled(F_STOW) && keepInventory::soloHost(player,false) && player->isAlive() && !player->isSpectator()
                  ? bagOf(player,inventory,hand) : nullptr;
    if (!items) return;
    void *menu = field<void *>(player,sorting::MENU), *box = nullptr;
    if (chest) {
        void *kind = menu ? field<void *>(menu,0) : nullptr;
        if (!kind || (kind != zitems::gameText(sorting::CHEST_MENU) && kind != zitems::gameText(sorting::SHULKER_MENU))) return;
        box = field<void *>(menu,sorting::CHEST_CONTAINER);
        if (!box) return;
        if (!sorting::native(box)) box = nullptr;   // a Grid shows the storage itself
    }
    const int moved = box ? intoChest(inventory,items,box) : intoStorage(player,inventory,items);
    if (moved > 0) sorting::method<void (*)(void *)>(inventory,C_SET_CHANGED)(inventory);
    LOG("Put away into the %s: %d",box ? "chest" : "storage",moved);
}
static void stow(int chest)
{
    if (zm->Server && featureEnabled(F_STOW)) zm->runOnServerTick(put,reinterpret_cast<void *>(intptr_t(chest)));
}

// ---- steadier aim ----
static void *turnRef;
static void turn(void *self, float x, float y)
{
    if (self && self == zm->Player && featureEnabled(F_AIM)) {
        void *stack = field<uint8_t>(self,CLIENT_USING) ? field<void *>(self,USE_ITEM) : nullptr;
        void *item = stack ? field<void *>(stack,0x10) : nullptr;
        void *pose = item ? (*static_cast<void ***>(item))[ANIMATION] : nullptr;
        const bool drawing = pose && (pose == gameFn<void *>(BOW_ANIMATION) || pose == gameFn<void *>(TRIDENT_ANIMATION));
        void *game = field<void *>(self,MINECRAFT), *hit = game ? field<void *>(game,HIT) : nullptr;
        const float speed = turnSpeed(drawing,hit && field<int>(hit,HIT_TYPE) == HIT_ENTITY);
        x *= speed;
        y *= speed;
    }
    ZEROM_NEXT(turn,turnRef,self,x,y);
}

// ---- tool warning ----
static void watch(ServerPlayer *player)
{
    static Watched worn[5];
    static int lastHand;
    static void *lastPlayer;
    void *inventory;
    int hand;
    const Slot *items = bagOf(player,inventory,hand);
    if (!items || !featureEnabled(F_WARN)) return;
    const Slot *armour = field<Slot *>(inventory,refill::ARMOUR);
    const bool fresh = lastPlayer != player;        // just joined: only what is about to break
    for (int i = 0; i < 5; ++i) {
        void *stack = i ? armour ? armour[i - 1].stack : nullptr : items[hand].stack;
        const refill::Item it = refill::read(stack);
        const int limit = it.tool ? field<int>(field<void *>(stack,0x10),zitems::ITEM_MAX_DAMAGE) : 0, left = limit - it.aux + 1;
        if (warns(worn[i],it.count > 0 ? it.id : 0,left,limit,it.plain,fresh || (!i && hand != lastHand))) tell(NOTE_TOOL + i,left < 1 ? 1 : left,hand);
    }
    lastHand = hand;
    lastPlayer = player;
}

// ---- item wheel ----
static void choose(void *slot)
{
    void *inventory;
    int hand;
    if (bagOf(zm->Player,inventory,hand)) field<int>(inventory,refill::SELECTED) = int(intptr_t(slot));
}
static void pick(int slot)
{
    if (unsigned(slot) < HOTBAR && featureEnabled(F_WHEEL)) zm->runOnMainThread(choose,reinterpret_cast<void *>(intptr_t(slot)));
}

static bool busy() { return stage() != IDLE; }      // the refill waits, the hand is only borrowed
static void tick(void *owner)
{
    auto *player = static_cast<ServerPlayer *>(owner);
    if (!player || player != zm->Server) return;
    prepare();
    clearTable(player);
    if (!busy()) watch(player);
}
static bool install()
{
    view.pick = pick;
    view.eat = eat;
    view.stow = stow;
    view.wheel = &FEATURES[F_WHEEL].on;
    turnRef = zm->hookGameFunction(TURN,reinterpret_cast<const void *>(turn));
    releaseRef = zm->hookGameFunction(RELEASE,reinterpret_cast<const void *>(letGo));
    return turnRef && releaseRef && zm->apiVersion >= 9 && zm->registerService && zm->registerService(HAND_VIEW,&view) == 0;
}
} // namespace hands
