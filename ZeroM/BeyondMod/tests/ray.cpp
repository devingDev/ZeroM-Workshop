// Shots of the aliens: when they stand, aim and fire, and who can dodge.
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "../src/warden.h"
using namespace beyond;

static bool aimed(const float (&eye)[3], const float (&spot)[3], const float (&p)[3])       // p: the middle of a player as the alien sees it
{
    float d[3] = {spot[0] - eye[0],spot[1] - eye[1],spot[2] - eye[2]}, at;
    const float l = sqrtf(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]);
    for (float &v : d) v /= l;
    const double box[6] = {p[0] - 0.3,p[1] - 1.1,p[2] - 0.3,p[0] + 0.3,p[1] + 0.7,p[2] + 0.3};
    return hitBox(eye,d,box,0.1f,ALIEN_REACH + 4,at);
}
struct Fight { int shots, hits, chirps, stood, first; };
template<class Path, class Clear> static Fight fight(int ticks, Path path, Clear clear)
{
    Fight f = {0,0,0,0,-1};
    const float eye[3] = {0,1.62f,0};
    Gunner g = {};
    unsigned luck = 7;
    for (int t = 0; t < ticks; ++t) {
        float p[3];
        path(t,p);
        if (!t) g.start(&g,p);
        const float dist = sqrtf(p[0]*p[0] + (p[1]-eye[1])*(p[1]-eye[1]) + p[2]*p[2]);
        if (g.due()) g.look(clear(t) && dist < ALIEN_REACH,p);
        luck = luck * 1103515245u + 12345;
        const Gunner::Act act = g.step(dist,p,int(luck >> 16));
        if (act == Gunner::PICK) ++f.chirps;
        if (act != Gunner::WALK) ++f.stood;
        if (act == Gunner::FIRE) { ++f.shots; if (f.first < 0) f.first = t; f.hits += clear(t) && aimed(eye,g.spot,p); }
    }
    return f;
}
struct Boss { int salvos, hits, warned, kinds, shortest; };
template<class Path, class Clear> static Boss boss(int ticks, float part, Path path, Clear clear)
{
    Boss b = {0,0,0,0,999};
    const float eye[3] = {0,2.2f,0};
    Warden w = {};
    unsigned luck = 7;
    int picked = -1;
    for (int t = 0; t < ticks; ++t) {
        float p[3];
        path(t,p);
        if (!t) w.wake(p);
        const float dist = sqrtf(p[0]*p[0] + (p[1]-eye[1])*(p[1]-eye[1]) + p[2]*p[2]);
        if (w.due()) w.look(clear(t) && dist < WARDEN_REACH,p);
        luck = luck * 1103515245u + 12345;
        const Warden::Act act = w.step(dist,p,part,int(luck >> 16 & 0xFFFF));
        if (act == Warden::WARN) { ++b.warned; picked = t; }
        if (act != Warden::FIRE) continue;
        assert(picked >= 0);                                     // never without a warning
        if (t - picked < b.shortest) b.shortest = t - picked;
        picked = -1;
        float d[3] = {w.spot[0] - eye[0],w.spot[1] - eye[1],w.spot[2] - eye[2]}, all[RING_RAYS][3];
        const float l = sqrtf(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]);
        for (float &v : d) v /= l;
        const int n = salvo(w.kind,w.kind == Warden::RING && !w.left,d,all);
        bool hit = false;
        for (int i = 0; i < n; ++i) { float at; const double box[6] = {p[0] - 0.3,p[1] - 1.1,p[2] - 0.3,p[0] + 0.3,p[1] + 0.7,p[2] + 0.3}; assert(fabsf(all[i][0]*all[i][0] + all[i][1]*all[i][1] + all[i][2]*all[i][2] - 1) < 1e-3f); hit |= hitBox(eye,all[i],box,0.1f,WARDEN_REACH,at); }
        ++b.salvos; b.hits += hit; b.kinds |= 1 << w.kind;
    }
    return b;
}
int main()
{
    const float eye[3] = {0,1.6f,0}, ahead[3] = {0,0,1}, aside[3] = {1,0,0};
    const double box[6] = {-0.3,0,5,0.3,1.8,5.6};
    float at;
    assert(hitBox(eye,ahead,box,0,10,at) && fabsf(at - 5) < 1e-4f && !hitBox(eye,ahead,box,0,4,at) && !hitBox(eye,aside,box,0,10,at));
    auto open = [](int) { return true; };
    auto still = [](int, float (&p)[3]) { p[0] = 0; p[1] = 1.1f; p[2] = 8; };
    const Fight a = fight(1200,still,open);                      // a minute in the open, eight blocks away
    assert(a.shots == a.hits && a.shots >= 22 && a.shots <= 42 && a.chirps >= a.shots && a.first >= ALIEN_FIRST - 1 && a.first < 30);
    const Fight b = fight(1200,still,[](int) { return false; });  // behind a wall: it walks and never fires
    assert(!b.shots && !b.stood);
    const Fight c = fight(1200,[](int, float (&p)[3]) { p[0] = 0; p[1] = 1.1f; p[2] = 30; },open);
    assert(!c.shots && !c.stood);
    const Fight run = fight(12000,[](int t, float (&p)[3]) { const int k = t % 120; p[0] = (k < 60 ? k : 120 - k) * 0.216f - 6.5f; p[1] = 1.1f; p[2] = 8; },open);
    assert(run.hits * 100 > run.shots * 20 && run.hits * 100 < run.shots * 65);          // running to and fro dodges about half
    int group = 0, lone = 0;                                     // six at once take turns, and each of them gets some
    {
        Gunner six[6];
        const float p[3] = {0,1.1f,8};
        int last = -9, fired[6] = {};
        unsigned luck = 7;
        for (auto &g : six) g.start(&g,p);
        for (int t = 0; t < 1200; ++t) for (int i = 0; i < 6; ++i) {
            if (six[i].due()) six[i].look(true,p);
            luck = luck * 1103515245u + 12345;
            const Gunner::Act act = six[i].step(8,p,int(luck >> 16),t / 10 - last > 1);
            if (act == Gunner::PICK) last = t / 10;
            if (act == Gunner::FIRE) { ++group; ++fired[i]; }
        }
        lone = fired[0];
        for (int n : fired) if (n < lone) lone = n;
    }
    if (group < 50 || group > 62 || lone < 2) printf("group %d, quietest %d\n",group,lone);
    assert(group >= 50 && group <= 62 && lone >= 2);
    int most = 0;
    const float PARTS[3] = {1.0f,0.5f,0.1f};
    for (float part : PARTS) {                        // the three parts of the fight
        auto near = [](int, float (&p)[3]) { p[0] = 0; p[1] = 1.1f; p[2] = 9; };
        const Boss s = boss(2400,part,near,open), hid = boss(2400,part,near,[](int) { return false; }), far = boss(2400,part,[](int, float (&p)[3]) { p[0] = 0; p[1] = 1.1f; p[2] = 30; },open);
        const Boss r = boss(24000,part,[](int t, float (&p)[3]) { const int k = t % 120; p[0] = (k < 60 ? k : 120 - k) * 0.216f - 6.5f; p[1] = 1.1f; p[2] = 9; },open);
        printf("warden at %d%%: %d shots a minute, stands %d%%, runs %d%%, shortest warning %d ticks, kinds %d\n",int(part * 100),s.salvos / 2,s.hits * 100 / s.salvos,r.hits * 100 / r.salvos,s.shortest,s.kinds);
        assert(!hid.salvos && !far.salvos && s.salvos > most && s.shortest >= 9 && s.hits * 100 > s.salvos * 60 && r.hits * 100 < r.salvos * 60 && r.hits * 100 > r.salvos * 10);
        most = s.salvos;
    }
    printf("PASS  six aliens together: %d shots a minute, the quietest %d\n",group,lone);
    printf("PASS  aliens: %d shots a minute at one who stands, %d%% hits, %d%% at a runner, none through walls or from afar\n",a.shots,a.hits * 100 / a.shots,run.hits * 100 / run.shots);
}
