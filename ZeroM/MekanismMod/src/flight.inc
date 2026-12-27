// EU 1.84 (50974E2C). Entity::move calls checkFallDamage at 8117190A.
// Player::addAdditonalSaveData passes its Abilities to 81002B8E.
// Native double-jump, movement, collision and ability packets stay in use.
namespace flight {
static constexpr int INVENTORY = 0x60C, ABILITIES = 0x728;
static constexpr int FLYING = ABILITIES + 1, MAY_FLY = ABILITIES + 2;
static constexpr int ON_GROUND = 0x15C, FALL_DISTANCE = 0x1AC;
static constexpr uint32_t SAVE_ABILITIES = 0x81002B8E;
static constexpr uint32_t PLAYER_FALL = 0x8133C1AA;
static void *saveRef, *fallRef;

struct Pilot {
    ServerPlayer *player;
    State power;
    Arrival arrival;
    int slot, refillTicks, reserve;
    bool credited;
};
static Pilot pilots[8];

static Pilot *lookup(void *player)
{
    for (auto &p : pilots)
        if (p.player == player) return &p;
    return nullptr;
}

static void suitForget(void *player);
static void graveTick(void *player, bool alive);
static void graveForget(void *player);
static void leave(void *player)
{
    if (Pilot *p = lookup(player)) *p = {};
    suitForget(player);
    graveForget(player);
    if (player == zm->Server) {
        quickCraft::cancel();
        autocraft::stop();
        __atomic_store_n(&flightMeter,-1,__ATOMIC_RELAXED);
        resetWorkshop();
    }
}

// Only the temporary permission and its derived flying flag are omitted
// from the save. Give the serializer a copy, leaving the live player intact.
static void saveAbilities(uint8_t *abilities, void *tag)
{
    alignas(4) uint8_t snapshot[16];
    for (auto &p : pilots) {
        if (p.power.owned && abilities == reinterpret_cast<uint8_t *>(p.player) + ABILITIES) {
            __builtin_memcpy(snapshot, abilities, sizeof snapshot);
            snapshot[1] = snapshot[2] = 0;
            abilities = snapshot;
            break;
        }
    }
    ZEROM_NEXT(saveAbilities, saveRef, abilities, tag);
}

static void unload(void *)
{
    for (auto &p : pilots) {
        if (p.player && p.power.owned) {
            field<uint8_t>(p.player, FLYING) = 0;
            field<uint8_t>(p.player, MAY_FLY) = 0;
        }
        p = {};
    }
}

static bool worn(void *inv, int slot)
{
    Slot s = readSlot(inv,36+slot);
    return s.item && s.count == 1 && s.item == ourItem(MEKA_BOOTS-slot);
}

// Use the distance on the actual landing. Armor can change during a fall.
// Leave Creative and native flight handling, including the flight grace
// period, alone. Both local and authoritative players use this method.
static void playerFall(void *player, float distance, float multiplier)
{
    if (player && (player == zm->Server || player == zm->Player) && distance > 0.0f &&
        !field<uint8_t>(player,MAY_FLY)) {
        void *inv = field<void *>(player,INVENTORY);
        if (inv && vslot<int (*)(void *)>(inv,C_GET_SIZE)(inv) >= 40)
            distance = landingDistance(distance,worn(inv,0));
    }
    ZEROM_NEXT(playerFall, fallRef, player, distance, multiplier);
}

static bool equipped(void *inv)
{
    if (!inv || vslot<int (*)(void *)>(inv,C_GET_SIZE)(inv) < 40) return false;
    for (int i = 0; i < 4; ++i)
        if (!worn(inv,i)) return false;
    return true;
}

} // namespace flight
#include "suit.h"
#include "suit.inc"
namespace flight {

static void suitForget(void *player) { suit::forget(player); }
static int chargeAt(void *inv, int i)
{
    Slot s = readSlot(inv,i);
    return s.item == ourItem(GRAVITY_UNIT) && s.count == 1 && valid(s.aux) ? s.aux : -1;
}

// Cache a slot index only. Moving, dropping or replacing the unit is
// observed on the next tick. Prefer a charged spare over an empty unit.
static int findUnit(void *inv, int &slot)
{
    if (slot >= 0) {
        int cached = chargeAt(inv,slot);
        if (cached > 0) return cached;
    }
    slot = -1;
    for (int i = 0; i < 36; ++i) {
        int amount = chargeAt(inv,i);
        if (amount >= 0) slot = i;
        if (amount > 0) return amount;
    }
    return slot < 0 ? -1 : 0;
}

static bool settleUnit(void *inv, int slot, int before, Wireless *source, int incoming, bool debit)
{
    SharedPtr it = {};
    vslot<void (*)(SharedPtr *, void *, unsigned)>(inv,C_GET_ITEM)(&it,inv,(unsigned)slot);
    bool ok = !isEmptyStack(it) && field<void *>(it.ptr,II_ITEM) == ourItem(GRAVITY_UNIT)
              && field<int>(it.ptr,II_COUNT) == 1
              && Wireless::settle(field<int>(it.ptr,II_AUX),before,source,incoming,debit);
    release(it);
    if (ok && incoming != int(debit)) vslot<void (*)(void *)>(inv,C_SET_CHANGED)(inv);
    return ok;
}

static void tick(void *player)
{
    auto *sp = static_cast<ServerPlayer *>(player);
    if (!sp || !ourItem(GRAVITY_UNIT)) return;
    suit::tick(sp,sp->isAlive());
    graveTick(sp,sp->isAlive());
    if (!saveRef) return;
    Pilot *p = lookup(sp);
    if (!p) {
        for (auto &candidate : pilots) if (!candidate.player) {
            p = &candidate;
            p->player = sp;
            p->slot = -1;
            break;
        }
    }
    if (!p) return;
    void *inv = field<void *>(sp,INVENTORY);
    bool native = sp->isCreative() || sp->isSpectator();
    bool alive = sp->isAlive();
    bool full = !native && alive && equipped(inv);
    int charge = full ? findUnit(inv,p->slot) : -1;
    bool ground = field<uint8_t>(sp,ON_GROUND);
    uint8_t &mayFly = field<uint8_t>(sp,MAY_FLY);
    uint8_t &flying = field<uint8_t>(sp,FLYING);
    // Only inspect the local world's paid reserve twice a second. No
    // remote level, chunk, controller or block entity is needed here.
    Wireless *source = nullptr;
    if (!full || charge < 0 || !persistence::ready || (mayFly && !p->power.owned)) {
        p->refillTicks = 0;
        p->reserve = -1;
    } else if (p->refillTicks > 0) {
        --p->refillTicks;
    } else {
        p->refillTicks = TICKS_PER_PACKET - 1;
        p->reserve = -1;
        if (void *level = field<void *>(sp,0xFC)) {
            useWorld(level);
            if (persistence::active) source = &persistence::active->wireless;
        }
    }
    int incoming = source ? source->available(charge) : 0;
    int available = charge + incoming;
    Decision d = step(p->power,native,alive,ground,mayFly,flying,full,available);
    if (incoming || d.debit) {
        if (!settleUnit(inv,p->slot,charge,source,incoming,d.debit)) {
            d = step(p->power,false,alive,ground,mayFly,flying,false,-1);
            p->refillTicks = 0;
        } else if (incoming) {
            creditWorkshop(Q_WIRELESS);
        } else if (d.debit && (available == 61 || available == 21) &&
                   (source ? source->reserve() : p->reserve) <= 0)
            tell(sp,available == 61 ? "Flight charge low - 30 seconds left." : "Land soon - 10 seconds of flight left.");
    }
    if (source) p->reserve = source->reserve();
    if (d.meter >= 0 && p->reserve >= 0) d.meter |= (p->reserve + 1) << 11;
    if (d.protect) field<float>(sp,FALL_DISTANCE) = 0.0f;
    bool sync = p->arrival.resend(zm->Player,field<int>(sp,0x248),p->power.owned,d.action);
    if (d.action != KEEP) {
        mayFly = d.action == GRANT;
        if (!mayFly) flying = 0;
        sp->onUpdateAbilities();
        if (alive && d.action == REVOKE && full && !charge)
            tell(sp,"Flight unit empty. Use it on a charged Energy Cube.");
    } else if (sync && mayFly) {
        sp->onUpdateAbilities();
    }
    if (d.powered && !p->credited && persistence::ready) {
        if (void *level = field<void *>(sp,0xFC)) {
            useWorld(level);
            creditWorkshop(Q_FLIGHT);
            p->credited = persistence::active != nullptr;
        }
    }
    __atomic_store_n(&flightMeter,d.meter,__ATOMIC_RELAXED);
}

static void install(ZeroMData *z)
{
    fallRef = z->hookGameFunction(PLAYER_FALL,reinterpret_cast<const void *>(playerFall));
    if (!fallRef) LOG("MekaSuit boot cushion unavailable");
    saveRef = z->hookGameFunction(SAVE_ABILITIES,reinterpret_cast<const void *>(saveAbilities));
    if (!saveRef || z->onUnload(unload,nullptr) < 0 ||
        z->registerService("workshop.leave.v1",reinterpret_cast<void *>(leave)) < 0 ||
        z->registerService("workshop.flightTick.v1",reinterpret_cast<void *>(tick)) < 0)
        LOG("flight disabled - save hook or lifecycle unavailable");
}
} // namespace flight
