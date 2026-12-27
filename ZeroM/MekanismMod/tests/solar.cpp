// What the solar panels make, by place and time.
#include <assert.h>
#include <stdio.h>
#include "../src/drill.h"
using namespace solar;

int main()
{
    Say why;
    auto at = [&](int tier, int dim, int place, int time, bool rain) {
        const beyond::Spot c = beyond::centre(place);
        return output(tier,dim,dim == 1 ? c.x * 16 : 5,dim == 1 ? c.z * 16 : 5,time,rain,why);
    };
    const int fe[TIERS] = {8,32,128,512,1024}, data[TIERS] = {8,11,12,13,9};
    for (int t = 0; t < TIERS; ++t) {
        const int full = JOULES[t];
        assert(full * 2 / 5 == fe[t] && full * 2 % 5 == 0 && tierOf(data[t]) == t);
        assert(at(t,0,0,6000,false) == full && why == MAKING);
        assert(at(t,0,0,6000,true) == (t == STAR ? full : full / 2) && at(t,0,0,12500,false) == (t == STAR ? full : full / 2));
        assert(at(t,1,beyond::MOON,18000,false) == 2 * full && at(t,1,beyond::MARS,18000,false) == full);
        assert(!t || full > 2 * JOULES[t - 1] || t == STAR);       // two of the tier below are never better
    }
    for (int d = 0; d < 16; ++d) if (d < 8 || d == 10 || d > 13) assert(tierOf(d) < 0);
    const int PANEL = JOULES[BASIC];
    assert(at(BASIC,0,0,18000,false) == 0 && why == NIGHT);
    assert(at(BASIC,0,0,23500,false) == PANEL / 2 && at(BASIC,0,0,24000 * 9 + 6000,false) == PANEL);
    assert(at(BASIC,-1,0,6000,false) == 0 && why == NO_SUN);
    assert(at(BASIC,1,0,6000,false) == 0 && why == NO_SUN);          // the End itself
    for (int t = 0; t < 24000; t += 500) {
        assert(at(BASIC,1,beyond::MOON,t,false) == 2 * PANEL && at(BASIC,1,beyond::MARS,t,false) == PANEL);
        assert(at(STAR,0,0,t,true) == JOULES[STAR] && at(STAR,1,beyond::MOON,t,false) == 2 * JOULES[STAR] && why == MAKING);
    }
    int longest = 0, dark = 0;
    for (int t = 0; t < 24000; ++t) { const int v = at(BASIC,0,0,t,false); dark = v ? 0 : dark + 1; if (dark > longest) longest = dark; }
    assert(longest == 10000);
    assert(clear(0) && clear(20) && !clear(1) && !clear(18));
    {   // the drill
        using namespace drill;
        const beyond::Spot moon = beyond::centre(beyond::MOON), mars = beyond::centre(beyond::MARS), pools = beyond::centre(beyond::POOLS);
        assert(works(1,moon.x * 16,moon.z * 16) && works(1,mars.x * 16,mars.z * 16) && !works(1,pools.x * 16,pools.z * 16) && !works(1,0,0) && !works(0,moon.x * 16,moon.z * 16));
        for (auto &place : FINDS) { int sum = 0; for (auto &f : place) sum += f.weight; assert(sum == WEIGHTS); }
        assert(findOf(false,0).id == 406 && findOf(false,399).id == 1387 && findOf(false,398).id == 264 && findOf(true,112).id == 15 && findOf(true,113).id == 1048 && findOf(true,202).id == 1048 && findOf(true,203).id == 14 && findOf(true,398).id == 388 && findOf(true,399).id == 1387);
        for (auto &place : FINDS) for (auto &f : place) assert(f.id != 263 && f.id != 173 && f.id != 369);      // nothing it could burn
        int work = 0;
        assert(due(work,PANEL / 10,5999) == 0 && work == 11998 && due(work,PANEL / 10,1) == 1 && work == 0);      // Mars, one Solar Panel: five minutes
        assert(due(work,solar::JOULES[STAR] / 10,7200) == 60 && due(work,5000,120) == 1 && due(work,0,1 << 30) == 0 && due(work,10,-5) == 0);
        assert(due(work,100,int64_t(1) << 40) == MOST);
        // Ten turns of ten ticks are the same as one of a hundred: being away changes nothing.
        int a = 0, b = 0, na = 0;
        for (int i = 0; i < 5000; ++i) na += due(a,30,10);
        assert(na == due(b,30,50000) && a == b);
        Store s = {};
        int next = 0;
        auto luck = [&](int bound) { next = (next * 1103 + 377) & 0xffff; return next % bound; };
        work = 0;
        int left = 60;
        assert(collect(s,false,left,luck) && !left);
        int total = 0;
        for (auto &p : s.pile) { assert(p.count >= 0 && p.count <= STACK && (!p.count || p.id)); total += p.count; }
        assert(total >= 60);
        left = 5000;
        assert(!collect(s,false,left,luck) && left > 3000 && left < 5000);
        work = FIND;
        assert(due(work,0,0) == 1);                                // full: one find stays ready
        const int64_t times[] = {0,8191,8192,123456789012};
        for (int64_t t : times) assert(joined(split(t)) == t && split(t).high < 16000);
        // Other power: the same energy makes the same finds, whichever way it comes.
        int store = 10007;
        assert(take(store,0,5000) == 5000 && take(store,0,9999) == 5000 && store == 7 && take(store,0,100) == 0);
        store = 100000;
        assert(take(store,100000,10000) == 0 && take(store,99985,10000) == 10 && store == 99990 && take(store,0,-5) == 0);
        a = b = 0;
        na = 0;
        for (int i = 0; i < 1200; ++i) na += drilled(a,2000);
        assert(na == 20 && !a && due(b,20,12000) == 20 && drilled(a,DEBT_MOST) == 7500);
        // An hour away with four panels, a small cube and a drill on one line. The panels catch up, the drill uses it.
        int owed[4], cube = 0, debt = limited(int64_t(72000) * 1000), finds = 0, progress = 0;
        uint8_t idle[4] = {}, tired = 0;
        for (int &o : owed) o = 72000 * 200;
        int turns = 0;
        for (; turns < 1200 && owed[0] + owed[1] + owed[2] + owed[3]; ++turns) {
            for (int k = 0; k < 4; ++k) {
                const int normal = 2000, room = 400000 - cube, gain = normal < room ? normal : room, more = owed[k] < (room - gain) / 2 ? owed[k] : (room - gain) / 2;
                settle(owed[k],idle[k],gain + more,normal);
                cube += gain + more;
                assert(cube <= 400000);
            }
            const int got = take(cube,0,10000 + debt);
            settle(debt,tired,got,10000);
            finds += drilled(progress,got);
        }
        printf("PASS  drill: an hour away on a pipe gives %d finds within %d s\n",finds,turns / 2);
        assert(finds >= 480 && finds <= 500 && turns < 600);
        for (int i = 0; i < PATIENCE; ++i) settle(debt,tired,8000,10000);
        assert(!debt);                                             // the panels alone never fill it up again
        printf("PASS  drill: pace, time away, full store, saved clock\n");
    }
    printf("PASS  solar: panels by day, on the Moon and Mars, star panels always\n");
}
