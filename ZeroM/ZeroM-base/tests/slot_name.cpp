// The slot number read directly must be what sscanf reads.
#include "../include/slot_name.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <string>

int main()
{
    auto same = [](const std::string &s) {
        int a = -77, b = -77;
        const int ra = std::sscanf(s.c_str(), "slot_%d", &a), rb = slot_name::number(s.c_str(), &b);
        if (ra != rb || a != b) { std::printf("\"%s\": %d %d and %d %d\n", s.c_str(), ra, a, rb, b); assert(false); }
    };
    for (int i = 0; i < 3000; ++i) same("slot_" + std::to_string(i));
    for (const char *s : {"", "s", "slot", "slot_", "slot_ ", "slot_-", "slot_-4", "slot_+7", "slot_ 12", "slot_x", "slots_4", "Slot_4",
                          "slot_4b", "slot_007", "pointerIcon", "slot_12 ", "hslot_3", "slot_-1"}) same(s);
    std::mt19937 rng(56);
    const char letters[] = "slot_0123456789- +x";
    for (int run = 0; run < 200000; ++run) {
        std::string s = rng() % 2 ? "slot_" : "";
        for (int n = int(rng() % 8); n > 0; --n) s += letters[rng() % (sizeof letters - 1)];
        same(s);
    }
    std::puts("Slot names: 203018 texts read as sscanf reads them");
}
