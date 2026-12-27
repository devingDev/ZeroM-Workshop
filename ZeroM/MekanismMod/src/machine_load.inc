// The game side of machine_load.h. Server thread only. The offer belongs to
// the machine the player looked at last, and is worked out again on the press.
#include "machine_load.h"

namespace autocraft { static bool onNetwork(const BlockPos &p); }

namespace machineLoad {
static struct { void *level; BlockPos at; uint64_t seen; } target;

// Machines of the catalogue, by item id and data. Factories have lanes of
// their own and keep their menu.
static int machineCard(int type)
{
    if (type < 0 || isFactory(type)) return 0;
    const int id = type == M_OVEN ? ORE_ITEM_ID : MACHINE_ITEM_ID + type / 16, aux = type == M_OVEN ? int(V_OVEN_BRICK) : type % 16;    // the guides build the big oven
    for (int i = 1; i < recipeBook.itemCount; ++i)
        if (recipeBook.items[i].id == id && recipeBook.items[i].aux == aux) return i;
    return 0;
}

static Cell cellOf(const Slot &s)
{
    if (!s.item || s.count <= 0) return {0,0};
    int id = s.tagged ? 0 : itemIdOf(s.item);
    for (int i = 1; id && i < recipeBook.itemCount; ++i)
        if (recipeBook.items[i].id == id && recipeBook.items[i].aux == s.aux) return {i,s.count};
    return {OTHER,s.count};
}

struct Work {
    Machine m;
    Supplies all;       // bag and storage together
    void *inv, *box, *be;
    Level *level;
    int type;
};

static bool plainItem(const Slot &s, int item)
{
    return s.item && !s.tagged && s.count > 0 && itemIdOf(s.item) == recipeBook.items[item].id &&
           s.aux == recipeBook.items[item].aux;
}

// Selects the storage near the player for a withdrawal in the same tick.
static void count(Work &w, int x, int y, int z)
{
    static PipeCraftItem quote[KEYS];
    int n = 0, at[KEYS], ctrl[3];
    for (int k = 0; k < w.all.size; ++k) {
        const auto &item = recipeBook.items[w.all.item[k]];
        if (item.id && itemById(item.id)) { at[n] = k; quote[n++] = {item.id,item.aux,0}; }
    }
    const PipezStorageApi *api = storage();
    if (n && api && api->version >= 6 && api->craftStock && api->craftStock(w.level,x,y,z,ctrl,quote,n) == 1)
        for (int i = 0; i < n; ++i) w.all.count[at[i]] = quote[i].count;
    for (int s = 0; s < quickCraft::SLOTS; ++s) {
        const Slot slot = readSlot(w.inv,s);
        if (!slot.item || slot.tagged) continue;
        for (int k = 0; k < w.all.size; ++k)
            if (plainItem(slot,w.all.item[k])) { w.all.count[k] += slot.count; break; }
    }
}

static int bagRoom(void *inv, void *item, int aux)
{
    int room = 0, max = maxStackOf(item);
    for (int i = 0; i < quickCraft::SLOTS; ++i) {
        const Slot s = readSlot(inv,i);
        if (!s.item) room += max;
        else if (!s.tagged && s.item == item && s.aux == aux && s.count < max) room += max - s.count;
    }
    return room;
}

// The offer for this machine right now, or 0.
static uint32_t work(Work &w)
{
    uint32_t job = __atomic_load_n(&quickCraft::bench.job,__ATOMIC_ACQUIRE);
    if (!job || job > uint32_t(recipeBook.recipeCount) || !(w.m.card = machineCard(w.type))) return 0;
    auto *player = static_cast<ServerPlayer *>(zm->Server);
    int x,y,z;
    if (!player || playerLevel(x,y,z) != w.level || w.level->players().size() != 1 ||
        w.level->players()[0] != player || !player->isAlive() || player->isSpectator()) return 0;
    if (!(w.inv = field<void *>(player,0x60C))) return 0;
    const auto &card = recipeBook.recipes[job-1];
    RecipeList list = recipeList(&card);
    w.all.size = 0;
    for (int r = 0; r < list.size; ++r) collect(recipeBook,list.item[r],DEPTH,w.all);
    // Look for the machine before asking the storage. Most have no part in it.
    Supplies nothing = w.all;
    bool useful = false;
    for (int r = 0; r < list.size && !useful; ++r)
        useful = next(recipeBook,list.item[r],list.count[r],w.m.card,DEPTH,nothing).p;
    if (!useful) return 0;
    count(w,x,y,z);
    Step step = {};
    for (int r = 0; r < list.size && !step.p; ++r)
        step = next(recipeBook,list.item[r],list.count[r]-w.all.have(list.item[r]),w.m.card,DEPTH,w.all);
    if (!step.p) return 0;
    const Slot out = readSlot(w.box,SLOT_OUT);
    w.m.in = cellOf(readSlot(w.box,SLOT_IN));
    w.m.left = cellOf(readSlot(w.box,SLOT_SECOND));
    w.m.out = cellOf(out);
    w.m.charged = 0;
    w.m.busy = false;
    const Upgrades *u = upgradesOf(w.be,false);
    if (u) w.m.busy = u->status == RUNNING;
    if (w.type == M_INFUSE && u) {
        const auto &left = recipeBook.items[step.p->inputs[1].item];
        const InfuseSource *source = infuseSource(itemById(left.id),left.aux);
        const auto &centre = recipeBook.items[step.p->inputs[0].item];
        Slot in = {itemById(centre.id),centre.aux,1,false};
        int r = source ? recipeFor(M_INFUSE,in,source->type) : -1;
        if (r >= 0 && u->tank.type == source->type && RECIPES[r].infAmount > 0)
            w.m.charged = u->tank.amount / RECIPES[r].infAmount;
    }
    uint32_t word = offer(recipeBook,step,w.m,w.all,out.item ? bagRoom(w.inv,out.item,out.aux) : 0);
    if (loadKind(word) == LOAD_ADD)
        for (int side = 0; side < 2; ++side) {
            if (!loadCount(word,side)) continue;
            const auto &item = recipeBook.items[loadItem(word,side)];
            Slot s = {itemById(item.id),item.aux,1,false};
            if (!s.item || !(side ? menuInputs::second(w.type,s) : menuInputs::ingredient(w.type,s,[]{ return false; })) ||
                loadCount(word,side) > maxStackOf(s.item)) return 0;
        }
    return word;
}

static void publish(uint32_t word) { __atomic_store_n(&quickCraft::bench.offer,word,__ATOMIC_RELEASE); }

// Called with the machine's status, for the block in view.
static void look(void *level, const BlockPos &at, int type, void *be)
{
    static Work w;
    w = {};
    w.level = static_cast<Level *>(level);
    w.type = type;
    w.be = be;
    w.box = containerOf(be);
    target = {level,at,uint64_t(sceKernelGetProcessTimeWide())};
    // Storage fills this one for the order. Two suppliers would make too much.
    publish(w.box && !autocraft::onNetwork(at) ? work(w) : 0);
}

static void fill(Work &w, int slot, int item, int n)
{
    void *thing = itemById(recipeBook.items[item].id);
    int aux = recipeBook.items[item].aux, got = 0;
    // The oven's coke and half finished steel come straight from the right.
    const Slot out = readSlot(w.box,SLOT_OUT);
    if (plainItem(out,item)) {
        got = least(out.count,n);
        takeFromSlot(w.box,SLOT_OUT,got);
    }
    for (int i = quickCraft::SLOTS-1; i >= 0 && got < n; --i) {
        const Slot s = readSlot(w.inv,i);
        if (!plainItem(s,item)) continue;
        int k = least(s.count,n-got);
        takeFromSlot(w.inv,i,k);
        got += k;
    }
    const PipezStorageApi *api = storage();
    if (got < n && api && api->extract) got += api->extract(w.level,recipeBook.items[item].id,aux,n-got);
    if (got > 0) addToSlot(w.box,slot,thing,aux,got);
}

static void take(Work &w, int n)
{
    const Slot out = readSlot(w.box,SLOT_OUT);
    int max = maxStackOf(out.item), left = n = least(n,out.count);
    for (int pass = 0; pass < 2 && left; ++pass)
        for (int i = 0; i < quickCraft::SLOTS && left; ++i) {
            const Slot s = readSlot(w.inv,i);
            if (pass ? s.item != nullptr : (!s.item || s.tagged || s.item != out.item || s.aux != out.aux)) continue;
            int k = least(left,max - (s.item ? s.count : 0));
            if (k <= 0) continue;
            addToSlot(w.inv,i,out.item,out.aux,k);
            left -= k;
        }
    if (n > left) takeFromSlot(w.box,SLOT_OUT,n-left);
}

static void run(void *arg)
{
    uint32_t want = uint32_t(reinterpret_cast<uintptr_t>(arg));
    if (!want || !target.level || uint64_t(sceKernelGetProcessTimeWide()) - target.seen > 1500000u || !persistence::ready) return;
    int x,y,z;
    if (playerLevel(x,y,z) != target.level) return;
    int type = typeOfState(stateAt(target.level,target.at.x,target.at.y,target.at.z));
    if (type < 0 || type >= NUM_MACHINES) return publish(0);
    SharedPtr be = blockEntityAt(target.level,&target.at);
    if (be.ptr && beVtable && field<void **>(be.ptr,0) == beVtable) {
        useWorld(target.level);
        static Work w;
        w = {};
        w.level = static_cast<Level *>(target.level);
        w.type = type;
        w.be = be.ptr;
        w.box = containerOf(be.ptr);
        // Only do what the player read. Anything else shows the new offer.
        if (w.box && work(w) == want) {
            if (loadKind(want) == LOAD_TAKE) take(w,loadCount(want,0));
            else for (int side = 1; side >= 0; --side)
                if (loadCount(want,side)) fill(w,side ? SLOT_SECOND : SLOT_IN,loadItem(want,side),loadCount(want,side));
            machineChanged(be.ptr);
            vslot<void (*)(void *)>(w.inv,C_SET_CHANGED)(w.inv);
            checkWorkshop(w.level,-1);
            LOG("machine load type %d word %08x",type,(unsigned)want);
        }
        look(target.level,target.at,type,be.ptr);
        quickCraft::answerJob();
    }
    release(be);
}

static void press(uint32_t word)
{
    if (word) zm->runOnServerTick(run,reinterpret_cast<void *>(uintptr_t(word)));
}
} // namespace machineLoad
