#pragma once

// A unit's native item auxiliary value holds whole 1,000 FE packets.
// Carry fractional time on the player, never in a global energy pool.
namespace flight {
enum { CAPACITY = 640, TICKS_PER_PACKET = 10, LANDING_TICKS = 200 };

// Apply the six-block boot cushion once per landing. The game still handles
// its usual three-block allowance, enchantments and the surface multiplier.
static float landingDistance(float distance, bool boots)
{
    if (!boots || !(distance > 0.0f)) return distance;
    return distance > 6.0f ? distance - 6.0f : 0.0f;
}

static bool valid(int charge) { return charge >= 0 && charge <= CAPACITY; }

static int transfer(int &cube, int limit, int &unit, int count)
{
    if (count != 1 || !valid(unit) || cube <= 0 || cube > limit)
        return 0;
    int n = CAPACITY - unit;
    if (n > cube) n = cube;
    unit += n;
    cube -= n;
    return n;
}

// Never revoke an independent creative, spectator or host ability.
// The game handles flight input and movement. Only issue permission
// changes here and pay for ticks spent in the game's flying state.
enum Action { KEEP, GRANT, REVOKE };
// A portal replaces the local player and clears its temporary abilities
// even when the same ServerPlayer still owns flight. Send one fresh native
// packet after arrival. The client address is only an identity token.
struct Arrival {
    const void *client;
    int dimension;
    unsigned delay;

    bool resend(const void *local, int dim, bool owned, Action action)
    {
        if (client != local || dimension != dim) {
            client = local;
            dimension = dim;
            delay = 5;
        }
        // GRANT and REVOKE already send a packet. Native flight belongs
        // to the game. Never re-grant it from a queued transition.
        if (!owned || action != KEEP) delay = 0;
        return delay && --delay == 0;
    }
};
struct State {
    bool owned;
    int prepaid;
    int landing;
};
struct Decision {
    Action action;
    bool debit, powered, protect;
    int meter;
};
static Decision step(State &s, bool nativeMode, bool alive, bool grounded,
                     bool mayFly, bool flying, bool fullSuit, int charge)
{
    Decision d = { KEEP, false, false, false, -1 };
    if (nativeMode || (!s.owned && mayFly)) {
        s = {};
        return d;
    }
    bool fitted = alive && fullSuit && valid(charge);
    if (!fitted) s.prepaid = 0;
    if (grounded || !alive) s.landing = 0;

    if (fitted && (charge > 0 || s.prepaid > 0)) {
        if (!mayFly) d.action = GRANT;
        s.owned = true;
        s.landing = 0;
        if (flying) {
            d.powered = true;
            if (s.prepaid == 0) {
                s.prepaid = TICKS_PER_PACKET;
                d.debit = true;
            }
            --s.prepaid;
        }
    } else if (s.owned) {
        if (alive && !grounded && flying) s.landing = LANDING_TICKS;
        d.action = REVOKE;
        s.owned = false;
    }
    if (s.landing > 0) {
        d.protect = true;
        --s.landing;
    }
    if (fitted) d.meter = charge - int(d.debit) + (d.powered ? 1024 : 0);
    return d;
}
} // namespace flight
