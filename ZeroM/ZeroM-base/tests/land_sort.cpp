// The land's draw lists by distance: every list exactly once, rings in order, ties as the game had them.
#include "../include/land_sort.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

int main()
{
    std::mt19937 rng(56);
    static land_sort::Buckets b;
    int lists = 0;
    for (int run = 0; run < 3000; ++run) {
        const int n = run % 7 ? int(rng() % 400) : int(rng() % (land_sort::MAX + 1));
        const bool far = run & 1;
        std::vector<uint32_t> in(n), out, want;
        std::vector<int> ring(n), at(n);
        for (int i = 0; i < n; ++i) {
            in[i] = rng() << 24 | uint32_t(i);              // the game keeps which faces to draw in the top byte
            const float d = float(rng() % 14000) / 10;      // to beyond the last ring
            b.distance[i] = d * d;
            ring[i] = std::min(int(std::sqrt(b.distance[i]) * 0.125f), land_sort::STEPS - 1);
            at[i] = i;
        }
        std::stable_sort(at.begin(), at.end(), [&](int p, int q) { return far ? ring[p] > ring[q] : ring[p] < ring[q]; });
        for (int i : at) want.push_back(in[i]);
        out = in;
        b.sort(out.data(), n, far);
        assert(out == want);
        lists += n;
    }
    std::vector<uint32_t> big(land_sort::MAX + 1, 7), same = big;
    b.sort(big.data(), land_sort::MAX + 1, false);
    assert(big == same);
    struct S { int id; };
    static land_sort::Places places;
    for (int run = 0; run < 50; ++run) {
        std::vector<S> s;
        for (int i = 0; i < 1600; ++i) s.push_back({int(27000 + i * 8 % 12800 + i / 1600)});    // many share a slot
        if (run) for (auto &x : s) x.id = int(rng() % 40000);
        assert(places.find(s.data(), 1600, 50000) < 0);
        places.fill(s.data(), 1600);
        for (int i = 0; i < 1600; ++i) { const int at = places.find(s.data(), 1600, s[i].id); assert(at >= 0 && s[at].id == s[i].id); }
        assert(places.find(s.data(), 1600, 50000) < 0);
        s.resize(100);
        assert(places.find(s.data(), 100, 50000) < 0);      // fewer sections than when it was filled
    }
    std::printf("Land order: %d lists in 3000 passes, each kept once and by distance; too many are left alone\n", lists);
}
