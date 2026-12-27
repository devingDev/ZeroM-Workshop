#pragma once
#include <stdint.h>

// Decide where each stack goes. No game calls and no ownership here. The
// result only names existing stacks, so a stack with extra data is moved
// and never rebuilt.
namespace sorting {
enum { MAX_SLOTS = 54 };

struct Item {
    int id, aux, count, limit;  // id 0 = empty, -1 = not in the registry
    bool plain;                 // no extra data, may join an equal stack
};
struct Place { int from, count; };  // from -1 = empty

static inline bool before(const Item &a, const Item &b)
{
    if (a.id != b.id) {
        if (a.id < 0 || b.id < 0) return b.id < 0;  // unknown items last
        return a.id < b.id;
    }
    if (a.aux != b.aux) return a.aux < b.aux;
    return a.plain && !b.plain;
}

static inline bool joins(const Item &a, const Item &b)
{
    return a.plain && b.plain && a.id > 0 && a.id == b.id && a.aux == b.aux;
}

// Returns the number of slots that change, or -1 for an unusable request.
static int plan(const Item *in, int n, Place *out)
{
    if (!in || !out || n < 1 || n > MAX_SLOTS) return -1;
    int order[MAX_SLOTS], size = 0;
    for (int i = 0; i < n; ++i) {
        if (!in[i].id) continue;
        if (in[i].count <= 0) return -1;
        int k = size++;
        while (k && before(in[i],in[order[k-1]])) { order[k] = order[k-1]; --k; }
        order[k] = i;  // equal stacks keep their order, a second press does nothing
    }
    int used = 0;
    for (int a = 0; a < size;) {
        int b = a + 1, limit = in[order[a]].limit;
        int total = in[order[a]].count;
        bool merge = limit > 1 && total <= limit;
        while (b < size && joins(in[order[a]],in[order[b]])) {
            total += in[order[b]].count;
            if (in[order[b]].count > limit) merge = false;  // leave oversized stacks alone
            ++b;
        }
        for (int k = a; k < b; ++k) {
            int count = in[order[k]].count;
            if (merge && b - a > 1) {
                if (!total) break;
                count = total < limit ? total : limit;
                total -= count;
            }
            out[used++] = {order[k],count};
        }
        a = b;
    }
    for (int i = used; i < n; ++i) out[i] = {-1,0};
    int changed = 0;
    for (int i = 0; i < n; ++i)
        changed += out[i].from < 0 ? in[i].id != 0 : out[i].from != i || out[i].count != in[i].count;
    return changed;
}
} // namespace sorting
