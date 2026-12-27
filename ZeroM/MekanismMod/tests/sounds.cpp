// Which machines are heard, from where, and the mixer: no clicks, no overflow, silence when nothing runs.
#include "../src/work_status.h"
#include "../src/machines.h"
#include "../src/sounds.h"
#include <assert.h>
#include <math.h>
#include <random>
#include <set>
#include <stdio.h>
#include <string.h>
#include <vector>
using namespace sounds;

static std::vector<uint8_t> data;
static Mixer mixer;
static int16_t out[2 * FRAMES];

int main()
{
    if (FILE *f = fopen("MekanismMod/src/loops.bin","rb")) {
        data.resize(LOOP_BYTES + 1);
        data.resize(fread(data.data(),1,data.size(),f));
        fclose(f);
    }
    assert(data.size() == LOOP_BYTES);
    std::set<int> used;
    for (int t = 0; t < NUM_MACHINES; ++t) {
        const int v = voiceOf(t);
        assert(v >= -1 && v < NUM_LOOPS && voiceOf(baseOf(t)) == v);
        const bool quiet = isCube(t) || t == M_FLUID_TANK || t == M_CHEM_TANK || t == M_BUILDER || t == M_CLOCHE || t == M_FARM;
        assert((v < 0) == quiet);
        if (v >= 0) used.insert(v);
        assert(!running(t,IDLE,0) && !running(t,NO_POWER,0) && !running(t,BLOCKED,0));
        assert(isGenerator(t) ? running(t,IDLE,5) && !running(t,RUNNING,0) : running(t,RUNNING,0));
    }
    assert(int(used.size()) == NUM_LOOPS);
    assert(quietOf(0) == 1 && quietOf(UP_MAX[UP_MUFFLING]) == 0 && quietOf(1) < 1 && quietOf(1) > quietOf(2));
    // Every loop decodes to its loudness, and its end runs into its start without a jump.
    for (int v = 0; v < NUM_LOOPS; ++v) {
        const LoopData &l = LOOPS[v];
        assert(l.offset + l.samples / 2 <= LOOP_BYTES && !(l.samples & 1) && l.samples > FRAMES);
        Decoder d;
        d.rewind(v);
        std::vector<int> pcm(2 * l.samples);
        for (int &s : pcm) s = d.next(v,data.data());
        double power = 0;
        int jump = 0;
        for (uint32_t i = 1; i < l.samples; ++i) {
            power += double(pcm[i]) * pcm[i];
            jump = std::max(jump,abs(pcm[i] - pcm[i - 1]));
            assert(pcm[i] == pcm[i + l.samples]);
        }
        const double rms = sqrt(power / l.samples);
        assert(rms > 500 && rms < 3200 && abs(pcm[l.samples] - pcm[l.samples - 1]) <= 2 * jump);
    }
    for (float v : {0.01f,0.5f,1.0f,3.0f,77.0f,256.0f}) assert(fabsf(root(v) - sqrtf(v)) < 0.001f * sqrtf(v));
    // The nearest machine of a kind, and no pulling back and forth between two alike.
    Board b = {};
    b.offer(1,3,0,0,9,1,1000);
    b.offer(1,-3.01f,0,0,9.06f,1,1000);
    assert(b.best[1].x == 3);
    b.offer(1,1,0,0,1,1,1010);
    assert(b.best[1].x == 1);
    b.offer(1,3,0,0,9,1,1010 + LATE);
    assert(b.best[1].x == 3);                       // the near one stopped
    b.offer(1,3,0,0,9,0,2000);
    assert(b.best[1].volume == 0);                  // muffled while it runs
    b.offer(2,20,0,0,400,1,1000); b.offer(-1,0,0,0,0,1,1000); b.offer(3,1,0,0,1,0,1000);
    assert(!b.best[2].at && !b.best[3].at);
    // Sides. Looking south, west is on the right.
    const Listener ear = {0,0,0,-1,0,1};
    float l, r, l2, r2;
    aim({-5,0,0,1,1,1000},ear,1000,&l,&r); assert(r > 2 * l && l > 0);
    aim({5,0,0,1,1,1000},ear,1000,&l2,&r2); assert(fabsf(l2 - r) < 1e-4f && fabsf(r2 - l) < 1e-4f);
    aim({0,0,5,1,1,1000},ear,1000,&l,&r); assert(l == r);
    aim({0.1f,0,0,1,1,1000},ear,1000,&l,&r); assert(l < 1.1f * r);
    aim({0,0,15.99f,1,1,1000},ear,1000,&l,&r); assert(l > 0 && l < 0.001f);
    aim({0,0,17,1,1,1000},ear,1000,&l,&r); assert(l == 0 && r == 0);
    aim({0,0,1,1,1,1000},ear,1000 + LATE,&l,&r); assert(l == 0);
    // Nothing running: nothing is written. Everything running at once: no overflow, and it fades out to nothing again.
    b = Board();
    memset(out,0x55,sizeof out);
    assert(mixer.mix(b,ear,data.data(),5000,out) == 0 && out[0] == 0x5555);
    std::mt19937 rng(4);
    uint32_t now = 5000;
    int last = 0, most = 0, biggest = 0;
    for (int turn = 0; turn < 400; ++turn, now += 23) {
        if (turn < 200) for (int v = 0; v < NUM_LOOPS; ++v) b.offer(v,float(rng() % 9) - 4,0,float(rng() % 9) - 4,16,1,now);
        const int n = mixer.mix(b,ear,data.data(),now,out);
        most = std::max(most,n);
        if (turn == 100) assert(n == NUM_LOOPS);
        if (turn >= 300) assert(n == 0);
        if (n) for (int i = 0; i < FRAMES; ++i) biggest = std::max(biggest,abs(out[2 * i]));
        last = n;
    }
    assert(!last && biggest > 2000);
    // One machine fades in and out: from one sample to the next it never jumps further than the loop itself does.
    for (int v = 0; v < NUM_LOOPS; ++v) {
        Board one = {};
        Decoder d;
        d.rewind(v);
        int jump = 0, before = d.next(v,data.data());
        for (uint32_t i = 1; i < LOOPS[v].samples; ++i) { const int s = d.next(v,data.data()); jump = std::max(jump,abs(s - before)); before = s; }
        int heardBefore = 0;
        for (int turn = 0; turn < 260; ++turn, now += 23) {
            if (turn < 150) one.offer(v,2,0,2,8,1,now);
            const int n = mixer.mix(one,ear,data.data(),now,out);
            for (int i = 0; i < FRAMES; ++i) {
                const int s = n ? out[2 * i] : 0;
                assert(abs(s - heardBefore) <= jump + 2);
                heardBefore = s;
            }
        }
        assert(!heardBefore);
    }
    printf("PASS  %d Mekanism loops, %d KB, seamless, sides, fades and all at once\n",int(NUM_LOOPS),int(LOOP_BYTES / 1024));
}
