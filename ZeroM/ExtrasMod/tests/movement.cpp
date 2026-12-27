// Exercise the shipping movement hook against the native step contract.
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "../../common/include/zerom_daylight.h"
#define sceClibSnprintf std::snprintf
#include "../src/settings.h"
#include "daylight.inc"

struct Player {
    uint8_t first[0x15C], ground, gap1[0x729 - 0x15D], flying, gap2[0x900 - 0x72A];
    int delay;
    uint8_t returned, gap3[0x949 - 0x905], autoJump, gap4[2];
    int queued;
    bool passenger, water, sneak, sprinting, hungry, blind, usingItem, obstacle, jumpPressed, jumped;
    float previous, forward, strafe;
    bool isPassenger() const { return passenger; }
    bool isInWater() const { return water; }
    bool isSneaking() const { return sneak; }
    bool isSprinting() const { return sprinting; }
    bool isUsingItem() const { return usingItem; }
};
static_assert(offsetof(Player, returned) == 0x904 && offsetof(Player, queued) == 0x94C, "movement fixture");

static int steps;
static void nativeStep(Player *p)
{
    ++steps;
    if (p->delay > 0) --p->delay;
    p->jumped = p->jumpPressed || p->queued > 0;
    if (p->queued > 0) --p->queued;
    if (p->usingItem) p->delay = 0;
    if ((p->ground || p->water) && !p->sprinting && !p->hungry && !p->usingItem && !p->blind && !p->passenger) {
        if (p->sneak || p->previous >= .8f || p->forward < .8f) {
            if (p->delay && !p->forward) p->returned = 1;
        } else if (!p->delay) {
            p->delay = 9;
            p->returned = 0;
        } else if (p->returned) {
            p->sprinting = true;
            p->delay = p->returned = 0;
        }
    }
    if (p->forward < .8f || p->strafe > .8f || p->strafe < -.8f || p->hungry)
        p->sprinting = false;
    if (p->ground && !p->sneak && !p->passenger && p->autoJump && p->obstacle && p->forward)
        p->queued = 1;
    p->previous = p->forward;
}
struct Loader {
    struct Player *Player;
    void *Server;
    void *hookGameFunction(uint32_t address, const void *hook) {
        assert(address == 0x817E91A4 && hook);
        return this;
    }
};
static Loader state;
static Loader *zm = &state;
namespace zitems {
template<class T> static T &field(void *player, uint32_t offset)
{
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(player) + offset);
}
}
#define ZEROM_NEXT(hook, ref, player) nativeStep(player)
#include "../src/movement.inc"
static int after;
namespace movement { static void afterStep(Player *) { ++after; } }

static void testOptions()
{
    assert(featureEnabled(F_SKIP_PSN) && featureEnabled(F_SKIP_AUTOSAVE));
    readSettings("Skip PSN notice=0\r\nSkip autosave notice=1\n");
    assert(!featureEnabled(F_SKIP_PSN) && featureEnabled(F_SKIP_AUTOSAVE));
    assert(featureEnabled(F_SPRINT) && !featureEnabled(F_JUMP) && featureEnabled(F_TREE));
    readSettings("\r\n=1\nAuto=0\nAuto jump=1x\nTree felling=\nAuto sprint=2\nAuto jump=");
    assert(featureEnabled(F_SPRINT) && !featureEnabled(F_JUMP) && featureEnabled(F_TREE));
    readSettings("Tree felling=0\nAuto sprint=0\r\nAuto jump=1");
    assert(!featureEnabled(F_SPRINT) && featureEnabled(F_JUMP) && !featureEnabled(F_TREE));
    assert(!featureEnabled(F_KEEP_INVENTORY) && !featureEnabled(F_ALWAYS_DAY));
    readSettings("Keep Inventory=11\r\nAlways Day=\nAlways Day=2");
    assert(!featureEnabled(F_KEEP_INVENTORY) && !featureEnabled(F_ALWAYS_DAY));
    readSettings("Keep Inventory=1\r\nAlways Day=1");
    assert(featureEnabled(F_KEEP_INVENTORY) && featureEnabled(F_ALWAYS_DAY));
    char text[640];
    static_assert(NUM_FEATURES <= 32,"one bit each");
    for (uint32_t n = 0; n < 1u << 19; ++n) {
        const uint32_t mask = n < 2 * NUM_FEATURES ? (n & 1 ? ~(1u << n / 2) : 1u << n / 2) : n * 0x9E3779B1u;
        for (int i = 0; i < NUM_FEATURES; ++i) setFeature(i, mask >> i & 1);
        assert(!formatSettings(text, 32));
        assert(formatSettings(text, sizeof text) > 0);
        for (int i = 0; i < NUM_FEATURES; ++i) setFeature(i, !featureEnabled(i));
        readSettings(text);
        for (int i = 0; i < NUM_FEATURES; ++i) assert(featureEnabled(i) == bool(mask >> i & 1));
    }
    std::printf("PASS  Extras defaults, old settings, malformed keys and %d mixed toggle round trips\n",1 << 19);
}

static void testSprint()
{
    // Start at rest, then cross the engine's 0.8 threshold exactly.
    for (int mask = 0; mask < 1024; ++mask) {
        Player p = {};
        state.Player = &p;
        setFeature(F_SPRINT, mask & 1);
        p.ground = !(mask & 2);
        p.passenger = mask & 4;
        p.water = mask & 8;
        p.flying = !!(mask & 16);
        p.sneak = mask & 32;
        p.hungry = mask & 64;
        p.blind = mask & 128;
        p.usingItem = mask & 256;
        p.strafe = mask & 512 ? .81f : 0.f;
        p.forward = .799f;
        movement::aiStep(&p);
        assert(!p.sprinting && !p.delay && !p.returned);
        p.forward = .8f;
        movement::aiStep(&p);
        assert(p.sprinting == (mask == 1));
        p.forward = 0;
        movement::aiStep(&p);
        assert(!p.sprinting);
    }
    assert(steps == 3072 && after == steps);
    Player p = {};
    state.Player = &p;
    p.ground = 1;
    setFeature(F_SPRINT, true);
    movement::aiStep(&p);
    setFeature(F_SPRINT, false);
    for (float forward : {1.f, 0.f, 1.f}) {
        assert(!p.sprinting);
        p.forward = forward;
        movement::aiStep(&p);
    }
    assert(p.sprinting); // manual double tap still works
    p.forward = .6f;
    movement::aiStep(&p);
    assert(!p.sprinting);
    std::puts("PASS  1024 sprint combinations, release to stop, slow walking and native double tap");
}

static void testJump()
{
    setFeature(F_SPRINT, true);
    for (int mask = 0; mask < 64; ++mask) {
        Player p = {};
        state.Player = &p;
        p.ground = 1;
        p.forward = .5f;
        p.autoJump = !!(mask & 1);
        setFeature(F_JUMP, mask & 2);
        p.flying = !!(mask & 4);
        p.passenger = mask & 8;
        p.obstacle = mask & 16;
        p.sneak = mask & 32;
        const bool expected = (mask & ~1) == 18;
        movement::aiStep(&p);
        assert(!p.jumped && p.queued == expected && p.autoJump == (mask & 1));
        p.obstacle = false;
        movement::aiStep(&p);
        assert(p.jumped == expected && !p.queued && p.autoJump == (mask & 1));
        p.queued = 1;
        setFeature(F_JUMP, false);
        movement::aiStep(&p);
        assert(!p.jumped && !p.queued);
        p.jumpPressed = true;
        movement::aiStep(&p);
        assert(p.jumped);
    }
    // A different player or a remote session keeps its original settings.
    Player p = {};
    p.ground = p.autoJump = 1;
    p.obstacle = true;
    p.forward = 1;
    state.Player = nullptr;
    movement::aiStep(&p);
    assert(!p.sprinting && p.queued);
    state.Player = &p;
    state.Server = nullptr;
    movement::aiStep(&p);
    assert(p.jumped);
    std::puts("PASS  64 auto jump cases, queued steps, manual jump, native option restoration and player isolation");
}

int main()
{
    state.Server = zm;
    assert(movement::install());
    daylightTests::run();
    testOptions();
    testSprint();
    testJump();
}
