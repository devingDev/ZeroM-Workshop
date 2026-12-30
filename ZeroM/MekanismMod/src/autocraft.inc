// The game side of autocraft.h. Server thread only. One order at a time: the
// parts of a recipe card, made on the storage network it was given to.
#include "autocraft.h"

namespace autocraft {
static Planner plan;
static Source sources[NUM_RECIPES + EXTRA_SOURCES];
static int16_t ready[KEYS];             // in storage now, less what machines took since the last plan
static struct { int card; void *level; BlockPos at; int64_t since, thought; bool planned; } order;

// What the machines on the network said in the last two seconds.
struct Note {
    BlockPos at;
    int64_t tick;
    int points[NUM_INF];
    int need;
    int16_t count[MAX_LANES+1];
    int8_t type, inf, left, leftCount, status, stuck;
    uint8_t key[MAX_LANES+1], keys;
    void add(int k, int n)
    {
        for (int i = 0; i < keys; ++i) if (key[i] == k) { count[i] = int16_t(count[i]+n); return; }
        if (keys <= MAX_LANES) { key[keys] = uint8_t(k); count[keys++] = int16_t(n); }
    }
};
enum { NOTES = 64, FRESH = 40 };
static Note notes[NOTES];

static void publish(uint32_t word) { __atomic_store_n(&quickCraft::bench.order,word,__ATOMIC_RELEASE); }
static void stop()
{
    order = {};
    publish(0);
}
static void finished(int card) { if (order.card == card+1) stop(); }
// Use the same input rule as Quick Craft when quoting and spending storage.
static int kinds(int k)
{
    const Key &part = plan.keys[k];
    return workshopAnyPart(part.id,part.aux) ? workshopKinds(part.id) : 1;
}
static int firstKind(int k) { return plan.keys[k].aux == WORKSHOP_ANY ? 0 : plan.keys[k].aux; }

static bool begin(int card, void *level, const int *ctrl, int64_t now)
{
    stop();
    plan.start(&recipeBook,sources,listSources(RECIPES,NUM_RECIPES,sources));
    RecipeList list = recipeList(&recipeBook.recipes[card]);
    for (int i = 0; i < list.size; ++i) plan.key(recipeBook.items[list.item[i]].id,recipeBook.items[list.item[i]].aux);
    if (!plan.finish()) return false;
    for (auto &n : notes) n.tick = -FRESH;
    order.card = card+1;
    order.level = level;
    order.at = makePos(ctrl[0],ctrl[1],ctrl[2]);
    order.since = now;
    publish(orderWord(ORDER_CHECK,card,0,0));
    LOG("order %s, %d items, %d ways",recipeBook.items[recipeBook.recipes[card].output].name,plan.nKeys,plan.nRoutes);
    return true;
}
// Square on a card with missing parts, and once more to stop.
static void toggle(int card, void *level, const int *ctrl)
{
    if (order.card == card+1) stop();
    else begin(card,level,ctrl,gameTime(level));
}

// ---- machines ----
static bool serves(void *level, const NetEnergy *net, int type, int channels)
{
    if (!order.card || !net || level != order.level || net->x != order.at.x || net->y != order.at.y || net->z != order.at.z) return false;
    if (!(channels & PIPE_ITEMS) || (channels & (PIPE_NO_PULL | PIPE_NO_PUSH))) return false;
    const int base = baseOf(type);
    return base <= M_SMELT || base == M_INFUSE || chemical(base) || base == M_PRC || base == M_OVEN;
}
static bool onNetwork(const BlockPos &p)
{
    if (!order.card) return false;
    const int64_t now = gameTime(order.level);
    for (const auto &n : notes) if (now - n.tick < FRESH && n.at.x == p.x && n.at.y == p.y && n.at.z == p.z) return true;
    return false;
}
static int keyOf(const Slot &s)
{
    return s.item && !s.tagged && s.count > 0 ? plan.find(itemIdOf(s.item),s.aux) : -1;
}
static bool wanted(int type) { return order.planned && plan.wanted(baseOf(type)); }
static bool usesLeft(int base) { return base == M_INFUSE || base == M_OVEN; }

// A machine that takes two of a kind got only one, because another hand was in the chest: without the second it would wait forever.
static void topUp(const PipezStorageApi *api, void *level, int base, void *c)
{
    const Slot in = readSlot(c,SLOT_IN);
    const int k = in.tagged ? -1 : keyOf(in);
    for (int i = 0; k >= 0 && i < plan.nRoutes; ++i) {
        const Route &r = plan.routes[i];
        if (r.type != base || r.in[0] != k || in.count >= r.n[0] || plan.s.batches[i] <= 0) continue;
        const int got = api->extract(level,plan.keys[k].id,plan.keys[k].aux,r.n[0] - in.count);
        if (got > 0) addToSlot(c,SLOT_IN,in.item,in.aux,got);
        ready[k] = int16_t(got < ready[k] ? ready[k] - got : 0);
        return;
    }
}

// An empty machine takes its share. The parts go straight into its slots.
static void hand(const PipezStorageApi *api, void *level, int type, void *be, void *c, Tank *tank, Upgrades &up)
{
    if (!order.planned) return;
    const int base = baseOf(type);
    void *box = c;
    int slot = SLOT_IN;
    if (isFactory(type)) {
        if (!(box = extrasOf(&up))) return;
        for (slot = LANE_IN; slot < LANE_IN + lanesOf(type) && readExtraSlot(box,slot).item;) ++slot;
        if (slot == LANE_IN + lanesOf(type)) return;
    } else if (readSlot(c,SLOT_IN).item) {
        const Slot in = readSlot(c,SLOT_IN);
        // Iron without coke waits forever and blocks the coal. Back to storage with it, where the next plan counts it.
        if (base != M_OVEN || in.tagged || itemIdOf(in.item) != IRON_INGOT || itemIdOf(readSlot(c,SLOT_SECOND).item) == COAL_COKE || !plan.wanted(base))
            return topUp(api,level,base,c);
        const int put = api->insert(level,IRON_INGOT,in.aux,in.count);
        if (put > 0) takeFromSlot(c,SLOT_IN,put);
        return;
    }
    Planner::Box ask = {base,0,{0},-1,0};
    const int64_t now = gameTime(level);
    for (const auto &n : notes) if (now - n.tick < FRESH && n.type == base) ++ask.share;
    if (tank) for (int i = INF_CARBON; i < NUM_INF; ++i) ask.points[i] = tank->amountOf(i);
    bool stranger = false;
    if (usesLeft(base)) {
        const Slot left = readSlot(c,SLOT_SECOND);
        if (left.tagged) return;
        ask.left = keyOf(left);
        ask.leftCount = left.count;
        stranger = left.item && ask.left < 0 && plan.wanted(base);
    }
    const auto feed = stranger ? Planner::Feed{-1,0,-1,0} : plan.feed(ask,ready);
    if (feed.route < 0) {
        if (!stranger && !plan.stray(ask)) return;
        const Slot left = readSlot(c,SLOT_SECOND);
        const int put = api->insert(level,itemIdOf(left.item),left.aux,left.count);
        if (put > 0) takeFromSlot(c,SLOT_SECOND,put);
        return;
    }
    const Route &r = plan.routes[feed.route];
    int n = feed.batches;
    if (feed.leftCount) {
        const Key &k = plan.keys[feed.left];
        const int got = api->extract(level,k.id,k.aux,feed.leftCount);
        if (got > 0) addToSlot(c,SLOT_SECOND,itemById(k.id),k.aux,got);
        ready[feed.left] = int16_t(got < feed.leftCount ? 0 : ready[feed.left]-got);
        if (got < feed.leftCount) return;       // someone else was faster. The next plan sorts it out
    }
    const Key &k = plan.keys[r.in[0]];
    void *item = itemById(k.id);
    n = least(n,maxStackOf(item) / r.n[0]);
    if (n <= 0) return;
    if (tank && r.inf) chooseInfusion(be,*tank,r.inf);
    const int got = api->extract(level,k.id,k.aux,n * r.n[0]);
    if (got > 0) addToSlot(box,slot,item,k.aux,got);
    ready[r.in[0]] = int16_t(got < n * r.n[0] ? 0 : ready[r.in[0]]-got);
    plan.s.batches[feed.route] = int16_t(plan.s.batches[feed.route] - got / r.n[0]);
}

// What this machine is working on, for the next plan.
static void record(int x, int y, int z, int type, void *c, const Tank *tank, Upgrades &up, int status)
{
    const int64_t now = gameTime(order.level);
    Note *n = notes;
    for (auto &o : notes) {
        if (o.at.x == x && o.at.y == y && o.at.z == z && o.tick >= 0) { n = &o; break; }
        if (o.tick < n->tick) n = &o;
    }
    const bool same = n->at.x == x && n->at.y == y && n->at.z == z;
    const int stuck = same ? n->stuck : 0, base = baseOf(type);
    *n = {};
    n->at = makePos(x,y,z);
    n->tick = now;
    n->type = int8_t(base);
    n->left = -1;
    if (usesLeft(base)) {
        const Slot left = readSlot(c,SLOT_SECOND);
        n->left = int8_t(keyOf(left));
        n->leftCount = int8_t(left.count);
    }
    if (tank) for (int i = INF_CARBON; i < NUM_INF; ++i) n->points[i] = tank->amountOf(i);
    const int lanes = lanesOf(type);
    void *box = isFactory(type) ? extrasOf(&up) : c;
    bool busy = false;
    for (int i = 0; box && i < lanes; ++i) {
        const Slot in = isFactory(type) ? readExtraSlot(box,LANE_IN+i) : readSlot(c,SLOT_IN);
        const Slot out = isFactory(type) ? readExtraSlot(box,LANE_OUT+i) : readSlot(c,SLOT_OUT);
        busy |= in.item != nullptr;
        const int made = keyOf(out), from = keyOf(in);
        if (made >= 0) n->add(made,out.count);
        for (int j = 0; from >= 0 && j < plan.nRoutes; ++j) {
            const Route &r = plan.routes[j];
            if (r.type != base || r.in[0] != from || (r.inf && (!tank || tank->type != r.inf))) continue;
            int batches = in.count / r.n[0];
            if (r.inputs > 1) batches = least(batches,n->left == r.in[1] ? n->leftCount : 0);      // steel only as far as the coke goes
            if (batches) n->add(r.out,batches * r.yield);
            if (r.inf) { n->inf = int8_t(r.inf); n->need = batches * r.points; }
            break;
        }
    }
    n->status = int8_t(status);
    n->stuck = int8_t(busy && status != RUNNING && status != IDLE ? least(stuck+1,100) : 0);
}

// ---- the plan ----
// Parts that storage would not take back at once. They wait here for room.
static struct { int id, aux, n; } pocket[INPUTS*6];
static void keep(int id, int aux, int n)
{
    for (auto &p : pocket) if (!p.n || (p.id == id && p.aux == aux)) { p = {id,aux,p.n+n}; return; }
}
static bool emptyPocket(const PipezStorageApi *api, void *level)
{
    bool empty = true;
    for (auto &p : pocket) if (p.n) {
        p.n -= api->insert(level,p.id,p.aux,p.n);
        empty &= !p.n;
    }
    return empty;
}

// The parts for n crafts, put together inside storage. The result goes in
// first: when there is no room, nothing has been spent.
static int assemble(const PipezStorageApi *api, void *level, const Route &r, int n)
{
    const Key &out = plan.keys[r.out];
    const int size = n * r.yield, in = api->insert(level,out.id,out.aux,size);
    if (in < size) {
        if (in > 0) api->extract(level,out.id,out.aux,in);
        return 0;
    }
    struct { int id, aux, n; } taken[INPUTS*6];
    int parts = 0;
    bool ok = true;
    for (int i = 0; i < r.inputs && ok; ++i) {
        const Key &k = plan.keys[r.in[i]];
        int need = n * r.n[i];
        for (int v = 0; v < kinds(r.in[i]) && need > 0; ++v) {
            const int aux = firstKind(r.in[i]) + v, got = api->extract(level,k.id,aux,need);
            if (got > 0) taken[parts++] = {k.id,aux,got};
            need -= got;
        }
        ok = need <= 0;
    }
    if (ok) return n;
    // Undo. The result makes room for its own parts.
    api->extract(level,out.id,out.aux,size);
    for (int i = 0; i < parts; ++i) {
        const int back = api->insert(level,taken[i].id,taken[i].aux,taken[i].n);
        if (back < taken[i].n) keep(taken[i].id,taken[i].aux,taken[i].n-back);
    }
    LOG("order: some parts were gone, nothing made");
    return 0;
}

static uint32_t headline(int card, bool blocked)
{
    for (int type = 0; type < NUM_MACHINES; ++type)
        if (plan.s.noMachine >> type & 1)
            if (int item = machineLoad::machineCard(type)) return orderWord(ORDER_MACHINE,card,item,0);
    // Whatever stands still is the reason for everything that waits on it.
    const int64_t now = gameTime(order.level);
    for (const auto &n : notes)
        if (now - n.tick < FRESH && n.stuck > 6)
            if (int item = machineLoad::machineCard(n.type)) return orderWord(ORDER_STUCK,card,item,n.status);
    if (blocked) return orderWord(ORDER_FULL,card,0,0);
    for (int k = 0; k < plan.nKeys; ++k)
        if (plan.s.missing[k] > 0) return orderWord(ORDER_NEEDS,card,plan.keys[k].book,plan.s.missing[k]);
    // The step closest to the finished parts that is under way.
    for (int k = 0; k < plan.nKeys; ++k) {
        int left = 0;
        for (int i = plan.first[k]; i < plan.first[k+1]; ++i) left += plan.s.batches[i] * plan.routes[i].yield;
        bool moving = false;
        for (const auto &n : notes) for (int i = 0; now - n.tick < FRESH && i < n.keys; ++i)
            if (n.key[i] == k) { left += n.count[i]; moving = true; }
        if (moving && plan.keys[k].book) return orderWord(ORDER_MAKING,card,plan.keys[k].book,left);
    }
    return orderWord(ORDER_MAKING,card,0,0);
}

static void think()
{
    if (!order.card) return;
    int x,y,z;
    auto *player = static_cast<ServerPlayer *>(zm->Server);
    auto *level = static_cast<Level *>(playerLevel(x,y,z));
    const int card = order.card-1;
    if (!player || !persistence::ready) return stop();
    if (!level || level != order.level) return;             // another dimension: the machines there stand still
    const int64_t now = gameTime(level);
    if (now < order.since) return stop();
    if (now - order.thought < 20 && order.planned) return;
    if (order.planned) quickCraft::refresh(card);
    order.thought = now;
    void *inv = field<void *>(player,0x60C);
    const PipezStorageApi *api = storage();
    // Keep each part's variants together. Ask once, then sum each range
    // once. The old ten extra slots only covered two six-way ingredients.
    static PipeCraftItem quote[PIPE_CRAFT_KEYS];
    static_assert(PIPE_CRAFT_KEYS <= 255, "quote offsets fit a byte");
    uint8_t end[KEYS];
    int n = 0, ctrl[3];
    for (int k = 0; k < plan.nKeys; ++k) {
        const int count = kinds(k);
        if (n + count > PIPE_CRAFT_KEYS) return stop();
        for (int v = 0; v < count; ++v) quote[n++] = {plan.keys[k].id,firstKind(k)+v,0};
        end[k] = uint8_t(n);
    }
    if (!inv || !api || api->version < 6 || !api->craftStock ||
        api->craftStock(level,order.at.x,order.at.y,order.at.z,ctrl,quote,n) != 1 ||
        ctrl[0] != order.at.x || ctrl[1] != order.at.y || ctrl[2] != order.at.z) {
        order.planned = false;
        return publish(orderWord(ORDER_AWAY,card,0,0));
    }
    if (now - order.since < 30) return;                     // hear every machine first
    State &s = plan.s;
    for (int k = 0, i = 0; k < plan.nKeys; ++k) {
        int have = 0;
        while (i < end[k]) have += quote[i++].count;
        ready[k] = s.stock[k] = int16_t(least(have,LOTS));
        s.coming[k] = 0;
    }
    for (int i = 0; i < NUM_INF; ++i) s.points[i] = 0;
    plan.connected = 0;
    for (const auto &m : notes) {
        if (now - m.tick >= FRESH) continue;
        plan.connected |= uint64_t(1) << m.type;
        for (int i = 0; i < m.keys; ++i) Planner::put(s.coming[m.key[i]],m.count[i]);
        if (m.type == M_INFUSE) plan.holds(m.points,m.left,m.leftCount,m.inf,m.need);
    }
    plan.survey();
    // The player's own parts count too. The final craft takes them first.
    RecipeList list = recipeList(&recipeBook.recipes[card]);
    bool done = true;
    for (int i = 0; i < list.size; ++i) {
        const auto &item = recipeBook.items[list.item[i]];
        const int k = plan.find(item.id,item.aux);
        int need = list.count[i];
        for (int b = 0; b < quickCraft::SLOTS && need > 0; ++b) {
            const Slot in = readSlot(inv,b);
            if (in.item && !in.tagged && itemIdOf(in.item) == item.id &&
                workshopPartMatches(&item,in.aux)) need -= in.count;
        }
        if (need <= 0) continue;
        done &= ready[k] >= need;
        plan.loose(k,need,0);
    }
    order.planned = true;
    bool blocked = !emptyPocket(api,level);
    if (done) return publish(orderWord(ORDER_READY,card,0,0));
    int crafts = 0;
    for (int i = 0; i < plan.nRoutes && crafts < 3 && !blocked; ++i) {  // three kinds a second are plenty
        const Route &r = plan.routes[i];
        if (r.type != CARD || s.batches[i] <= 0) continue;
        int n = s.batches[i];
        for (int j = 0; j < r.inputs; ++j) n = least(n,ready[r.in[j]] / r.n[j]);
        if (n <= 0) continue;
        ++crafts;
        const int made = assemble(api,level,r,n);
        if (!made) { blocked = true; continue; }
        for (int j = 0; j < r.inputs; ++j) ready[r.in[j]] = int16_t(ready[r.in[j]] - made * r.n[j]);
        s.batches[i] = int16_t(s.batches[i] - made);
        LOG("order: storage made %d x %d:%d",made*r.yield,plan.keys[r.out].id,plan.keys[r.out].aux);
    }
    publish(headline(card,blocked));
}
} // namespace autocraft
