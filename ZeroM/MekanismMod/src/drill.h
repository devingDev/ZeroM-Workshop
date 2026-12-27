#pragma once
// The Space Drill: it stands on the Moon or Mars, runs on solar panels against its sides, cubes, generators or RF pipes, and keeps its finds.
// It works by the clock. Nothing ticks while the player is away, so the time is made up when they come back.
// That is honest up there: no night, no clouds, a panel always makes the same. Pure rules, shared with the PC tests.
#include "solar.h"
namespace drill {
enum { SLOTS = 18, FULL_SPEED = 100, FIND = 12000, STACK = 64, MOST = 8000 };   // power in 10 J/t. A Solar Panel on Mars: a find in five minutes, from the Titanium one on: ten a minute
enum Say { IDLE_DRILL, DRILLING, NO_PANEL, WRONG_PLACE, STORE_FULL };
struct Find { short id, count, weight; };
enum { FIND_KINDS = 7, WEIGHTS = 400 };
// Mostly what a player keeps using up. Titanium and Ember are needed once, so there is little of them.
// No coal: a drill that finds its own fuel would run on nothing.
static const Find FINDS[2][FIND_KINDS] = {
    {{406,4,83},{331,5,80},{348,3,80},{1380,2,40},{1381,1,60},{264,1,56},{1387,1,1}},       // quartz, redstone, glowstone dust, Moon Cheese, Titanium, diamond, Star Core
    {{15,4,113},{1048,3,90},{14,3,80},{1382,1,40},{264,1,56},{388,1,20},{1387,1,1}}};       // iron ore, osmium ore, gold ore, Ember, diamond, emerald, Star Core
static bool works(int dim, int x, int z)
{
    if (dim != 1) return false;
    const int place = beyond::placeAt(x,z);
    return place == beyond::MOON || place == beyond::MARS;
}
static inline const Find &findOf(bool mars, int luck)            // luck: 0 to WEIGHTS - 1
{
    int k = 0;
    while (k < FIND_KINDS - 1 && luck >= FINDS[mars][k].weight) luck -= FINDS[mars][k++].weight;
    return FINDS[mars][k];
}
struct Store {
    struct Pile { int id, count; } pile[SLOTS];
    bool add(const Find &f)                                      // all of it or nothing
    {
        int room = 0;
        for (const Pile &p : pile) room += !p.count ? int(STACK) : p.id == f.id ? STACK - p.count : 0;
        if (room < f.count) return false;
        int left = f.count;
        for (int pass = 0; pass < 2; ++pass)
            for (Pile &p : pile) {
                if (!left || (pass ? p.count != 0 : !p.count || p.id != f.id)) continue;
                const int n = left < STACK - p.count ? left : STACK - p.count;
                p = {f.id,p.count + n};
                left -= n;
            }
        return true;
    }
};
// `power` ran for `elapsed` ticks on top of `work`. Leaves the rest in `work` and says how many finds are due.
static inline int due(int &work, int power, int64_t elapsed)
{
    if (power < 0) power = 0;
    if (power > FULL_SPEED) power = FULL_SPEED;
    if (elapsed < 0) elapsed = 0;
    if (elapsed > int64_t(MOST) * FIND) elapsed = int64_t(MOST) * FIND;       // more never fits, chests around it included
    const int64_t all = (work > 0 ? work : 0) + elapsed * power, n = all / FIND;
    work = int(all % FIND);
    return n > MOST ? int(MOST) : int(n);
}
// Puts the finds away. When one has no room, `n` says how many are left.
template <class Luck> static bool collect(Store &store, bool mars, int &n, Luck luck)
{
    for (; n > 0; --n) if (!store.add(findOf(mars,luck(WEIGHTS)))) return false;
    return true;
}
// ---- power that is not a panel against it, in joules ----
enum { JOULES = 10, AWAY = 1200, PATIENCE = 60, DEBT_MOST = 900000000 };      // PATIENCE: turns without power before the time away is given up
static inline int limited(int64_t joules) { return joules < 0 ? 0 : joules > DEBT_MOST ? int(DEBT_MOST) : int(joules); }
static inline int take(int &stored, int keep, int want)          // whole steps of JOULES
{
    int n = stored - keep < want ? stored - keep : want;
    n = n > 0 ? n / JOULES * JOULES : 0;
    stored -= n;
    return n;
}
// The time away is made up afterwards, as fast as power comes. `debt` is what it could have used.
static inline void settle(int &debt, uint8_t &idle, int got, int normal)
{
    if (got > normal) { debt -= got - normal; idle = 0; }
    else if (got == normal && debt > 0) idle = 0;
    else if (++idle >= PATIENCE) debt = idle = 0;
    if (debt < 0) debt = 0;
}
static inline int drilled(int &work, int joules)                 // finds out of that much energy
{
    work += joules / JOULES;
    const int n = work / FIND;
    work %= FIND;
    return n;
}
static inline bool isChest(int id) { return id == 54 || id == 146 || id == 154 || (id >= 219 && id <= 234); }      // chests, hopper, shulker boxes
// The clock in the machine's saved numbers, 13 bits each.
struct Clock { int low, middle, high; };
static inline Clock split(int64_t t) { return {int(t & 8191),int(t >> 13 & 8191),int(t >> 26 & 8191)}; }
static inline int64_t joined(const Clock &c) { return int64_t(c.high) << 26 | int64_t(c.middle) << 13 | c.low; }
}
