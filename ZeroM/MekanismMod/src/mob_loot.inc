// ---- rolling a mob's own drop list without a mob (EU 1.84) ----
// Same steps as Mob::dropAllDeathLoot 812DD9D4: the server level's LootTables, the
// table for the mob, a context, one roll. The entity in the context stays empty. The
// player is the one who counts as the killer; without one, player-only drops are missing.
namespace mobLoot {
static const uint32_t LEVEL_TABLES = 0x10C;
static const uint32_t FN_TABLE = 0x81264D0C;         // LootTable *(LootTables *, ResourceLocation *)
static const uint32_t FN_CONTEXT = 0x819EC738;       // (context *, builder *)
static const uint32_t FN_ROLL = 0x81263C2C;          // vector<shared_ptr<ItemInstance>> *(LootTable *, Random *, context *)
static const uint32_t FN_RANDOM = 0x81387A4C;        // Random(), seeded from the clock
static const uint32_t FN_DELETE = 0x81B06A84;        // operator delete, an import stub in ARM code

struct Shared { void *ptr, *ctrl, *extra; };
struct Vector { void *proxy; Shared *first, *last, *end; };
struct Builder { void *level; float luck; void *entity, *entityCtrl, *player, *playerCtrl, *source; };
static_assert(sizeof(Builder) == 0x1C && sizeof(Shared) == 12, "native loot layout");

static void gameDelete(void *p)
{
    if (p) gameFn<void (*)(void *)>(FN_DELETE,false)(p);
}
static void dropWeak(void *ctrl)
{
    if (!ctrl) return;
    if (__atomic_fetch_sub(&field<int>(ctrl,8),1,__ATOMIC_ACQ_REL) == 1) vslot<void (*)(void *)>(ctrl,1)(ctrl);
}

// Calls each(stack) for every rolled stack. Returns false when the list is missing.
template<class Each> static bool roll(void *level, uint32_t list, bool asPlayer, Each each, bool *byPlayer = nullptr)
{
    static uint64_t random[3];
    static bool seeded;
    void *tables = level ? field<void *>(level,LEVEL_TABLES) : nullptr;
    void *table = tables ? gameFn<void *(*)(void *, void *)>(FN_TABLE)(tables,gameData(list)) : nullptr;
    if (!table) return false;
    if (!seeded) {
        gameFn<void (*)(void *)>(FN_RANDOM)(random);
        seeded = true;
    }
    Builder build = {level,0.0f,nullptr,nullptr,nullptr,nullptr,nullptr};
    const auto &players = field<Vector>(level,0xB0);
    if (asPlayer && players.first && players.first != players.last) {
        build.player = players.first->ptr;       // the context takes its own weak reference
        build.playerCtrl = players.first->ctrl;
    }
    if (byPlayer) *byPlayer = build.player != nullptr;
    uint32_t context[16] = {};
    gameFn<void (*)(void *, void *)>(FN_CONTEXT)(context,&build);
    auto *items = gameFn<Vector *(*)(void *, void *, void *)>(FN_ROLL)(table,random,context);
    if (items) {
        for (Shared *s = items->first; s != items->last; ++s) {
            if (s->ptr) each(s->ptr);
            SharedPtr own = {s->ptr,s->ctrl,{0,0}};
            release(own);
        }
        gameDelete(items->first);
        gameDelete(items);
    }
    // The visited list at +0x24 is empty again, only its head is left.
    if (void **head = reinterpret_cast<void **>(context[9])) {
        for (void **n = static_cast<void **>(*head); n != head;) {
            void **next = static_cast<void **>(*n);
            gameDelete(n);
            n = next;
        }
        gameDelete(head);
    }
    dropWeak(reinterpret_cast<void *>(context[6]));
    dropWeak(reinterpret_cast<void *>(context[4]));
    return true;
}
} // namespace mobLoot
