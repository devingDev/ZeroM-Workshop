#pragma once
// Rules for the hand features: which food to eat, when a tool is nearly gone, how fast the view turns. No game calls here.
#include "../../common/include/hand_view.h"
namespace hands {
enum { FULL = 20, TORCH = 50 };

// ---- quick eat ----
struct Meal { int id, aux, hunger; float modifier; bool special; };     // hunger 0: not food
// Harmful, or wasted on hunger: raw chicken, rotten flesh, spider eye, poisonous potato, pufferfish. Golden apples and
// chorus fruit are marked special by the game itself.
inline bool wanted(const Meal &m)
{
    return m.hunger > 0 && !m.special && m.id != 365 && m.id != 367 && m.id != 375 && m.id != 394 && !(m.id == 349 && m.aux == 3);
}
// Fill as much as possible, but do not spend a steak on half a drumstick.
inline int worth(const Meal &m, int level)
{
    const int missing = FULL - level, gain = m.hunger < missing ? m.hunger : missing;
    return gain * 100 - (m.hunger - gain) * 30 + int(m.hunger * m.modifier * 10);
}
inline int bestMeal(const Meal *slots, int n, int level)                // -1 when there is none
{
    int best = -1;
    for (int i = 0; i < n; ++i)
        if (wanted(slots[i]) && (best < 0 || worth(slots[i],level) > worth(slots[best],level))) best = i;
    return best;
}

// ---- tool warning ----
// Worth a warning: iron and better, or anything enchanted. Tools and armour of the forge never break and the suit runs on power.
inline bool precious(int id, int limit, bool plain)
{
    return limit > 0 && (limit >= 160 || !plain) && !(id >= 1100 && id <= 1150) && !(id >= 1286 && id < 1400) && !(id >= 1440 && id < 1600);
}
enum { LAST_USES = 10 };
inline int band(int left, int limit) { return left <= LAST_USES ? 2 : left * 10 <= limit ? 1 : 0; }

struct Watched { int id, band; };
// True once when it gets low and once for the last uses. A tool that is taken out nearly broken counts as well.
inline bool warns(Watched &w, int id, int left, int limit, bool plain, bool taken)
{
    const int now = precious(id,limit,plain) ? band(left,limit) : 0;
    const bool same = w.id == id && !taken, say = same ? now > w.band : now == 2;
    w.id = id;
    w.band = now;
    return say;
}

// ---- steadier aim ----
inline float turnSpeed(bool drawing, bool onMob) { return drawing ? 0.5f : onMob ? 0.6f : 1.0f; }
} // namespace hands
