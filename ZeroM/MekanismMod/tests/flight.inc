#include "../src/flight.h"
#include "../src/suit.h"

static void testFlight()
{
    using namespace flight;
    for (int n = -4; n <= 4096; ++n) {
        float d = n / 16.0f;
        assert(landingDistance(d,false) == d);
        float reduced = landingDistance(d,true);
        assert(d <= 0.0f ? reduced == d : reduced >= 0.0f && reduced <= d);
        if (d > 0.0f) assert(d <= 6.0f ? !reduced : d - reduced == 6.0f);
    }
    assert(landingDistance(9.0f,true) == 3.0f);
    assert(landingDistance(12.0f,true) == 6.0f);
    puts("PASS  MekaSuit boots cushion a single six-block distance across 4,101 sample heights");
    for (int tier = M_CUBE; tier <= M_ULT_CUBE; ++tier) {
        int cap = cubeCapacity(tier);
        for (int stored : { -1, 0, 1, cap/3, cap, cap+1 }) {
            for (int q = -1; q <= CAPACITY+1; ++q) {
                for (int stack = 0; stack <= 2; ++stack) {
                    int c = stored, u = q;
                    int moved = transfer(c,cap,u,stack);
                    assert(c+u == stored+q && moved == u-q && moved >= 0);
                    if (stored < 0 || stored > cap || !valid(q) || stack != 1) {
                        assert(c == stored && u == q);
                    } else {
                        assert(u <= CAPACITY && c >= 0 && (!c || u == CAPACITY));
                        assert(!transfer(c,cap,u,stack));
                    }
                }
            }
        }
    }

    {
        Arrival arrival = {};
        int local[3];
        int packets = 0;
        assert(!arrival.resend(&local[0],0,true,GRANT));
        for (int i=0; i<2000; ++i) {
            int d = i % 3 - 1;
            int updated = 0;
            for (int t=0; t<120; ++t) {
                // Include slow client replacement and native address reuse.
                const int *client = &local[i%2 == 0 ? 0 : 1 + (t >= i%40)];
                updated += arrival.resend(client,d,true,KEEP);
            }
            assert(updated == 1 || updated == 2);
            packets += updated;
        }
        assert(!arrival.resend(nullptr,1,true,KEEP));
        assert(!arrival.resend(nullptr,1,false,REVOKE));
        for (int t=0; t<120; ++t) assert(!arrival.resend(nullptr,1,false,KEEP));
        assert(!arrival.resend(local,0,true,GRANT));
        for (int t=0; t<120; ++t) assert(!arrival.resend(local,0,true,KEEP));
        printf("PASS  Portal flight sync, 2,000 crossings with %d ability refreshes in 240,000 ticks\n",packets);
    }

    State s = {};
    assert(step(s,false,true,true,false,false,false,20).meter == -1);
    assert(step(s,false,true,true,false,false,true,0).action == KEEP);
    assert(step(s,false,true,true,false,false,true,-1).action == KEEP);
    assert(step(s,false,true,true,false,false,true,641).action == KEEP);
    assert(step(s,false,true,true,false,false,true,640).action == GRANT);
    for (int i = 0; i < 500; ++i) {
        auto d = step(s,false,true,true,true,false,true,640);
        assert(d.action == KEEP && !d.debit && !d.powered && d.meter == 640);
    }
    int remaining = 640;
    for (int t = 0; t < 6400; ++t) {
        // Repeated double-taps cannot create a free fraction of a packet.
        if (t % 3 == 0) {
            auto idle = step(s,false,true,false,true,false,true,remaining);
            assert(!idle.debit && !idle.powered && idle.meter == remaining);
        }
        auto d = step(s,false,true,false,true,true,true,remaining);
        if (d.debit) --remaining;
        assert(d.action == KEEP && d.powered && d.meter == 1024+remaining);
        assert(d.debit == (t % 10 == 0));
    }
    assert(!remaining && !s.prepaid);
    auto empty = step(s,false,true,false,true,true,true,0);
    assert(empty.action == REVOKE && !empty.powered && empty.protect && empty.meter == 0);
    for (int t = 1; t < LANDING_TICKS; ++t)
        assert(step(s,false,true,false,false,false,true,0).protect);
    assert(!step(s,false,true,false,false,false,true,0).protect);

    for (int t = 0; t < 2000; ++t) {
        bool suitOff = (t & 1), died = (t & 2);
        assert(step(s,false,true,true,false,false,true,100).action == GRANT);
        assert(step(s,false,true,false,true,true,true,100).debit);
        auto lost = step(s,false,!died,false,true,true,!suitOff,suitOff ? 99 : -1);
        assert(lost.action == REVOKE && lost.protect == !died && !s.owned && !s.prepaid);
        assert(!step(s,false,true,true,false,false,false,-1).protect);
        assert(!step(s,false,true,false,false,false,false,-1).protect);
        // Native creative, spectator and host grants survive gear changes.
        assert(step(s,false,true,true,true,true,false,-1).action == KEEP);
        assert(!s.owned);
        assert(step(s,false,true,true,false,false,true,5).action == GRANT);
        auto native = step(s,true,true,false,true,true,true,5);
        assert(native.action == KEEP && !native.debit && !s.owned && native.meter == -1);
    }
    {
        // One piece, worn, taken off and mixed with potions and beacons, tick by tick.
        using namespace suit;
        bool ours = false;
        Effect e = {};
        int given = 0, low = LONG;
        for (int t = 0; t < 20000; ++t) {
            const suit::Action a = suit::effect(ours,true,e);
            if (a == GIVE) { e = {true,LONG,0,true}; ++given; }
            assert(a != TAKE && e.there && ours);
            if (e.ticks < low) low = e.ticks;
            if (--e.ticks <= 0) e = {};
        }
        assert(low > 200 && given == 20000 / (LONG - RENEW) );
        assert(suit::effect(ours,false,e) == TAKE && !ours);
        assert(suit::effect(ours,false,{}) == LEAVE);
        // A drunk potion: longer or stronger than ours stays and is not renewed, and never taken away.
        for (const Effect &potion : {Effect{true,3600,0,false}, Effect{true,900,1,false}, Effect{true,30,1,false}}) {
            ours = false;
            assert(suit::effect(ours,true,potion) == LEAVE && !ours);
            assert(suit::effect(ours,false,potion) == LEAVE);
            ours = true;
            assert(suit::effect(ours,false,potion) == LEAVE && !ours);
        }
        // A weak one about to run out is taken over.
        assert(suit::effect(ours,true,{true,100,0,false}) == GIVE && ours);

        float normal = 0;
        assert(stride(normal,0.6f,false,false) == 0.6f && normal == 0.6f);
        assert(stride(normal,0.6f,true,false) == 1.0f && stride(normal,1.0f,true,false) == 1.0f);
        assert(stride(normal,1.0f,true,true) == 0.6f && stride(normal,1.0f,false,false) == 0.6f);
        float unknown = 0;
        assert(stride(unknown,1.0f,false,false) == 1.0f && stride(unknown,0.0f,true,false) == 0.0f);
        puts("PASS  MekaSuit powers: renewed before flicker, potions and beacons kept, step height restored");
    }
    puts("PASS  4 charging tiers, 6,400 paid flight ticks, toggle spam, landing and 2,000 permission transitions");
}
