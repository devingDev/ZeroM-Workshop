#pragma once
#include "zerom_blocks.h"

namespace pipez {
struct Ingredient { int id, count, aux; };
struct Pattern { Ingredient result, inputs[4]; };

// One distinct entry per input kind. A held sample selects the output variant.
static const Pattern patterns[] = {
    {{ZM_BLOCK_PIPEZ,8,0}, {{265,2,0},{20,1,0}}},
    {{ZM_BLOCK_PIPEZ,1,1}, {{ZM_BLOCK_PIPEZ,1,0},{331,1,0},{265,1,0}}},
    {{ZM_BLOCK_PIPEZ,4,2}, {{265,2,0},{20,1,0},{331,1,0}}},
    {{ZM_BLOCK_PIPEZ,4,3}, {{265,2,0},{20,1,0},{325,1,0}}},
    {{ZM_BLOCK_PIPEZ,4,4}, {{265,2,0},{20,1,0},{266,1,0}}},
    {{ZM_BLOCK_PIPEZ,4,5}, {{265,2,0},{20,1,0},{264,1,0}}},
    {{ZM_BLOCK_PIPEZ,1,6}, {{ZM_BLOCK_PIPEZ,1,1},{331,1,0}}},
    {{ZM_BLOCK_PIPEZ,1,8}, {{265,4,0},{331,4,0},{266,1,0}}},
    {{ZM_BLOCK_PIPEZ,8,9}, {{20,2,0},{331,1,0}}},
    {{ZM_BLOCK_PIPEZ,1,10},{{20,3,0},{331,2,0},{58,1,0},{265,3,0}}},
    {{ZM_BLOCK_PIPEZ,1,11},{{ZM_BLOCK_PIPEZ,1,9},{154,1,0}}},
    {{ZM_BLOCK_PIPEZ,1,12},{{ZM_BLOCK_PIPEZ,1,9},{158,1,0}}},
    {{50,4,0},  {{263,1,0},{280,1,0}}},
    {{54,1,0},  {{5,8,0}}},
    {{61,1,0},  {{4,8,0}}},
    {{58,1,0},  {{5,4,0}}},
};
static const Pattern *pattern(int id, int aux)
{
    for (const auto &p : patterns)
        if (p.result.id == id && p.result.aux == aux)
            return &p;
    return nullptr;
}

// Digits identify entries in Pattern::inputs. Ignore surrounding blank rows
// and columns. Empty shape strings identify shapeless recipes.
static const char *const shapes[] = {
    "121......", "", "121.3....", "121.3....", "121.3....", "121.3....",
    "12.......", "121232121", "121......", "111232444", "", "",
    "1..2.....", "1111.1111", "1111.1111", "11.11...."
};
static_assert(sizeof shapes / sizeof *shapes == sizeof patterns / sizeof *patterns, "missing grid shape");

static const Pattern *matchGrid(const Ingredient (&cells)[9])
{
    int left = 3, top = 3;
    for (int i = 0; i < 9; ++i) {
        if (!cells[i].id) continue;
        if (i%3 < left) left = i%3;
        if (i/3 < top) top = i/3;
    }
    if (top == 3) return nullptr;
    for (unsigned k = 0; k < sizeof patterns / sizeof *patterns; ++k) {
        const Pattern &p = patterns[k];
        int used[4] = {};
        bool valid = true;
        for (int i = 0; i < 9 && valid; ++i) {
            if (!cells[i].id) continue;
            int j = 0;
            while (j < 4 && (p.inputs[j].id != cells[i].id || p.inputs[j].aux != cells[i].aux))
                ++j;
            if (j == 4 || ++used[j] > p.inputs[j].count)
                valid = false;
            else if (*shapes[k] && shapes[k][i - top*3 - left] != '1' + j)
                valid = false;
        }
        for (int j = 0; j < 4; ++j)
            valid &= used[j] == p.inputs[j].count;
        if (valid) return &p;
    }
    return nullptr;
}

enum CraftStatus { CRAFTED, MISSING, CANCELLED, REFUND_FAILED };
template<class Count, class Take, class Refund, class Deliver>
CraftStatus craft(const Pattern &p, Count count, Take take, Refund refund, Deliver deliver)
{
    for (auto in : p.inputs)
        if (in.count && count(in) < in.count)
            return MISSING;
    int taken[4] = {};
    int i = 0;
    for (; i < 4 && p.inputs[i].count; ++i) {
        taken[i] = take(p.inputs[i]);
        if (taken[i] != p.inputs[i].count)
            break;
    }
    if ((i == 4 || !p.inputs[i].count) && deliver(p.result))
        return CRAFTED;
    bool ok = true;
    for (int j = 3; j >= 0; --j)
        if (taken[j] && !refund(p.inputs[j], taken[j]))
            ok = false;
    return ok ? CANCELLED : REFUND_FAILED;
}
}
