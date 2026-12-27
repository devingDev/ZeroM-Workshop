// The Mob Farm and its cards: the real exchange, with a stand-in for the game's drop lists.
namespace farmTests {
static int rolls, luck;           // luck: what farmRandom answers
static bool playerHere = true;
static std::vector<mobs::Stack> table;
}
static bool mobRoll(void *, int, mobs::Loot &out)
{
    ++farmTests::rolls;
    if (!farmTests::playerHere) return false;
    for (const auto &s : farmTests::table) out.add(s.id,s.aux,s.count);
    return true;
}
static int farmRandom(int bound) { return farmTests::luck % bound; }

namespace farmTests {
static int mobId(const char *name)
{
    for (int i = 0; i < mobs::COUNT; ++i) if (!strcmp(mobs::MOBS[i].name,name)) return i;
    std::abort();
}
static void cards()
{
    using namespace mobs;
    std::set<uint32_t> types, lists;
    std::set<std::string> names;
    for (int m = 0; m < COUNT; ++m) {
        const Mob &mob = MOBS[m];
        assert(types.insert(mob.type).second && names.insert(mob.name).second && find(mob.type) == m);
        assert((mob.list == 0) == !strcmp(mob.name,"Sheep") && lists.insert(mob.list).second);
        assert(mob.drops[0].id);
        for (const Drop &d : mob.drops) if (d.id) assert(drop(m,d.id,d.aux) == &d && strlen(d.name) <= 20);
        for (int k = 0; k <= MOST; ++k) {
            Card c = {m,k}, back = card(c.data());
            assert(c.data() > 0 && c.data() < 32768 && back.mob == m && back.kills == k);
            const int rank = k >= 120 ? mobs::DIAMOND : k >= 50 ? GOLD : k >= 20 ? SILVER : k >= 5 ? BRONZE : NEW;
            assert(c.rank() == rank && c.next() == (rank == mobs::DIAMOND ? 0 : NEED[rank+1]));
        }
    }
    assert(find(0) < 0 && find(0x12345678) < 0 && !drop(-1,367,0) && !drop(0,0,0));
    for (int bad : {0,-1,-32768,COUNT+1,31,32,64}) assert(card(bad).mob < 0 && !card(bad).data());
    assert(card((32767 & ~31) | 1).kills == MOST);   // an impossible count is capped

    // Which card in the bag takes the kill.
    const int cow = mobId("Cow"), pig = mobId("Pig");
    auto pick = [](std::vector<int> bag, int mob) { return taker((int)bag.size(),mob,[&](int i) { return bag[i]; }); };
    assert(pick({},cow) == -1 && pick({-1,-1},cow) == -1);
    assert(pick({-1,0,0},cow) == 1);
    assert(pick({0,Card{cow,3}.data()},cow) == 1);
    assert(pick({Card{pig,3}.data(),0},cow) == 1 && pick({Card{pig,3}.data()},cow) == -1);
    assert(pick({Card{cow,MOST}.data(),0},cow) == -1 && pick({0,Card{cow,MOST}.data()},cow) == -1);
    assert(pick({Card{cow,MOST}.data(),Card{cow,9}.data()},cow) == 1);
}

static void loot()
{
    using namespace mobs;
    const int blaze = mobId("Blaze"), sheep = mobId("Sheep"), wither = mobId("Wither Skeleton");
    Loot out = {};
    auto run = [&](Card c, const Drop *aim) { return cycle(c,aim,[](int m, Loot &o) { return mobRoll(nullptr,m,o); },farmRandom,out); };
    table = {{369,0,1},{348,0,2}};
    rolls = 0;
    assert(run({blaze,5},nullptr) && rolls == 1 && out.n == 2 && out.s[0].count == 1 && out.s[1].count == 2);
    assert(run({blaze,20},drop(blaze,369,0)) && rolls == 3 && out.n == 1 && out.s[0].id == 369 && out.s[0].count == 2);
    assert(run({blaze,120},drop(blaze,369,0)) && rolls == 7 && out.n == 1 && out.s[0].count == 4);
    rolls = 0;
    luck = 1;
    assert(run({sheep,5},nullptr) && !rolls && out.n == 2 && out.s[0].id == 35 && out.s[0].count == 1 && out.s[1].count == 2);
    // A skull in the normal list never comes out. Aimed, it follows our own odds.
    table = {{352,0,2},{SKULL,SKULL_WITHER,1},{263,0,1}};
    assert(run({wither,120},nullptr) && out.n == 2 && out.s[0].id == 352 && out.s[1].id == 263);
    const Drop *skullDrop = drop(wither,SKULL,SKULL_WITHER);
    assert(skullDrop && aimRank(*skullDrop) == mobs::DIAMOND);
    assert(run({wither,120},skullDrop) && !out.n);
    luck = 0;
    assert(run({wither,120},skullDrop) && out.n == 1 && out.s[0].count == 2);
    playerHere = false;
    assert(!run({blaze,5},nullptr));
    playerHere = true;
}

static void machine()
{
    using namespace mobs;
    const int cow = mobId("Cow"), blaze = mobId("Blaze"), wither = mobId("Wither Skeleton");
    terrain.clear();
    stock.clear();
    table = {{334,0,1},{363,0,2}};
    Machine m = {};
    m.init();
    NetEnergy net = {};
    Slot &in = m.slots[SLOT_IN], &fuel = m.slots[SLOT_SECOND];
    Slot *extra = m.extra, *drops = m.extra + LANE_OUT;
    auto run = [&](int routes) {
        routedIo(&api,&terrain,M_FARM,&m,m.slots,net,nullptr,m.up,routes);
        assert((m.up.rate > 0) == (m.up.status == RUNNING));
        return m.up.status;
    };
    auto put = [&](int mob, int kills) { in = {itemById(MOB_CARD),Card{mob,kills}.data(),1}; };
    const int rf = PIPE_RF;
    net.energy = 400000;
    assert(run(rf) == NEED_CARD);
    in = {itemById(MOB_CARD),0,1};
    assert(run(rf) == CARD_BLANK);
    put(cow,4);
    assert(run(rf) == CARD_NEW);
    in.tagged = true;
    assert(run(rf) == BAD_INPUT);
    put(cow,5);
    assert(run(rf) == NO_BIO);
    fuel = {itemById(COAL_COKE),0,4};
    assert(run(rf) == NO_BIO && fuel.count == 4);
    fuel = {itemById(BIO_FUEL),0,3};
    assert(run(0) == NO_RF);
    net.energy = 499;
    assert(run(rf) == NO_POWER && !m.up.work && net.energy == 499);

    // One kill: 60 exchanges of 500 J, one Bio Fuel at the end, saved on the way.
    net.energy = 30000;
    rolls = 0;
    for (int i = 1; i < 60; ++i) {
        assert(run(rf) == RUNNING && m.up.work == i && fuel.count == 3 && !rolls && !drops[0].item);
        auto saved = persistence::encodeMachine(&m.up);
        void *kept = m.up.extra;
        m.up = {};
        persistence::decodeMachine(&m.up,saved.values,persistence::META);
        m.up.extra = kept;
        assert(m.up.work == i);
    }
    assert(run(rf) == RUNNING && !m.up.work && rolls == 1 && fuel.count == 2 && !net.energy);
    assert(drops[0].item == itemById(334) && drops[0].count == 1 && drops[1].item == itemById(363) && drops[1].count == 2);
    assert(card(in.aux).kills == 5 && field<int>(&m,BE_COOK_MAX) == 60);

    auto kill = [&](int routes) {
        for (int i = 0; i < 200; ++i) {
            net.energy = 400000;
            const int before = rolls;
            if (run(routes) != RUNNING) return false;
            if (rolls != before || !m.up.work) return true;
        }
        std::abort();
    };
    // Every fourth kill trains the card. It stops at the best rank.
    fuel.count = 64;
    for (int i = 0; i < 3; ++i) assert(kill(rf));
    assert(card(in.aux).kills == 6 && card(in.aux).mob == cow && fuel.count == 61);
    put(cow,MOST);
    m.up.lane[FARM_TRAINING] = 3;
    assert(kill(rf) && card(in.aux).kills == MOST && fuel.count == 59);

    // Save and load after every kill: the training count carries on.
    put(cow,5);
    fuel.count = 20;
    m.up.lane[FARM_TRAINING] = 0;
    for (int i = 1; i <= 8; ++i) {
        assert(kill(rf) && card(in.aux).kills == 5 + i/4 && m.up.lane[FARM_TRAINING] == i%4);
        auto saved = persistence::encodeMachine(&m.up);
        void *kept = m.up.extra;
        m.up = {};
        persistence::decodeMachine(&m.up,saved.values,persistence::META);
        m.up.extra = kept;
        for (int k = 0; k < MAX_LANES; ++k) drops[k] = {};
    }
    fuel.count = 59;

    // Full: nothing is lost or paid until there is room for the whole kill.
    put(cow,5);
    for (int i = 0; i < MAX_LANES; ++i) drops[i] = {itemById(334),0,64};
    const int had = fuel.count;
    assert(!kill(rf) && m.up.status == BLOCKED && fuel.count == had && m.up.work == 59);
    drops[6] = {};
    assert(run(rf) == BLOCKED && !drops[6].item);     // beef has a slot, leather has none
    drops[5].count = 63;
    assert(run(rf) == RUNNING && drops[5].count == 64 && drops[6].item == itemById(363) && drops[6].count == 2);
    drops[6] = {itemById(334),0,1,true};              // a named item is never merged into or exported
    drops[5].count = 60;
    assert(!kill(rf) && drops[6].count == 1 && drops[5].count == 60);

    // A linked network takes the drops and refills the fuel.
    for (int i = 0; i < MAX_LANES; ++i) drops[i] = {};
    m.up.work = 0;
    fuel = {};
    stock[{BIO_FUEL,0}] = 20;
    assert(kill(rf|PIPE_ITEMS) && !drops[0].item && !drops[1].item && stock[Key(334,0)] == 1 && stock[Key(363,0)] == 2);
    assert(fuel.count == 15 && stock[Key(BIO_FUEL,0)] == 4);

    // Aim: rank first, then the right mob, then only that drop.
    extra[FILTER_FIRST] = {itemById(334),0,1};
    put(cow,19);
    assert(run(rf) == AIM_RANK);
    put(cow,20);
    extra[FILTER_FIRST] = {itemById(369),0,1};
    assert(run(rf) == AIM_WRONG);
    extra[FILTER_FIRST] = {itemById(334),0,1};
    assert(kill(rf) && drops[0].item == itemById(334) && drops[0].count == 2 && !drops[1].item);
    assert(extra[FILTER_FIRST].count == 1);           // the sample stays

    // Nether mobs burn coke. A skull needs a Diamond card.
    drops[0] = extra[FILTER_FIRST] = {};
    table = {{369,0,1}};
    put(blaze,5);
    assert(run(rf) == NO_COKE);
    fuel = {itemById(COAL_COKE),0,2};
    assert(kill(rf) && fuel.count == 1 && drops[0].item == itemById(369));
    drops[0] = {};
    put(wither,119);
    extra[FILTER_FIRST] = {itemById(SKULL),SKULL_WITHER,1};
    assert(run(rf) == AIM_RANK);
    put(wither,120);
    fuel.count = 1;
    assert(run(rf) == NO_COKE);                       // two kills at a time need two
    fuel.count = 2;
    luck = 0;
    for (int i = 0; i < 39; ++i) assert(run(rf) == RUNNING);
    net.energy = 400000;
    assert(run(rf) == RUNNING && !m.up.work && !fuel.item && drops[0].item == itemById(SKULL) && drops[0].aux == 1 && drops[0].count == 2);

    // Nobody in this dimension: wait at the last step, free of charge.
    drops[0] = extra[FILTER_FIRST] = {};
    put(cow,5);
    fuel = {itemById(BIO_FUEL),0,2};
    m.up.work = 59;
    playerHere = false;
    net.energy = 400000;
    assert(run(rf) == IDLE && net.energy == 400000 && fuel.count == 2 && m.up.work == 59);
    playerHere = true;

    // Upgrades: 60 exchanges down to 6, or 4 with a Gold card. The bill follows the usual factors.
    int last = 61;
    for (int s = 0; s <= 8; ++s) {
        m.up.n[UP_SPEED] = s;
        const int plain = farmSteps(m.up,SILVER), gold = farmSteps(m.up,GOLD);
        assert(plain < last && gold < plain && gold > 0);
        last = plain;
    }
    assert(last == 6 && farmSteps(m.up,mobs::DIAMOND) == 4);
    net.energy = 400000;
    assert(run(rf) == RUNNING && !m.up.work && m.up.rate == 5000 && net.energy == 350000);
    // The highest cost per exchange still fits a controller, and energy upgrades lower it.
    m.up.n[UP_ENERGY] = 8;
    net.energy = 400000;
    assert(run(rf) == RUNNING && m.up.rate == 500);
    assert(upgradeSlotsOf(M_FARM) == 2 && extraSlotsOf(M_FARM) <= MAX_EXTRA);
}

static void menu()
{
    using namespace menuInputs;
    auto never = []() -> bool { assert(false); return false; };
    Slot c = {itemById(MOB_CARD),mobs::Card{2,30}.data(),1};
    assert(destination(M_FARM,c,never) == SLOT_IN && !automated(M_FARM,SLOT_IN,c,never));
    for (int id : {BIO_FUEL,COAL_COKE}) {
        assert(destination(M_FARM,{itemById(id),0,5},never) == SLOT_SECOND);
        assert(automated(M_FARM,SLOT_SECOND,{itemById(id),0,5},never));
    }
    assert(destination(M_FARM,{itemById(SPEED_UPGRADE),0,1},never) == MENU_EXTRA_FIRST+UP_SPEED);
    assert(destination(M_FARM,{itemById(ENERGY_UPGRADE),0,1},never) == MENU_EXTRA_FIRST+UP_ENERGY);
    assert(destination(M_FARM,{itemById(MUFFLING_UPGRADE),0,1},never) < 0);
    Slot rod = {itemById(369),0,1};
    assert(destination(M_FARM,rod,never) < 0);        // Triangle never fills the Aim slot by accident
    for (int k = 0; k < MAX_EXTRA; ++k) assert(extra(M_FARM,k,rod,never) == (k == FILTER_FIRST));
}
static void run()
{
    cards();
    loot();
    machine();
    menu();
    stock.clear();
    printf("PASS  Mob Cards for %d mobs, ranks, aiming and skulls. Mob Farm fuel, power, full slots, network, saves and upgrades\n",mobs::COUNT);
}
}
