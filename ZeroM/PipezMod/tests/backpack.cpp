// Host tests for the production Backpack: every item is counted after every step.
// The menu below follows the game's order of events, including quick moves that
// change the target before they clear the source.
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace {
enum { BUCKET = 1, SWORD = 2, DISK = 3, SHULKER = 4, STONE = 5, BAG = 6, KINDS = 7 };
static int items[KINDS];
static int itemIdOf(void *p) { static const int ids[] = {0,325,276,1020,230,1,1016}; return ids[static_cast<int *>(p) - items]; }
static int diskTier(void *p) { return p == &items[DISK] ? 0 : -1; }

struct Stack;
struct Tag { bool list = false; std::vector<std::pair<int,Stack *>> saved; };
struct Stack { void *item; Tag *tag; int count, uses, serial; };
static int live;
struct SharedPtr { void *ptr, *ctrl; uint32_t pad[2]; };
static const unsigned II_ITEM = offsetof(Stack,item), II_TAG = offsetof(Stack,tag);
static void freeTag(Tag *t) { if (!t) return; for (auto &s : t->saved) { freeTag(s.second->tag); delete s.second; --live; } delete t; }
static Tag *copyTag(const Tag *t);
static Stack *raw(int kind, int n, int serial = 0) { ++live; return new Stack{&items[kind],nullptr,n,0,serial}; }
static Stack *copyOf(const Stack *s) { ++live; auto *c = new Stack(*s); c->uses = 0; c->tag = copyTag(s->tag); return c; }
static Tag *copyTag(const Tag *t)
{
    if (!t) return nullptr;
    Tag *c = new Tag;
    c->list = t->list;
    for (auto &s : t->saved) c->saved.push_back({s.first,copyOf(s.second)});
    return c;
}
static SharedPtr ref(Stack *s) { if (s) ++s->uses; return {s,s,{}}; }
static int viewsAlive;
struct View;
static void dropView(View *);
static std::map<void *,int> viewUses;
static void release(SharedPtr &p)
{
    if (p.ptr && viewUses.count(p.ptr)) {
        if (!--viewUses[p.ptr]) dropView(static_cast<View *>(p.ptr));
    } else if (Stack *s = static_cast<Stack *>(p.ptr)) {
        assert(s->uses > 0);
        if (!--s->uses) { freeTag(s->tag); delete s; --live; }
    }
    p = {};
}
static bool isEmptyStack(const SharedPtr &p) { return !p.ptr || static_cast<Stack *>(p.ptr)->count <= 0; }
template<class T> static T &field(void *p, unsigned off) { return *reinterpret_cast<T *>(static_cast<char *>(p) + (off == 0x60C || off == 0xD4 || off == 0xFC ? off + 4 : off)); }
template<class F> static F vslot(void *o, int slot) { return reinterpret_cast<F>((*static_cast<void ***>(o))[slot]); }

// ---- containers ----
enum { C_GET_ITEM = 1, C_REMOVE_NO_UPDATE = 2, C_SET_CHANGED = 3, P_OPEN_CONTAINER = 4, P_CLOSE_CONTAINER = 5 };
struct Container { void **vt; void *pad[4]; std::vector<SharedPtr> list; };
struct View : Container {};
static_assert(offsetof(Container,list) == 0x28, "same place as SimpleContainer's list");
static void getItem(SharedPtr *out, void *c, unsigned i) { *out = ref(static_cast<Stack *>(static_cast<Container *>(c)->list.at(i).ptr)); }
static void removeNoUpdate(SharedPtr *out, void *c, unsigned i) { auto &s = static_cast<Container *>(c)->list.at(i); *out = s; s = {}; }
static int containerSize(void *c) { return int(static_cast<Container *>(c)->list.size()); }
static void changed(void *c);
static void *containerVt[] = {nullptr,(void *)getItem,(void *)removeNoUpdate,(void *)changed};
static void setItem(Container *c, int i, SharedPtr s) { SharedPtr old = c->list.at(i); c->list[i] = s; release(old); changed(c); }
static void dropView(View *v) { for (auto &s : v->list) release(s); viewUses.erase(v); delete v; --viewsAlive; }
static void *makeViewContainer(const char16_t *title, int size, void **ctrl)
{
    assert(title[0] && size == 27);
    View *v = new View;
    v->vt = containerVt;
    v->list.resize(size);
    *ctrl = v;
    viewUses[v] = 1;
    ++viewsAlive;
    return v;
}

// ---- menu ----
static const uint32_t GRID_SLOT_VT = 7;
struct Slot { void **vt; int index, pad; Container *container; };
static bool yes(void *, void *) { return true; }
static void *slotVt[22];
static void **nativeSlots() { return slotVt + 2; }
static union { char bytes[0x700]; double align; } player;
struct Menu { char bytes[0x100]; std::vector<Slot *> slots; };
static Menu *menu;
static Container inventory;
static SharedPtr carried;
static std::vector<SharedPtr> ground;
static std::vector<std::string> chat;
static int resyncs;
static bool nativeSlotsMatch = true, openRefused;
static void *openMenuOf(void *) { return menu; }
static void tell(void *p, const char *s) { assert(p == &player); chat.push_back(s); }
static void resyncView(void *p) { assert(p == &player); ++resyncs; }
static void stackName(char16_t *out, int, int, void *) { out[0] = u'B'; out[1] = 0; }

// ---- game functions ----
typedef void (*Task)(void *);
struct Loader { std::vector<Task> queue; void *Server = &player; int runOnServerTick(Task t, void *) { queue.push_back(t); return 0; } } loader, *zm = &loader;
static void *gameText(uint32_t a) { return a == GRID_SLOT_VT ? (void *)nativeSlots() : nullptr; }
static std::vector<std::unique_ptr<char[]>> pool;
static void *gameNew(size_t n) { if (n == 0x30) return new Tag; pool.emplace_back(new char[n]); return pool.back().get(); }
static const uint32_t FN_COMPOUND_CTOR = 1, FN_II_SET_TAG = 2, FN_TAG_GET = 3;
struct GameWString { const char16_t *s; };
struct GameString { GameWString s; explicit GameString(const char16_t *k) : s{k} {} };
static void *construct(void *t) { return t; }
static void setTag(void *s, void *t) { static_cast<Stack *>(s)->tag = static_cast<Tag *>(t); }
static void saveItems(void *tag, void *list, bool always)
{
    assert(always);
    Tag *t = static_cast<Tag *>(tag);
    auto old = t->saved;
    t->saved.clear();
    t->list = true;
    auto &v = *static_cast<std::vector<SharedPtr> *>(list);
    for (int i = 0; i < (int)v.size(); ++i) if (!isEmptyStack(v[i])) t->saved.push_back({i,copyOf(static_cast<Stack *>(v[i].ptr))});
    for (auto &s : old) { freeTag(s.second->tag); delete s.second; --live; }
}
static void loadItems(void *tag, void *list)
{
    auto &v = *static_cast<std::vector<SharedPtr> *>(list);
    for (auto &s : static_cast<Tag *>(tag)->saved) { release(v.at(s.first)); v[s.first] = ref(copyOf(s.second)); }
}
static int tagType(void *t, GameWString *) { return static_cast<Tag *>(t)->list ? 9 : 99; }
static void *listView[4], *listCells[64];
static void *tagGet(void *t, GameWString *) { listView[2] = listCells; listView[3] = listCells + static_cast<Tag *>(t)->saved.size(); return listView; }
static void inventoryReturn(void *inv, void *, SharedPtr *it)
{
    auto *c = static_cast<Container *>(inv);
    for (int i = 0; i < 36; ++i) if (isEmptyStack(c->list[i])) { SharedPtr copy = ref(static_cast<Stack *>(it->ptr)); release(c->list[i]); c->list[i] = copy; return; }
    ground.push_back(ref(static_cast<Stack *>(it->ptr)));
}
template<class F> static F gameFn(uint32_t a)
{
    void *f = a == FN_COMPOUND_CTOR ? (void *)construct : a == FN_II_SET_TAG ? (void *)setTag : a == FN_TAG_GET ? (void *)tagGet :
              a == 0x81129E24 ? (void *)saveItems : a == 0x8112A222 ? (void *)loadItems : a == 0x8110280E ? (void *)tagType :
              a == 0x8121B7E4 ? (void *)inventoryReturn : nullptr;
    assert(f);
    return reinterpret_cast<F>(f);
}
#define sceClibMemcpy memcpy
static void logLine(const char *, ...) {}
#define LOG(...) logLine(__VA_ARGS__)
#include "../src/returns.inc"
#include "../src/backpack.inc"

static void changed(void *c) { if (c == bag.container && bag.open && !bag.busy) bagChanged(); }
static void destroyMenu()
{
    if (!menu) return;
    Container *view = menu->slots[0]->container;
    for (Slot *s : menu->slots) delete s;
    delete menu;
    menu = nullptr;
    SharedPtr v = {view,view,{}};
    release(v);
}
static void closeMenu()
{
    if (!menu) return;
    if (!isEmptyStack(carried)) { ground.push_back(carried); carried = {}; }   // the game drops the cursor stack
    if (menu->slots[0]->container == bag.container && bag.open) bagClosed();
    destroyMenu();
}
static bool openContainer(void *, SharedPtr *view)
{
    if (openRefused) return false;
    Container *c = static_cast<Container *>(view->ptr);
    ++viewUses[c];
    menu = new Menu;
    memset(menu->bytes,0,sizeof menu->bytes);
    for (int i = 0; i < 27; ++i) menu->slots.push_back(new Slot{nativeSlots(),i,0,c});
    for (int i = 9; i < 36; ++i) menu->slots.push_back(new Slot{nativeSlots(),i,0,&inventory});
    for (int i = 0; i < 9; ++i) menu->slots.push_back(new Slot{nativeSlots(),i,0,&inventory});
    if (!nativeSlotsMatch) menu->slots[5]->vt = slotVt;
    field<void *>(menu,0x18) = menu->slots.data();
    field<void *>(menu,0x18+sizeof(void *)) = menu->slots.data() + menu->slots.size();
    field<void *>(menu,0xD4) = c;
    return true;
}
static void closeContainer(void *) { closeMenu(); }
static void tick() { auto q = zm->queue; zm->queue.clear(); for (Task t : q) t(nullptr); }

// ---- clicks, in the game's order ----
static bool mayPlace(Slot *s, SharedPtr &it) { return reinterpret_cast<bool (*)(void *, SharedPtr *)>(s->vt[6])(s,&it); }
static bool mayPickup(Slot *s) { return reinterpret_cast<bool (*)(void *, void *)>(s->vt[16])(s,&player); }
static bool valid() { if (!menu) return false; if (bagStillValid()) return true; closeMenu(); return false; }
static int maxStack(Stack *s) { return s->item == &items[STONE] ? 64 : s->item == &items[BUCKET] ? 16 : 1; }
static bool same(Stack *a, Stack *b) { return a->item == b->item && a->serial == b->serial && !a->tag && !b->tag; }
static void click(int n)
{
    if (!valid()) return;
    Slot *s = menu->slots[n];
    auto &cell = s->container->list[s->index];
    if (isEmptyStack(carried)) {
        if (isEmptyStack(cell) || !mayPickup(s)) return;
        carried = cell; cell = {}; changed(s->container);
    } else if (mayPlace(s,carried)) {
        if (isEmptyStack(cell)) { setItem(s->container,s->index,carried); carried = {}; }
        else if (mayPickup(s)) { SharedPtr old = cell; cell = carried; carried = old; changed(s->container); }
    }
}
static void quickMove(int n, bool bypass = false)
{
    if (!valid()) return;
    Slot *s = menu->slots[n];
    auto &cell = s->container->list[s->index];
    if (isEmptyStack(cell) || (!bypass && !mayPickup(s))) return;
    Stack *from = static_cast<Stack *>(cell.ptr);
    int lo = n < 27 ? 27 : 0, hi = n < 27 ? 63 : 27;
    for (int i = lo; i < hi && from->count; ++i) {
        Slot *d = menu->slots[i];
        Stack *to = static_cast<Stack *>(d->container->list[d->index].ptr);
        if (!to || !same(to,from) || to->count >= maxStack(to)) continue;
        int k = std::min(from->count,maxStack(to) - to->count);
        from->count -= k; to->count += k; changed(d->container);
    }
    for (int i = lo; i < hi && from->count; ++i) {
        Slot *d = menu->slots[i];
        if (!isEmptyStack(d->container->list[d->index]) || (!bypass && !mayPlace(d,cell))) continue;
        Stack *c = copyOf(from);
        from->count = 0;                                   // before the target is written, like 0x8101B2F4
        setItem(d->container,d->index,ref(c));
    }
    if (!from->count) { release(cell); cell = {}; }        // clears whatever is there now
    changed(s->container);
}

// ---- counting ----
using Count = std::map<std::pair<long,int>,int>;
static void add(Count &n, const Stack *s)
{
    if (!s || s->count <= 0) return;
    n[{static_cast<int *>(s->item) - items,s->serial}] += s->count;
    if (s->tag) for (auto &i : s->tag->saved) add(n,i.second);
}
static Count everything()
{
    Count n;
    for (auto &s : inventory.list) add(n,static_cast<Stack *>(s.ptr));
    for (auto &s : ground) add(n,static_cast<Stack *>(s.ptr));
    for (int i = 0; i < nHeldReturns; ++i) add(n,static_cast<Stack *>(heldReturns[i].it.ptr));
    add(n,static_cast<Stack *>(carried.ptr));
    return n;
}
// The screen and the item must agree after every step.
static void agree()
{
    if (!bag.open || !bagHeld()) return;
    Count shown, saved;
    for (auto &s : static_cast<Container *>(bag.container)->list) add(shown,static_cast<Stack *>(s.ptr));
    if (Tag *t = static_cast<Stack *>(bag.stack.ptr)->tag) for (auto &s : t->saved) add(saved,s.second);
    assert(shown == saved);
}
static void give(int slot, Stack *s) { setItem(&inventory,slot,ref(s)); }
static Stack *at(int slot) { return static_cast<Stack *>(inventory.list[slot].ptr); }
static void use(int slot) { bagOpen(&player,at(slot)); }
static void clear()
{
    closeMenu();
    bagDrop();
    flushReturns(&player);
    zm->queue.clear();
    returnTaskQueued = false;
    release(carried);
    for (auto &s : inventory.list) release(s);
    for (auto &s : ground) release(s);
    ground.clear(); chat.clear();
    resyncs = 0;
    assert(!live && !viewsAlive);
}
static int menuSlot(int inv) { return 27 + (inv < 9 ? 27 + inv : inv - 9); }

static void basics()
{
    give(3,raw(BAG,1));
    assert(bagUsed(at(3)) == 0);
    give(9,raw(SWORD,1,77)); give(10,raw(STONE,64)); give(11,raw(DISK,1)); give(12,raw(SHULKER,1)); give(13,raw(BAG,1,5));
    auto before = everything();
    use(3);
    assert(menu && bag.open && bag.slot == 3);
    quickMove(menuSlot(9)); quickMove(menuSlot(10));
    assert(!at(9) && !at(10) && bagUsed(at(3)) == 2);
    for (int i : {11,12,13}) { quickMove(menuSlot(i)); assert(at(i) && at(i)->count == 1); }
    assert(chat.size() == 1 && bagUsed(at(3)) == 2);
    tick(); assert(resyncs == 1);
    for (int i : {11,12,13}) { click(menuSlot(i)); click(20); assert(!isEmptyStack(carried)); click(menuSlot(i)); }
    // The bag itself does not move, by click, by quick move or by dropping something on it.
    click(menuSlot(3)); assert(isEmptyStack(carried));
    quickMove(menuSlot(3)); assert(at(3) == bag.stack.ptr);
    click(0); assert(!isEmptyStack(carried)); click(menuSlot(3)); assert(at(3) == bag.stack.ptr && !isEmptyStack(carried)); click(0);
    agree();
    assert(everything() == before);
    closeMenu();
    assert(!bag.container && !viewsAlive && everything() == before);
    use(3);   // again: the sword still is the same sword
    assert(static_cast<Stack *>(static_cast<Container *>(bag.container)->list[0].ptr)->serial == 77);
    assert(bagSortable(bag.container) && !bagSortable(&inventory));
    quickMove(0); closeMenu(); use(3); quickMove(1);
    assert(bagUsed(at(3)) == 0 && everything() == before);
    clear();
    puts("PASS  open, store, refuse bags, shulker boxes and disks, locked slot, close and reopen");
}
static void refusals()
{
    give(0,raw(BAG,1));
    openRefused = true; use(0); assert(!bag.container && !viewsAlive); openRefused = false;
    nativeSlotsMatch = false; use(0); assert(!bag.container && !menu && !viewsAlive); nativeSlotsMatch = true;
    Stack stray = {&items[BAG],nullptr,1,1,0};
    bagOpen(&player,&stray); assert(!bag.container);
    // Off hand: no slot in the menu, still fine.
    give(40,raw(BAG,1,9)); give(9,raw(STONE,5));
    use(40); assert(bag.open && bag.slot == 40); quickMove(menuSlot(9)); agree(); closeMenu();
    assert(bagUsed(at(40)) == 1 && bagUsed(at(0)) == 0);
    clear();
    puts("PASS  a refused or unguarded screen closes again, stray items do nothing, off hand works");
}
static void bypassed()
{
    // A move that ignores mayPlace and mayPickup, even of the open bag itself.
    for (int kind : {int(BAG),int(DISK),int(SHULKER)}) {
        give(2,raw(BAG,1)); give(9,raw(STONE,30)); give(10,raw(kind,1,3));
        auto before = everything();
        use(2); quickMove(menuSlot(9)); quickMove(menuSlot(10),true); agree();
        assert(!at(10) && nHeldReturns == 1 && everything() == before);
        tick(); assert(!nHeldReturns && everything() == before);
        quickMove(menuSlot(2),true);
        tick(); assert(everything() == before);
        click(0); assert(!menu && everything() == before);   // it is another instance now: closed
        clear();
    }
    puts("PASS  forced moves of refused items and of the open bag lose and double nothing");
}
static void sorted()
{
    auto &v = static_cast<Container *>(bag.container)->list;   // one write per slot, as Extras does it
    std::vector<SharedPtr> held;
    for (auto &s : v) held.push_back(ref(static_cast<Stack *>(s.ptr)));
    for (int i = 0; i < 27; ++i) setItem(static_cast<Container *>(bag.container),i,ref(static_cast<Stack *>(held[26-i].ptr)));
    changed(bag.container);
    for (auto &s : held) release(s);
}
static void randomPlay()
{
    std::mt19937 r(1016);
    int opened = 0, deaths = 0, steps = 0, forced = 0;
    for (int game = 0; game < 400; ++game) {
        for (int i = 0; i < 41; ++i) {
            if (i >= 36 && i < 40) continue;
            int k = r() % 9;
            if (k == 0) give(i,raw(BAG,1,i));
            else if (k < 6) { static const int kinds[] = {BUCKET,SWORD,DISK,SHULKER,STONE}; int q = kinds[k-1];
                give(i,raw(q,q == STONE ? 1 + r() % 64 : q == BUCKET ? 1 + r() % 16 : 1,q == SWORD ? 100 + i : 0)); }
        }
        give(r() % 9,raw(BAG,1,99));
        auto before = everything();
        for (int step = 0; step < 250; ++step, ++steps) {
            int what = r() % 40;
            if (!menu) {
                int i = r() % 41;
                if (at(i) && at(i)->item == &items[BAG]) { use(i); ++opened; assert(bag.open); }
            } else if (what < 16) click(r() % 63);
            else if (what < 32) quickMove(r() % 63);
            else if (what == 32) { quickMove(r() % 63,true); ++forced; }
            else if (what == 33 && bagSortable(bag.container)) sorted();
            else if (what == 34) closeMenu();
            else if (what == 35) {   // death: everything on the ground, then the menu notices
                for (int i = 0; i < 41; ++i) if (inventory.list[i].ptr) { ground.push_back(inventory.list[i]); inventory.list[i] = {}; }
                valid(); ++deaths;
                assert(!menu && everything() == before);
                for (int i = 0; i < 41 && !ground.empty(); ++i) {
                    if (inventory.list[i].ptr) continue;   // something came back meanwhile
                    inventory.list[i] = ground.back(); ground.pop_back();
                }
            } else tick();
            agree();
            assert(everything() == before);
        }
        clear();
    }
    printf("PASS  %d random steps, %d openings, %d deaths and %d forced moves, every item counted each time\n",steps,opened,deaths,forced);
}
} // namespace

int main()
{
    for (auto &p : slotVt) p = (void *)yes;
    for (auto &p : listCells) p = listCells;
    inventory.vt = containerVt;
    inventory.list.resize(41);
    static void *playerVt[8];
    playerVt[P_OPEN_CONTAINER] = (void *)openContainer;
    playerVt[P_CLOSE_CONTAINER] = (void *)closeContainer;
    field<void *>(&player,0) = playerVt;
    field<void *>(&player,0x60C) = &inventory;
    backpackItem = &items[BAG];
    basics(); refusals(); bypassed(); randomPlay();
}
