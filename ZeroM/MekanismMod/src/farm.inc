// The Mob Farm: a card in the centre, fuel on the left, a sample of one drop in the Aim
// slot (optional). Nothing is spawned. Extra slots: 0-1 upgrades, FILTER_FIRST the
// sample, LANE_OUT.. the drops. Power is paid as it works, fuel at the kill.
static bool mobRoll(void *level, int mob, mobs::Loot &out);
static int farmRandom(int bound);
static const int FARM_STEPS = 600 / IO_DELAY, FARM_FUEL_KEPT = 16, FARM_TRAINING = 0;

static int farmSteps(const Upgrades &u, int rank)
{
    float n = FARM_STEPS * tenPow8(-u.n[UP_SPEED]) * (rank >= mobs::GOLD ? 2.0f/3 : 1.0f);
    return n < 1.5f ? 1 : (int)(n + 0.5f);
}
struct FarmPlan {
    mobs::Card card;
    const mobs::Drop *aim;
    int status;      // RUNNING: the card and the sample are fine
};
static FarmPlan farmPlan(const Slot &in, const Slot &sample)
{
    FarmPlan p = {{-1,0},nullptr,NEED_CARD};
    if (!in.item) return p;
    if (in.item != ourItem(MOB_CARD) || in.count != 1 || in.tagged) { p.status = BAD_INPUT; return p; }
    p.card = mobs::card(in.aux);
    p.status = p.card.mob < 0 ? CARD_BLANK : p.card.rank() < mobs::BRONZE ? CARD_NEW : RUNNING;
    if (p.status != RUNNING || !sample.item) return p;
    p.aim = mobs::drop(p.card.mob,itemIdOf(sample.item),sample.aux);
    if (!p.aim) p.status = AIM_WRONG;
    else if (p.card.rank() < mobs::aimRank(*p.aim)) p.status = AIM_RANK;
    return p;
}
static void farmExport(const PipezStorageApi *api, void *level, void *extra)
{
    for (int i = 0; i < MAX_LANES; ++i) {
        Slot out = readExtraSlot(extra,LANE_OUT+i);
        int id = out.item && !out.tagged ? itemIdOf(out.item) : -1;
        int put = id >= 0 ? api->insert(level,id,out.aux,out.count) : 0;
        if (put > 0) takeFromSlot(extra,LANE_OUT+i,put);
    }
}
// Every drop or none, so a full machine never loses half a kill.
static bool farmStore(void *extra, const mobs::Loot &loot)
{
    Slot view[MAX_LANES];
    int add[MAX_LANES] = {};
    for (int i = 0; i < MAX_LANES; ++i) view[i] = readExtraSlot(extra,LANE_OUT+i);
    for (int k = 0; k < loot.n; ++k) {
        void *item = anyItem(loot.s[k].id);
        int left = item ? loot.s[k].count : 0;
        for (int pass = 0; pass < 2 && left; ++pass)
            for (int i = 0; i < MAX_LANES && left; ++i) {
                Slot &v = view[i];
                if (pass ? v.item != nullptr : v.item != item || v.aux != loot.s[k].aux || v.tagged) continue;
                int n = maxStackOf(item) - v.count;
                if (n > left) n = left;
                if (n <= 0) continue;
                v = {item,loot.s[k].aux,v.count+n,false};
                add[i] += n;
                left -= n;
            }
        if (left) return false;
    }
    for (int i = 0; i < MAX_LANES; ++i)
        if (add[i]) addToSlot(extra,LANE_OUT+i,view[i].item,view[i].aux,add[i]);
    return true;
}

static int farmStep(const PipezStorageApi *api, void *level, void *c, Upgrades &u, NetEnergy &net, int &steps)
{
    steps = FARM_STEPS;
    void *extra = extrasOf(&u);
    if (!extra) return IDLE;
    farmExport(api,level,extra);
    const Slot in = readSlot(c,SLOT_IN);
    const FarmPlan plan = farmPlan(in,readExtraSlot(extra,FILTER_FIRST));
    if (plan.card.mob < 0 || plan.status == CARD_NEW) u.work = 0;
    if (plan.status != RUNNING) return plan.status;
    const int rank = plan.card.rank(), kills = mobs::killsPerCycle(rank);
    steps = farmSteps(u,rank);
    if (u.work < 0) u.work = 0;
    if (u.work >= steps) u.work = steps-1;      // an upgrade or a better card shortened the job

    const bool nether = mobs::MOBS[plan.card.mob].nether;
    const int fuelId = nether ? COAL_COKE : BIO_FUEL;
    void *fuel = ourItem(fuelId);
    Slot have = readSlot(c,SLOT_SECOND);
    if (fuel && have.count < FARM_FUEL_KEPT && (!have.item || (have.item == fuel && !have.aux && !have.tagged))) {
        int got = api->extract(level,fuelId,0,FARM_FUEL_KEPT-have.count);
        if (got > 0) {
            addToSlot(c,SLOT_SECOND,fuel,0,got);
            have = readSlot(c,SLOT_SECOND);
        }
    }
    if (have.item != fuel || have.aux || have.tagged || have.count < kills) return nether ? NO_COKE : NO_BIO;
    if (!(u.channels & PIPE_RF)) return NO_RF;
    const int perTick = (int)(J_PER_TICK * usageOf(&u) + 0.5f), cost = perTick * IO_DELAY;
    if (net.energy < cost) return NO_POWER;

    if (u.work + 1 >= steps) {
        mobs::Loot loot;
        if (!mobs::cycle(plan.card,plan.aim,[&](int mob, mobs::Loot &one) { return mobRoll(level,mob,one); },farmRandom,loot))
            return IDLE;                         // no player in this dimension to take the kill
        if (!farmStore(extra,loot)) return BLOCKED;
        takeFromSlot(c,SLOT_SECOND,kills);
        int16_t &training = u.lane[FARM_TRAINING];   // saved with the machine
        training += kills;
        if (training >= mobs::FARM_KILLS_PER_POINT) {
            training -= mobs::FARM_KILLS_PER_POINT;
            mobs::Card better = plan.card;
            if (better.kills < mobs::MOST) {
                ++better.kills;
                takeFromSlot(c,SLOT_IN,1);
                addToSlot(c,SLOT_IN,in.item,better.data(),1);
            }
        }
        u.work = 0;
        farmExport(api,level,extra);
    } else ++u.work;
    net.energy -= cost;
    u.rate = perTick;
    return RUNNING;
}
