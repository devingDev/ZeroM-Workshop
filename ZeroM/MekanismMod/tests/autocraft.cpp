// Automatic crafting on simulated factories: real recipes, real planner,
// machines that take time, and storage that counts every item.
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <vector>
#include "../src/machines.h"
static void *itemById(int id) { return reinterpret_cast<void *>(intptr_t(id)); }
static void *ourItem(int id) { return itemById(id); }
static void *anyItem(int id) { return itemById(id); }
#include "../../common/include/item_index.h"
#include "../src/recipes.inc"
#include "../src/workshop_recipe_data.h"
#include "../src/autocraft.h"
using namespace autocraft;

static const WorkshopRecipes book = workshop_recipes::catalogue();
static Source sources[NUM_RECIPES + EXTRA_SOURCES];
static int nSources;
typedef std::pair<int,int> Item;
typedef std::map<Item,int> Stock;

struct Machine {
    int type;
    bool broken;
    int left, leftCount, route, batches, clock;
    int points[NUM_INF];
};
struct Order { std::vector<std::pair<Item,int>> parts; };

struct Factory {
    Planner p;
    Stock storage;
    std::vector<Machine> machines;
    int plans, worst;
    Factory() : p(), plans(0), worst(0) {}

    void order(const Order &o)
    {
        p.start(&book,sources,nSources);
        for (auto &part : o.parts) p.key(part.first.first,part.first.second);
        const bool ok = p.finish();
        assert(ok);
        for (int k = 0; k < p.nKeys; ++k) assert(p.keys[k].id < farm::FIRST_PRODUCE || p.keys[k].id >= farm::FIRST_SEED + farm::CROPS);
    }
    void ready(int16_t *out) const
    {
        for (int k = 0; k < p.nKeys; ++k) {
            auto it = storage.find({p.keys[k].id,p.keys[k].aux});
            out[k] = int16_t(it == storage.end() ? 0 : std::min(it->second,int(LOTS)));
        }
    }
    void plan(const Order &o)
    {
        ready(p.s.stock);
        std::fill(p.s.coming,p.s.coming+KEYS,0);
        std::fill(p.s.points,p.s.points+NUM_INF,0);
        p.connected = 0;
        for (auto &m : machines) {
            if (m.broken) continue;
            p.connected |= uint64_t(1) << m.type;
            const Route *r = m.batches ? &p.routes[m.route] : nullptr;
            if (r) p.s.coming[r->out] += m.batches * r->yield;
            p.holds(m.points,m.leftCount ? m.left : -1,m.leftCount,r ? r->inf : 0,r ? m.batches * r->points : 0);
        }
        p.survey();
        for (auto &part : o.parts) p.loose(p.find(part.first.first,part.first.second),part.second,0);
        ++plans;
        worst = std::max(worst,p.tries);
    }
    void spend(int k, int n)
    {
        int &have = storage[{p.keys[k].id,p.keys[k].aux}];
        assert(have >= n);
        have -= n;
    }
    // One second: tables, then every machine asks and works.
    bool second(const Order &o)
    {
        plan(o);
        bool moved = false;
        int16_t now[KEYS];
        ready(now);
        for (int i = 0; i < p.nRoutes; ++i) {
            const Route &r = p.routes[i];
            if (r.type != CARD) continue;
            int n = p.s.batches[i];
            for (int j = 0; j < r.inputs; ++j) n = std::min(n,now[r.in[j]] / r.n[j]);
            if (n <= 0) continue;
            for (int j = 0; j < r.inputs; ++j) { spend(r.in[j],n*r.n[j]); now[r.in[j]] -= n*r.n[j]; }
            storage[{p.keys[r.out].id,p.keys[r.out].aux}] += n * r.yield;
            p.s.batches[i] -= n;
            moved = true;
        }
        ready(now);
        for (auto &m : machines) {
            if (m.broken) continue;
            if (!m.batches) {
                Planner::Box box = {m.type,1,{0},m.leftCount ? m.left : -1,m.leftCount};
                box.share = std::count_if(machines.begin(),machines.end(),[&](const Machine &x){ return !x.broken && x.type == m.type; });
                std::copy(m.points,m.points+NUM_INF,box.points);
                auto f = p.feed(box,now);
                if (f.route < 0) {
                    if (p.stray(box)) {
                        storage[{p.keys[m.left].id,p.keys[m.left].aux}] += m.leftCount;
                        m.leftCount = 0;
                        moved = true;
                    }
                    continue;
                }
                const Route &r = p.routes[f.route];
                assert(f.batches > 0 && f.batches * r.n[0] <= STACK);
                spend(r.in[0],f.batches*r.n[0]);
                now[r.in[0]] -= f.batches*r.n[0];
                if (f.leftCount) {
                    assert(!m.leftCount || m.left == f.left);
                    spend(f.left,f.leftCount);
                    now[f.left] -= f.leftCount;
                    m.left = f.left;
                    m.leftCount += f.leftCount;
                    assert(m.leftCount <= STACK);
                }
                p.s.batches[f.route] -= f.batches;
                m.route = f.route;
                m.batches = f.batches;
                m.clock = 0;
                moved = true;
            } else moved = true;
            // Ten seconds per item, four at a time to keep the test short.
            if (++m.clock % 2) continue;
            const Route &r = p.routes[m.route];
            for (int k = 0; k < 4 && m.batches; ++k) {
                if (r.inf) {
                    while (m.points[r.inf] < r.points) {
                        assert(m.leftCount > 0);     // a machine never starts what it cannot finish
                        for (int j = 0; j < p.nInfusion; ++j) if (p.infusion[j].key == m.left) {
                            assert(p.infusion[j].inf == r.inf);
                            m.points[r.inf] += p.infusion[j].points;
                        }
                        --m.leftCount;
                    }
                    m.points[r.inf] -= r.points;
                }
                if (r.inputs > 1) { assert(m.left == r.in[1] && m.leftCount > 0); --m.leftCount; }
                storage[{p.keys[r.out].id,p.keys[r.out].aux}] += r.yield;
                --m.batches;
            }
        }
        return moved;
    }
    bool done(const Order &o) const
    {
        for (auto &part : o.parts) {
            auto it = storage.find(part.first);
            if (it == storage.end() || it->second < part.second) return false;
        }
        return true;
    }
};

static Machine machine(int type) { return {type,false,0,0,0,0,0,{0}}; }
static const int ALL[] = {M_ENRICH,M_CRUSH,M_SMELT,M_INFUSE,M_PURIFY,M_INJECT,M_DISSOLVE,M_WASH,M_CRYSTAL,M_PRC,M_OVEN};
static Order partsOf(int card, int times)
{
    Order o;
    RecipeList list = recipeList(&book.recipes[card]);
    for (int i = 0; i < list.size; ++i) {
        const auto &item = book.items[list.item[i]];
        o.parts.push_back({{item.id,item.aux},list.count[i]*times});
    }
    return o;
}
static const char *title(int card) { return book.items[book.recipes[card].output].name; }

// Start with nothing. Bring exactly what the order asks for, and nothing else.
static int fetch(Factory &f, const Order &o, const char *name, int limit)
{
    int asked = 0;
    for (int t = 0; !f.done(o); ++t) {
        if (t > limit) {
            printf("%s is stuck after %d s, asked %d times\n",name,t,asked);
            for (auto &i : f.storage) if (i.second) printf("  has %d:%d x%d\n",i.first.first,i.first.second,i.second);
            for (int k = 0; k < f.p.nKeys; ++k) if (f.p.s.missing[k]) printf("  misses %d:%d x%d\n",f.p.keys[k].id,f.p.keys[k].aux,f.p.s.missing[k]);
            for (int i = 0; i < f.p.nRoutes; ++i) if (f.p.s.batches[i]) printf("  plans type %d -> %d x%d\n",f.p.routes[i].type,f.p.keys[f.p.routes[i].out].id,f.p.s.batches[i]);
            abort();
        }
        if (f.second(o)) continue;
        assert(!f.p.s.noMachine);
        bool any = false;
        for (int k = 0; k < f.p.nKeys; ++k) if (f.p.s.missing[k]) {
            f.storage[{f.p.keys[k].id,f.p.keys[k].aux}] += f.p.s.missing[k];
            any = true;
        }
        ++asked;
        if (!any && !f.done(o)) t += 20;
    }
    return asked;
}

struct Rough { int orders, broken, stolen, machines, asked, worst; };
static void rough(int card, unsigned seed, Rough &sum)
{
    std::mt19937 rng(seed);
    auto pick = [&](int n) { return int(rng() % unsigned(n)); };
    static Factory f;
    f = Factory();
    for (int type : ALL) for (int n = pick(4); n > 0; --n) f.machines.push_back(machine(type));
    const Order o = partsOf(card,1+pick(3));
    f.order(o);
    for (int k = 0; k < f.p.nKeys; ++k) if (!pick(3)) f.storage[{f.p.keys[k].id,f.p.keys[k].aux}] = pick(pick(5) ? 6 : 200);
    // Leftovers from earlier work.
    for (auto &m : f.machines) if (m.type == M_INFUSE) {
        for (int i = 1; i < NUM_INF; ++i) m.points[i] = 10 * pick(8);
        if (f.p.nInfusion && pick(2)) { m.left = f.p.infusion[pick(f.p.nInfusion)].key; m.leftCount = 1+pick(5); }
    }
    int trouble = 6, idle = 0;
    for (int t = 0; !f.done(o); ++t) {
        if (t > 6000) { printf("%s seed %u:\n",title(card),seed); fetch(f,o,title(card),0); }
        if (trouble && !pick(40)) {
            --trouble;
            if (pick(2) && !f.machines.empty()) {        // broken, with everything in it
                f.machines.erase(f.machines.begin() + pick(int(f.machines.size())));
                ++sum.broken;
            } else for (auto &i : f.storage) if (!pick(4)) { i.second -= pick(i.second+1); ++sum.stolen; }
        }
        if (f.second(o)) { idle = 0; continue; }
        if (++idle < 3) continue;
        bool any = false;
        for (int type : ALL) if (f.p.s.noMachine >> type & 1) { f.machines.push_back(machine(type)); ++sum.machines; any = true; }
        for (int k = 0; k < f.p.nKeys; ++k) if (f.p.s.missing[k]) {
            f.storage[{f.p.keys[k].id,f.p.keys[k].aux}] += f.p.s.missing[k];
            ++sum.asked;
            any = true;
        }
        if (!any && !f.done(o) && idle > 6) {
            printf("%s seed %u: nothing to do and nothing to ask\n",title(card),seed);
            fetch(f,o,title(card),0);
        }
    }
    ++sum.orders;
    sum.worst = std::max(sum.worst,f.worst);
}

int main()
{
    setvbuf(stdout,nullptr,_IONBF,0);
    resolveRecipes();
    nSources = listSources(RECIPES,NUM_RECIPES,sources);
    int keys = 0, routes = 0, tries = 0, rounds = 0, cards = 0;
    for (int c = 0; c < book.recipeCount; ++c) for (int times : {1, 3}) {
        static Factory f;
        f = Factory();
        for (int type : ALL) f.machines.push_back(machine(type));
        const Order o = partsOf(c,times);
        f.order(o);
        keys = std::max(keys,f.p.nKeys);
        routes = std::max(routes,f.p.nRoutes);
        rounds = std::max(rounds,fetch(f,o,title(c),4000));
        tries = std::max(tries,f.worst);
        ++cards;
    }
    // Everything on the shopping list at once is really enough, whatever the order of events.
    for (int c = 0; c < book.recipeCount; ++c) {
        static Factory f;
        f = Factory();
        for (int type : ALL) f.machines.push_back(machine(type));
        const Order o = partsOf(c,4);
        f.order(o);
        f.plan(o);
        for (int k = 0; k < f.p.nKeys; ++k) if (f.p.s.missing[k]) f.storage[{f.p.keys[k].id,f.p.keys[k].aux}] = f.p.s.missing[k];
        const int asked = fetch(f,o,title(c),4000);
        if (asked) printf("%s asked %d times more\n",title(c),asked);
        assert(!asked);
    }
    printf("PASS  %d orders from nothing, up to %d items, %d ways, %d steps per plan, asked at most %d times\n",cards,keys,routes,tries,rounds);
    Rough sum = {};
    for (int c = 0; c < book.recipeCount; ++c) for (unsigned seed = 0; seed < 60; ++seed) rough(c,seed*131+c,sum);
    printf("PASS  %d rough orders: %d broken machines, %d thefts, %d machines and %d items asked for, %d steps per plan\n",
           sum.orders,sum.broken,sum.stolen,sum.machines,sum.asked,sum.worst);
}
