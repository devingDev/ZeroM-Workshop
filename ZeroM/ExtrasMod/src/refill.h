#pragma once
// When the held stack is used up, which stack from the bag takes its place.
// No game calls here. A tool counts as the same item whatever its wear.
namespace refill {
enum { HOTBAR = 9, BAG_END = 36 };

struct Item {
    int id, aux, count;
    bool tool, plain;               // plain: no extra data such as enchantments
};
inline bool some(const Item &i) { return i.id > 0 && i.count > 0; }
inline bool same(const Item &a, const Item &b)
{
    return a.id == b.id && a.tool == b.tool && (a.tool || (a.aux == b.aux && a.plain == b.plain));
}

struct Held {                       // what one tick saw
    const void *player;
    int slot, total;                // total: this item in the hand, bag, armour, off hand and on the cursor
    Item item;
    bool free;                      // alive, and no chest or machine open
};

// Used up, not put away: the hand is empty and its items are nowhere else.
inline bool usedUp(const Held &before, const void *player, bool free, bool dropped, const Item &now, int totalNow)
{
    return before.player == player && before.free && free && !dropped && some(before.item) && !some(now) &&
           totalNow <= before.total - before.item.count;
}
// The smallest matching stack goes first, so the bag gets emptier. -1 when there is none.
inline int choose(const Item *slots, const Item &want)
{
    int best = -1;
    for (int i = HOTBAR; i < BAG_END; ++i)
        if (some(slots[i]) && same(slots[i],want) && (best < 0 || slots[i].count < slots[best].count)) best = i;
    return best;
}
} // namespace refill
