// Mobs out of view: the list finds what was put in, and every mob keeps ticking at its rate.
#include "../include/unseen_mobs.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <set>
int main()
{
    using namespace unseen;
    assert(every(0) == 1 && every(35.9) == 1 && every(36) == 2 && every(575) == 2 && every(576) == 4);
    std::mt19937 rng(56);
    static List list;
    for (int round = 0; round < 200; ++round) {
        list.clear();
        assert(list.count == 0);
        std::set<uint32_t> in;
        const int n = int(rng() % 400);
        for (int i = 0; i < n; ++i) {
            const uint32_t m = 0x84000000u + (rng() % 0x40000u) * 16;
            if (int(in.size()) < MOST) in.insert(m);
            list.add(m, 2 + int(m >> 4) % 3);
        }
        assert(list.count == int(in.size()) && list.count <= MOST);
        for (uint32_t m : in) assert(list.rate(m) == 2 + int(m >> 4) % 3);
        for (int i = 0; i < 300; ++i) {
            const uint32_t m = 0x84000000u + (rng() % 0x40000u) * 16;
            assert(in.count(m) || list.rate(m) == 1);
        }
    }
    int busiest = 0;
    for (unsigned tick = 0; tick < 4; ++tick) {
        int working = 0;
        for (uint32_t m = 0; m < 64; ++m) working += !rests(0x85001000u + m * 0x7F0u, tick, 4);
        if (working > busiest) busiest = working;
    }
    assert(busiest <= 24);   // 16 of 64 would be perfect
    for (int each = 1; each <= 4; each *= 2) {
        int ticks = 0;
        for (unsigned tick = 0; tick < 40; ++tick) ticks += !rests(0x85123450u, tick, each);
        assert(ticks == 40 / each);
    }
    puts("unseen mobs: list and rates ok");
}
