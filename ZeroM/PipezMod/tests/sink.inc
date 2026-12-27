// Run the actual Sink interaction with a fake player inventory. The hand
// and bag share stack objects, including after a slot is replaced.
namespace sink_test {
enum Fault { OK, ALLOC_FAIL, REJECT, BAD_RESULT, STALE_HAND, SWITCH_HAND, NO_WATER_ITEM };
struct Entry { void *type, *tag; int count, aux; };
struct SharedPtr { void *ptr, *ctrl; };
enum {
    II_ITEM = offsetof(Entry, type), II_TAG = offsetof(Entry, tag), II_COUNT = offsetof(Entry, count),
    LEVEL_IS_CLIENT = 0x170, P_GET_ITEM_IN_HAND = 329
};
static struct Bag {
    int selected, size, writes, changes, refs, lessons;
    Entry *slots[41], held, filler, result[36];
    Fault fault;
} bag;
static bool client;
static void *player;
static const char *message;
static int ids[1200];
static void *itemById(int id)
{
    assert(id > 0 && id < 1200);
    if (bag.fault == NO_WATER_ITEM && id == 326) return nullptr;
    return ids + id;
}
template<class T> static T &field(void *p, unsigned off)
{
    if (p == &player) { assert(off == 0x60C); off = 0; }
    if (p == &client) { assert(off == LEVEL_IS_CLIENT); off = 0; }
    if (p == &bag) { assert(off == 0x80); off = offsetof(Bag, selected); }
    return *reinterpret_cast<T *>(static_cast<char *>(p) + off);
}
static void *levelOfPlayer(void *) { return &client; }
static void tell(void *p, const char *s) { assert(p == &player && !client); message = s; }
static void storageLesson(void *level, int event)
{
    assert(level == &client && !client && event == 7);
    ++bag.lessons;
}
static int auxOfStack(void *p) { return static_cast<Entry *>(p)->aux; }
static bool isEmptyStack(const SharedPtr &p) { return !p.ptr || !static_cast<Entry *>(p.ptr)->count; }
static void release(SharedPtr &ref) { assert(bag.refs > 0); --bag.refs; ref = {}; }
static void inHand(SharedPtr *out, void *, int hand)
{
    assert(hand == 0);
    ++bag.refs;
    Entry *active = (unsigned)bag.selected < 9 ? bag.slots[bag.selected] : &bag.held;
    *out = {active, active};
}
static void getItem(SharedPtr *out, void *, unsigned i)
{
    assert(i < 36);
    ++bag.refs;
    *out = {bag.slots[i], bag.fault == STALE_HAND ? nullptr : bag.slots[i]};
}
static void restore(void *, unsigned i, SharedPtr *old)
{
    assert(!client && i < 9 && old->ptr == &bag.held && bag.refs == 1);
    bag.slots[i] = static_cast<Entry *>(old->ptr);
}
static int size(void *) { return bag.size; }
static void changed(void *) { assert(!client); ++bag.changes; }
template<class F> static F vslot(void *, int);
template<> decltype(&size) vslot(void *p, int s) { assert(p == &bag && s == C_GET_SIZE); return size; }
template<> decltype(&changed) vslot(void *p, int s) { assert(p == &bag && s == C_SET_CHANGED); return changed; }
template<> decltype(&restore) vslot(void *p, int s) { assert(p == &bag && s == C_SET_ITEM); return restore; }
template<> decltype(&inHand) vslot(void *p, int s) { assert(p == &player && s == P_GET_ITEM_IN_HAND); return inHand; }
template<> decltype(&getItem) vslot(void *p, int s) { assert(p == &bag && s == C_GET_ITEM); return getItem; }
static bool readSlot(void *p, int i, void *&item, int &aux, int &count)
{
    assert(p == &bag && i >= 0 && i < 36);
    Entry *e = bag.slots[i];
    item = e ? e->type : nullptr;
    aux = e ? e->aux : 0;
    count = e ? e->count : 0;
    return e && e->tag;
}
static bool setSlot(void *p, int i, void *item, int aux, int count)
{
    assert(!client && p == &bag && i >= 0 && i < 36);
    assert(item == ids + 326 && !aux && count == 1);
    assert(!bag.slots[i] || (i == bag.selected && bag.held.count == 1));
    ++bag.writes;
    if (bag.fault == ALLOC_FAIL) return false;
    if (bag.fault != REJECT) {
        bag.result[i] = {item, nullptr, count, bag.fault == BAD_RESULT ? 1 : aux};
        bag.slots[i] = &bag.result[i];
    }
    if (bag.fault == SWITCH_HAND) bag.selected = (bag.selected + 1) % 9;
    return true;
}
static void clearSlot(void *p, int i)
{
    assert(!client && p == &bag && i >= 0 && i < 36 && bag.slots[i] != &bag.held);
    bag.slots[i] = nullptr;
}
#include "../src/sink.inc"

static void reset(int slot, int n, int free)
{
    assert(bag.refs == 0);
    client = false;
    player = &bag;
    message = nullptr;
    bag = {};
    bag.selected = slot;
    bag.size = 41;
    bag.held = {ids + 325, nullptr, n, 0};
    bag.filler = {ids + 1, &bag, 64, 0};
    for (int i = 0; i < 36; ++i) bag.slots[i] = i == free ? nullptr : &bag.filler;
    bag.slots[slot] = &bag.held;
}
static void run()
{
    int checks = 0;
    for (int slot = 0; slot < 9; ++slot)
        for (int n = 1; n <= 16; ++n)
            for (int free = -1; free < 36; ++free) {
                if (free == slot) continue;
                reset(slot, n, free);
                assert(useSink(&client, &player, 0));
                bool ok = n == 1 || free >= 0;
                assert(bag.refs == 0 && bag.lessons == 1 && bag.changes == int(ok));
                assert(bag.writes == int(ok) && (message == nullptr) == ok);
                assert(bag.held.count == n - int(ok && n > 1));
                int dest = n == 1 ? slot : free;
                for (int i = 0; i < 41; ++i) {
                    Entry *expected = i == dest ? &bag.result[i] : i == slot ? &bag.held :
                                      i == free || i >= 36 ? nullptr : &bag.filler;
                    assert(bag.slots[i] == expected);
                }
                ++checks;
            }
    // A held Use button can repeat. The sixteenth refill replaces the last
    // empty bucket, and the next press must leave all sixteen results alone.
    reset(0, 16, -1);
    for (int i = 1; i < 16; ++i) bag.slots[i] = nullptr;
    for (int i = 0; i < 17; ++i) assert(useSink(&client, &player, 0));
    assert(!bag.refs && bag.changes == 16 && bag.writes == 16);
    for (int i = 0; i < 16; ++i)
        assert(bag.slots[i] == &bag.result[i] && bag.slots[i]->type == ids + 326 && bag.slots[i]->count == 1);
    for (int n : {1, 16}) {
        for (Fault f : {ALLOC_FAIL, REJECT, BAD_RESULT, STALE_HAND, SWITCH_HAND, NO_WATER_ITEM}) {
            if (n == 1 && f == SWITCH_HAND) continue;
            reset(3, n, 35);
            bag.fault = f;
            assert(useSink(&client, &player, 0) && message && !bag.refs);
            assert(bag.changes == int(f == REJECT || f == BAD_RESULT || f == SWITCH_HAND));
            assert(bag.slots[3] == &bag.held && bag.held.count == n && !bag.slots[35]);
        }
        reset(3, n, 35);
        client = true;
        assert(useSink(&client, &player, 0) && !message && !bag.lessons && !bag.writes && !bag.refs);
        assert(bag.held.count == n && bag.slots[3] == &bag.held && !bag.slots[35]);
    }
    for (int id : {0, 340, 1140, 326, 1, 20, ZM_BLOCK_PIPEZ, 327}) {
        reset(3, 1, 35);
        bag.held.type = id ? ids + id : nullptr;
        bool help = !id || id == 340 || id == 1140 || id == 326;
        assert(useSink(&client, &player, 0) == help && bool(message) == help);
        assert(!bag.writes && !bag.changes && !bag.refs);
    }
    for (int n = 0; n < 6; ++n) {
        reset(3, 3, 35);
        if (n == 0) bag.held.tag = &bag;
        if (n == 1) bag.held.aux = 1;
        if (n == 2) bag.held.count = 17;
        if (n == 3) bag.selected = -1;
        if (n == 4) bag.selected = 9;
        if (n == 5) bag.size = 35;
        assert(useSink(&client, &player, 0) && message && !bag.writes && !bag.changes && !bag.refs);
    }
    reset(0, 2, 1);
    assert(!useSink(&client, &player, 1) && !bag.writes && !bag.refs);
    printf("PASS  Sink bucket refills in %d inventory layouts, rollback, client safety and block placement\n", checks);
}
} // namespace sink_test
