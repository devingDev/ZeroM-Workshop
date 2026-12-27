// What failed storage work has already seen, so the next failure in the same half second costs nothing.
// A search that found nothing has read every slot and disk of its network. It leaves behind which kinds are
// there and which items still have a stack with room. Only a "no" is ever taken from here, and only for
// automation: machines, importers and exporters. The Grid, Quick Craft and the wand always look for real.
// Our own inserts and extracts update it. Anything else (a hopper, a hand in a chest) shows after VIEW_TICKS.
struct StockView {
    static const uint32_t VIEW_TICKS = 10;
    void *level;
    BlockPos ctrl;
    uint32_t change, world, kindTick, roomTick;
    bool kinds, room;
    uint32_t present[64], partial[32];

    static unsigned mix(uintptr_t v, int aux)
    {
        uint32_t h = (uint32_t)(v >> 2) * 2654435761u ^ (uint32_t)aux * 40503u;
        return h ^ (h >> 15);
    }
    template<int N> static void put(uint32_t (&set)[N], unsigned h) { h %= N * 32; set[h >> 5] |= 1u << (h & 31); }
    template<int N> static bool has(const uint32_t (&set)[N], unsigned h) { h %= N * 32; return set[h >> 5] >> (h & 31) & 1; }
};
static StockView views[3], learning;   // learning: collected by the search that is running
static unsigned nextView;

static StockView *stockView(void *level, uint32_t &now)
{
    if (!level || !snet.controllers || !networkTime(level,now)) return nullptr;
    for (auto &v : views)
        if (v.level == level && v.ctrl.x == snet.ctrl.x && v.ctrl.y == snet.ctrl.y && v.ctrl.z == snet.ctrl.z) {
            const bool same = v.change == layoutChanges && v.world == observedWorld;
            v.kinds &= same && now - v.kindTick < StockView::VIEW_TICKS;
            v.room &= same && now - v.roomTick < StockView::VIEW_TICKS;
            return &v;
        }
    return nullptr;
}
static StockView *stockViewNew(void *level, uint32_t &now)
{
    StockView *v = stockView(level,now);
    if (!v && level && snet.controllers && networkTime(level,now)) {
        v = &views[nextView++ % 3];
        *v = {};
        v->level = level;
        v->ctrl = snet.ctrl;
    }
    if (v) {
        if (v->change != layoutChanges || v->world != observedWorld) v->kinds = v->room = false;
        v->change = layoutChanges;
        v->world = observedWorld;
    }
    return v;
}
static void learnKind(uintptr_t item, int aux) { StockView::put(learning.present,StockView::mix(item,aux)); }
static void learnedKinds(void *level)
{
    uint32_t now;
    if (StockView *v = stockViewNew(level,now)) {
        sceClibMemcpy(v->present,learning.present,sizeof v->present);
        v->kinds = true;
        v->kindTick = now;
    }
}
static void learnedRoom(void *level)
{
    uint32_t now;
    if (StockView *v = stockViewNew(level,now)) {
        sceClibMemcpy(v->partial,learning.partial,sizeof v->partial);
        v->room = true;
        v->roomTick = now;
    }
}
// The selected network certainly has none of this kind.
static bool knownMissing(void *level, void *item, int aux)
{
    uint32_t now;
    const StockView *v = stockView(level,now);
    return v && v->kinds && !StockView::has(v->present,StockView::mix((uintptr_t)item,aux)) &&
           !(nDisks && StockView::has(v->present,StockView::mix((uintptr_t)itemIdOf(item) << 2,aux)));
}
// No free slot, no disk space and no unfinished stack of this item.
static bool knownFull(void *level, void *item)
{
    uint32_t now;
    const StockView *v = stockView(level,now);
    return v && v->room && !StockView::has(v->partial,StockView::mix((uintptr_t)item,0));
}
static void stockAdded(void *level, void *item, int aux)
{
    uint32_t now;
    if (StockView *v = stockView(level,now)) StockView::put(v->present,StockView::mix((uintptr_t)item,aux));
}
static void stockTaken(void *level)
{
    uint32_t now;
    if (StockView *v = stockView(level,now)) v->room = false;
}

// One look through a container: does it hold this kind, and could the native insert accept one more? That needs
// an empty slot or an unfinished stack of the item. Aux, tags and sides are left to the native rules.
enum { STORE_HAS = 1, STORE_ROOM = 2 };
static int readStore(void *container, void *item, int aux, int maxStack, bool &open)
{
    const int size = (int)vslot<unsigned (*)(void *)>(container, C_GET_SIZE)(container);
    int found = 0;
    for (int i = 0; i < size && found != (STORE_HAS | STORE_ROOM); i++) {
        SharedPtr it = {nullptr, nullptr, {0, 0}};
        vslot<void (*)(SharedPtr *, void *, unsigned)>(container, C_GET_ITEM)(&it, container, (unsigned)i);
        if (isEmptyStack(it)) {
            found |= STORE_ROOM;
            open = true;
        } else {
            void *here = field<void *>(it.ptr, II_ITEM);
            const int count = field<int>(it.ptr, II_COUNT);
            if (here == item) {
                if (count < maxStack) {     // maybe another aux: refused now, welcome for that one later
                    found |= STORE_ROOM;
                    StockView::put(learning.partial,StockView::mix((uintptr_t)here,0));
                }
                if (!field<void *>(it.ptr, II_TAG) && auxOfStack(it.ptr) == aux) found |= STORE_HAS;
            } else if (count < 64) {     // its own limit may be lower, that only costs a real attempt
                StockView::put(learning.partial,StockView::mix((uintptr_t)here,0));
            }
        }
        release(it);
    }
    if (found == (STORE_HAS | STORE_ROOM)) open = true;     // stopped early, so not everything was seen
    return found;
}
