// Inventory access stays on the local server. The controller submits one
// card at a time, and the display only reads the resulting 64-bit reply.
#include "quick_craft.h"

namespace autocraft {
static void toggle(int card, void *level, const int *ctrl);
static void finished(int card);
}
namespace quickCraft {
static void request(int index, BenchAction action);
static void take(int item, int count);
static void give(int thing, int count);
static WorkshopBench bench = {.request = request, .status = workText, .take = take, .give = give};
static uint32_t command, serial;     // a ticket: card + 1 (14 bits), what to do, a number
enum : uint32_t { CRAFT = 1u << 14, LIST = 1u << 15 };
static void *owner;

static Stack describe(const Slot &s)
{
    if (!s.item) return {};
    int id = itemIdOf(s.item);
    // A missing registry entry is occupied. It is never an output slot.
    return {id > 0 ? id : -1,s.aux,s.count,s.tagged || id <= 0};
}

struct PlayerBag {
    void *inv;
    SharedPtr original[MAX_WRITES], replacement[MAX_WRITES];
    explicit PlayerBag(void *inventory) : inv(inventory), original{}, replacement{} {}
    ~PlayerBag()
    {
        for (auto &s : original) release(s);
        for (auto &s : replacement) release(s);
    }
    void snapshot(Stack *items) const
    {
        for (int i = 0; i < SLOTS; ++i) items[i] = describe(readSlot(inv,i));
    }
    bool stage(int i, int slot, Stack before, Stack after)
    {
        vslot<void (*)(SharedPtr *,void *,unsigned)>(inv,C_GET_ITEM)(&original[i],inv,slot);
        if (before.tagged || after.tagged || !(describe(stackView(original[i])) == before))
            return false;
        if (!after.id) return !after.count;
        void *item = itemById(after.id);
        if (!item || after.count < 1 || after.count > maxStackOf(item)) return false;
        replacement[i] = sharedStack(item,after.count,after.aux);
        return describe(stackView(replacement[i])) == after;
    }
    bool set(int slot, SharedPtr &value, Stack expected)
    {
        if (expected.id) {
            vslot<void (*)(void *,unsigned,SharedPtr *)>(inv,C_SET_ITEM)(inv,slot,&value);
        } else {
            // removeItemNoUpdate uses the inventory's native empty sentinel.
            SharedPtr old = {};
            vslot<void (*)(SharedPtr *,void *,unsigned)>(inv,C_REMOVE_NO_UPDATE)(&old,inv,slot);
            release(old);
        }
        return describe(readSlot(inv,slot)) == expected;
    }
    bool write(int i, int slot, Stack after) { return set(slot,replacement[i],after); }
    bool restore(int i, int slot, Stack before) { return set(slot,original[i],before); }
    void changed() { vslot<void (*)(void *)>(inv,C_SET_CHANGED)(inv); }
};

static int outputLimit(const WorkshopRecipe &card)
{
    const auto &result = recipeBook.items[card.output];
    void *item = itemById(result.id);
    return item && itemIdOf(item) == result.id ? maxStackOf(item) : 0;
}

static bool inCreative()
{
    auto *player = static_cast<ServerPlayer *>(zm->Server);
    const bool free = player && player->isCreative();
    __atomic_store_n(&bench.creative,uint32_t(free),__ATOMIC_RELEASE);
    return free;
}

// The bag of the one local player, or nothing while crafting has to wait.
static void *bagOf(Level *&level, int &x, int &y, int &z)
{
    auto *player = static_cast<ServerPlayer *>(zm->Server);
    level = static_cast<Level *>(playerLevel(x,y,z));
    if (!player || !zm->Player || !level || isClient(level) || !persistence::ready ||
        level->players().size() != 1 || level->players()[0] != player ||
        !player->isAlive() || player->isSpectator() || player->isSleeping()) return nullptr;
    void *inv = field<void *>(player,0x60C);
    return inv && vslot<int (*)(void *)>(inv,C_GET_SIZE)(inv) >= SLOTS ? inv : nullptr;
}

static BenchWord process(int index, BenchAction action)
{
    int x,y,z;
    Level *level;
    void *inv = bagOf(level,x,y,z);
    if (!inv) return benchResult(index,BENCH_GAME);
    const bool free = inCreative();
    PlayerBag bag(inv);
    Stack before[SLOTS];
    Plan p;
    bag.snapshot(before);
    // The local server owns this scratch space. A request takes one fresh
    // quote, shared by every row in the list. No game pointers are retained.
    static Stock quote;
    int controller[3];
    const PipezStorageApi *api = storage();
    RecipeRange group = action == BENCH_LIST ? recipeSheet(&recipeBook,index) : RecipeRange{index,index};
    const Stock *stock = nullptr;
    const bool planks = !free && action != BENCH_LIST && needsPlanks(recipeBook,index);
    if (!free && api && api->version >= 6 && api->craftStock && api->craftSpend &&
        quote.include(recipeBook,group.first,group.last,planks) &&
        api->craftStock(level,x,y,z,controller,quote.items,quote.size) == 1) stock = &quote;
    if (action == BENCH_LIST) {
        uint64_t offers = 0;
        for (int i=group.first; i<=group.last && i-group.first<BENCH_GROUP_SLOTS; ++i) {
            const auto &card = recipeBook.recipes[i];
            plan(p,recipeBook,i,before,outputLimit(card),stock,free);
            if (benchReady(p.status)) offers |= uint64_t(1) << (i-group.first);
        }
        return benchResult(group.first,stock ? BENCH_LIST_STORAGE : BENCH_LISTED) | (offers << BENCH_SUPPLY);
    }
    const auto &card = recipeBook.recipes[index];
    const auto &result = recipeBook.items[card.output];
    int limit = outputLimit(card);
    if (!limit) return benchResult(index,BENCH_ERROR);
    plan(p,recipeBook,index,before,limit,stock,free);
    BenchStatus state = p.status;
    if (action == BENCH_CRAFT && benchLacks(state) &&
        (orderKind(bench.order,index) || (state == BENCH_MISSING_STORAGE && recipeOrders(&recipeBook,index)))) autocraft::toggle(index,level,controller);
    else if (action == BENCH_CRAFT) {
        state = commit(p,before,bag,api,level,controller);
        if (benchMade(state)) {
            autocraft::finished(index);
            if (p.takes) quote.spent(p);
            checkWorkshop(level,-1);
            // Refresh the displayed supply even if the next batch is short.
            bag.snapshot(before);
            plan(p,recipeBook,index,before,limit,stock,free);
        }
        LOG("journal craft %d:%d x%d status %d",result.id,result.aux,card.amount,(int)state);
    }
    return benchResult(index,state) | p.counts | (planks ? nearbyWood(before,stock) : 0);
}

// The job argument is an opaque ticket. A later card, player departure or a
// closed journal invalidates a queued request. Never queue an inventory pointer.
static void run(void *arg)
{
    uint32_t ticket = uint32_t(reinterpret_cast<uintptr_t>(arg));
    if (__atomic_load_n(&command,__ATOMIC_ACQUIRE) != ticket) return;
    int index = int(ticket & 16383) - 1;
    if (index < 0 || index >= recipeBook.recipeCount) return;
    BenchAction action = (ticket & LIST) ? BENCH_LIST : (ticket & CRAFT) ? BENCH_CRAFT : BENCH_PREVIEW;
    BenchWord word = __atomic_load_n(&owner,__ATOMIC_RELAXED) == zm->Server ?
        process(index,action) : benchResult(index,BENCH_GAME);
    if (__atomic_load_n(&command,__ATOMIC_ACQUIRE) == ticket)
        __atomic_store_n(&bench.reply,word,__ATOMIC_RELEASE);
}

// The bag is full when n is 0.
static void answerTake(int n)
{
    static uint32_t number;
    __atomic_store_n(&bench.taken,1u | uint32_t(n) << 8 | (++number & 65535) << 16,__ATOMIC_RELEASE);
}
static void giveItem(void *inv, Level *level, const WorkshopRecipeItem &out, int count)
{
    void *item = out.id ? itemById(out.id) : nullptr;
    if (!item || itemIdOf(item) != out.id) return;
    const int limit = maxStackOf(item);
    PlayerBag bag(inv);
    Stack before[SLOTS];
    Plan p;
    bag.snapshot(before);
    int n = gift(p,out,count ? count : limit,before,limit);
    if (p.status == BENCH_READY) {
        if (!benchMade(commit(p,before,bag))) return;
        checkWorkshop(level,-1);
    }
    LOG("creative: %d:%d x%d",out.id,out.aux,n);
    answerTake(n);
}

// Creative only: one item of the catalogue, also one that is mined or made in a machine.
static void giveNow(void *arg)
{
    const uint32_t want = uint32_t(reinterpret_cast<uintptr_t>(arg));
    const int index = want & 16383;
    int x,y,z;
    Level *level;
    void *inv = bagOf(level,x,y,z);
    if (!inv || !inCreative() || !index || index >= recipeBook.itemCount) return;
    giveItem(inv,level,recipeBook.items[index],int(want >> 14));
}
static void take(int item, int count)
{
    if (item > 0 && item < 16384 && count >= 0 && count <= 64)
        zm->runOnServerTick(giveNow,reinterpret_cast<void *>(uintptr_t(item | count << 14)));
}

// The same for the game's own Creative list. A potion or a book has data of
// its own: such a stack goes into a free slot just as the game made it.
static void giveThing(void *arg)
{
    int x,y,z;
    Level *level;
    void *inv = bagOf(level,x,y,z);
    if (!inv || !inCreative()) return;
    const int want = int(reinterpret_cast<uintptr_t>(arg));
    int count = want >> 14;
    SharedPtr made = shelfStack(want & 16383);
    const Slot s = stackView(made);
    const int id = s.item ? itemIdOf(s.item) : 0;
    if (id > 0 && !s.tagged) giveItem(inv,level,{"","",uint16_t(id),uint8_t(s.aux),0},count);
    else if (id > 0) {
        int slot = 0;
        while (slot < SLOTS && readSlot(inv,slot).item) ++slot;
        const int most = maxStackOf(s.item);
        if (!count || count > most) count = most;
        if (slot < SLOTS) {
            stackCount(made) = count;
            vslot<void (*)(void *,unsigned,SharedPtr *)>(inv,C_SET_ITEM)(inv,slot,&made);
            vslot<void (*)(void *)>(inv,C_SET_CHANGED)(inv);
        }
        answerTake(slot < SLOTS ? count : 0);
    }
    release(made);
}
static void give(int thing, int count)
{
    if (thing >= 0 && thing < recipeBook.shelfCount && count >= 0 && count <= 64)
        zm->runOnServerTick(giveThing,reinterpret_cast<void *>(uintptr_t(thing | count << 14)));
}

static void answerJob()
{
    uint32_t job = __atomic_load_n(&bench.job,__ATOMIC_ACQUIRE);
    BenchWord word = job && job <= uint32_t(recipeBook.recipeCount) ? process(int(job)-1,BENCH_PREVIEW) : 0;
    __atomic_store_n(&bench.jobReply,word,__ATOMIC_RELEASE);
}

// Server tick, every ten ticks. Ask for a new job at once, then once a second.
static void followJob()
{
    static uint32_t followed;
    static unsigned pulse;
    inCreative();
    uint32_t job = __atomic_load_n(&bench.job,__ATOMIC_ACQUIRE);
    if (job == followed && (!job || ++pulse % 2)) return;
    followed = job;
    pulse = 0;
    answerJob();
}

// The open card counts along while storage works for it.
static void refresh(int card)
{
    uint32_t ticket = __atomic_load_n(&command,__ATOMIC_ACQUIRE);
    if (int(ticket & 16383) != card+1 || (ticket & LIST) || benchStatus(__atomic_load_n(&bench.reply,__ATOMIC_ACQUIRE),card) == BENCH_CHECK) return;
    BenchWord word = process(card,BENCH_PREVIEW);
    if (__atomic_load_n(&command,__ATOMIC_ACQUIRE) == ticket) __atomic_store_n(&bench.reply,word,__ATOMIC_RELEASE);
}

static void cancel()
{
    __atomic_store_n(&command,0u,__ATOMIC_RELEASE);
    __atomic_store_n(&bench.reply,BenchWord(0),__ATOMIC_RELEASE);
}

static void request(int index, BenchAction action)
{
    if (action == BENCH_CLEAR || index < 0 || index >= recipeBook.recipeCount) {
        cancel();
        return;
    }
    void *player = __atomic_load_n(&zm->Server,__ATOMIC_ACQUIRE);
    if (!player || action == BENCH_INACTIVE) {
        cancel();
        __atomic_store_n(&bench.reply,benchResult(index,player ? BENCH_MENU : BENCH_GAME),__ATOMIC_RELEASE);
        return;
    }
    uint32_t kind = action == BENCH_LIST ? LIST : action == BENCH_CRAFT ? CRAFT : 0u;
    uint32_t ticket = (++serial << 16) | uint32_t(index + 1) | kind;
    __atomic_store_n(&owner,player,__ATOMIC_RELAXED);
    __atomic_store_n(&command,ticket,__ATOMIC_RELEASE);
    __atomic_store_n(&bench.reply,benchResult(index,BENCH_CHECK),__ATOMIC_RELEASE);
    if (zm->runOnServerTick(run,reinterpret_cast<void *>(uintptr_t(ticket))) != 0) {
        cancel();
        __atomic_store_n(&bench.reply,benchResult(index,BENCH_RETRY),__ATOMIC_RELEASE);
    }
}
} // namespace quickCraft
