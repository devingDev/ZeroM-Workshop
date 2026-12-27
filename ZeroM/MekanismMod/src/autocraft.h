// Automatic crafting. An order is a list of parts that must lie in storage.
// Once a second the planner works backwards from it to the machines on the
// same network, and each machine asks for its share when it is empty. Every
// plan starts from what is really there, so a broken machine, a full chest or
// a player who takes something out needs no special care. No game calls here.
#pragma once
#include "../../common/include/workshop_recipes.h"
#include "machines.h"

namespace autocraft {
enum { KEYS = 88, ROUTES = 104, INPUTS = RECIPE_KINDS, FUELS_MAX = 10, DEPTH = 14, TRIES = 1200, CARD = -2, STACK = 64, LOTS = 30000 };

struct Key {
    int id, aux;
    uint8_t book;       // catalogue item, or 0
    bool made;          // the journal says how to make it. Anything else is gathered
    int8_t station;     // the machine it names, CARD, or -1
};
struct Route {
    int8_t type;        // machine, or CARD: storage puts the parts together
    uint8_t inputs, yield, inf, points, rank;
    int16_t out, card;
    uint8_t in[INPUTS], n[INPUTS];
    bool spare;         // only from stock that is there, see backwards()
};
struct InfusionItem { uint8_t key, inf; int16_t points; bool rich; };

// One machine step as the machines themselves know it.
struct Source { int type, id, aux, count, id2, outId, outAux, yield, inf, points; };

struct State {
    int16_t stock[KEYS], coming[KEYS], missing[KEYS], batches[ROUTES];
    int points[NUM_INF];
    uint8_t plain;          // infusion types that may use raw material
    uint64_t noMachine;
};

static inline int least(int a, int b) { return a < b ? a : b; }
static inline int portions(int need, int size) { return (need + size - 1) / size; }

// An ingot back into dust. Good for spare stock, no way to plan on.
static bool backwards(const Source &s)
{
    return s.type == M_CRUSH && (s.outId == IRON_DUST || s.outId == GOLD_DUST || s.outId == OSMIUM_DUST || s.outId == STEEL_DUST) &&
           s.outId != s.id && !(s.id >= IRON_CLUMP && s.id <= OSMIUM_CRYSTAL);
}

// Orders never grind up the Kitchen's crops for fuel. There is always wheat.
static bool forCooking(const Source &s) { return (s.id >= farm::FIRST_PRODUCE && s.id < farm::FIRST_SEED + farm::CROPS) || s.id == fruits::BLOCK + 0x300; }

// Metal chains with gas come after the simple ones, tables last.
static int rankOf(const Source &s)
{
    if (s.id == IRON_DIRTY_DUST || s.id == GOLD_DIRTY_DUST || s.id == OSMIUM_DIRTY_DUST) return 3;
    if (chemical(s.type)) return s.id < FIRST_ITEM ? 2 : 3;
    // Ore without the doubling, coke for steel.
    if (backwards(s)) return 1;
    if (s.type == M_SMELT && s.id < FIRST_ITEM) return 1;
    if (s.outId == BIO_FUEL && (s.id == 260 || s.id == CARROT || s.id == POTATO || s.id == BEETROOT || s.id == MELON_SLICE)) return 1; // food last
    return s.type == M_OVEN && s.id2 ? 1 : 0;
}

struct Planner {
    const WorkshopRecipes *data;
    const Source *sources;
    int nSources;
    Key keys[KEYS];
    Route routes[ROUTES];
    InfusionItem infusion[FUELS_MAX];
    int nKeys, nRoutes, nInfusion;
    int16_t first[KEYS+1];
    bool full;                      // the order reaches further than the tables

    State s;
    uint64_t connected;             // machine types on the network
    bool possible[KEYS], buildable[KEYS], active[KEYS];
    int tries;
    State saved[3][DEPTH];

    int find(int id, int aux) const
    {
        for (int i = 0; i < nKeys; ++i) if (keys[i].id == id && keys[i].aux == aux) return i;
        return -1;
    }
    int key(int id, int aux)
    {
        int i = find(id,aux);
        if (i >= 0) return i;
        if (nKeys == KEYS) { full = true; return 0; }
        Key &k = keys[nKeys];
        k = {id,aux,0,false,-1};
        for (int b = 1; b < data->itemCount; ++b) if (data->items[b].id == id && data->items[b].aux == aux) {
            k.book = uint8_t(b);
            const WorkshopProcess *p = recipeProcess(data,b);
            const char *hint = data->items[b].hint;
            // A Cloche, a reactor and a barrel work on their own. Ask for what they make.
            if (p) for (int i = 0, type = stationOf(p->machine); i < nSources; ++i) if (sources[i].type == type) k.station = int8_t(type);
            if (!p && recipeMaker(data,b,-1,-1) >= 0 && !(hint && *hint)) k.station = CARD;
            k.made = k.station != -1;
            break;
        }
        return nKeys++;
    }
    int stationOf(int item) const
    {
        const auto &m = data->items[item];
        if (m.id == ORE_ITEM_ID && m.aux == V_OVEN_BRICK) return M_OVEN;
        int type = (m.id - MACHINE_ITEM_ID) * 16 + m.aux;
        return type >= 0 && type < NUM_MACHINES ? type : -1;
    }
    Route *route()
    {
        if (nRoutes == ROUTES) { full = true; return nullptr; }
        return &routes[nRoutes++];
    }

    // Everything the order can reach. Once per order, not per plan.
    void start(const WorkshopRecipes *book, const Source *steps, int n)
    {
        data = book;
        sources = steps;
        nSources = n;
        nKeys = nRoutes = nInfusion = 0;
        full = false;
    }
    void useInfusion(int inf)
    {
        for (int i = 0; i < nInfusion; ++i) if (infusion[i].inf == inf) return;
        static const struct { int id, aux, inf, points; } items[] = {   // the ones machines pull by themselves
            {ENRICHED_CARBON,0,INF_CARBON,80}, {COAL_COKE,0,INF_CARBON,40}, {COAL,0,INF_CARBON,10}, {COAL,1,INF_CARBON,10},
            {ENRICHED_REDSTONE,0,INF_REDSTONE,80}, {REDSTONE,0,INF_REDSTONE,10},
            {ENRICHED_DIAMOND,0,INF_DIAMOND,80}, {DIAMOND,0,INF_DIAMOND,10}};
        for (const auto &m : items)
            if (m.inf == inf && nInfusion < FUELS_MAX)
                infusion[nInfusion++] = {uint8_t(key(m.id,m.aux)),uint8_t(inf),int16_t(m.points),m.points == 80};
    }
    void expand(int k)
    {
        const Key want = keys[k];
        first[k] = int16_t(nRoutes);
        for (int rank = 0; rank < 4; ++rank)
            for (int i = 0; i < nSources; ++i) {
                const Source &src = sources[i];
                if (src.outId != want.id || src.outAux != want.aux || rankOf(src) != rank || forCooking(src)) continue;
                Route *r = route();
                if (!r) return;
                *r = {int8_t(src.type),1,uint8_t(src.yield),uint8_t(src.inf),uint8_t(src.points),uint8_t(rank),int16_t(k),-1,{0},{0},backwards(src)};
                r->in[0] = uint8_t(key(src.id,src.aux < 0 ? 0 : src.aux));
                r->n[0] = uint8_t(src.count);
                if (src.id2) { r->in[1] = uint8_t(key(src.id2,0)); r->n[1] = 1; r->inputs = 2; }
                if (src.inf) useInfusion(src.inf);
            }
        for (int c = 0; want.book && c < data->ownCount; ++c) {
            const WorkshopRecipe &card = data->recipes[c];
            if (card.output != want.book || !card.amount) continue;
            Route *r = route();
            if (!r) return;
            RecipeList list = recipeList(&card);
            *r = {CARD,uint8_t(list.size),card.amount,0,0,4,int16_t(k),int16_t(c),{0},{0},false};
            for (int i = 0; i < list.size; ++i) {
                const auto &item = data->items[list.item[i]];
                r->in[i] = uint8_t(key(item.id,item.aux));
                r->n[i] = list.count[i];
            }
        }
    }
    bool finish()
    {
        for (int k = 0; k < nKeys && !full; ++k) expand(k);
        first[nKeys] = int16_t(nRoutes);
        return !full;
    }

    // ---- one plan ----
    // The caller has filled stock, coming, points and connected.
    bool has(int type) const { return type == CARD || (type >= 0 && (connected >> type & 1)); }
    bool infusible(const Route &r, const bool *known) const
    {
        if (!r.inf || (known == possible && s.points[r.inf] > 0)) return true;
        for (int i = 0; i < nInfusion; ++i) if (infusion[i].inf == r.inf && known[infusion[i].key]) return true;
        return false;
    }
    bool open(const Route &r, const bool *known) const
    {
        if (!has(r.type) || !infusible(r,known) || (known == buildable && r.spare)) return false;
        for (int i = 0; i < r.inputs; ++i) if (!known[r.in[i]]) return false;
        return true;
    }
    void spread(bool *known)
    {
        for (bool more = true; more;) {
            more = false;
            for (int i = 0; i < nRoutes; ++i)
                if (!known[routes[i].out] && open(routes[i],known)) more = known[routes[i].out] = true;
        }
    }
    // What an Infuser holds already. A dose is 10 or 20 points: ten in one
    // machine and ten in another do not add up to one.
    void holds(const int *points, int left, int count, int inf, int need)
    {
        for (int i = INF_CARBON; i < NUM_INF; ++i) {
            int n = points[i];
            for (int j = 0; j < nInfusion; ++j) if (infusion[j].key == left && infusion[j].inf == i) n += count * infusion[j].points;
            if (i == inf) n -= need;                // spoken for by the batch inside
            if (n > 0) s.points[i] += n / 20 * 20;
        }
    }
    void survey()
    {
        tries = 0;
        for (int i = 0; i < nRoutes; ++i) s.batches[i] = 0;
        s.plain = 0;
        s.noMachine = 0;
        for (int k = 0; k < nKeys; ++k) {
            s.missing[k] = 0;
            active[k] = false;
            possible[k] = s.stock[k] > 0 || s.coming[k] > 0;
            buildable[k] = !keys[k].made;
        }
        spread(possible);
        spread(buildable);
    }

    static int grab(int16_t &pile, int n)
    {
        int k = least(pile,n);
        pile = int16_t(pile - k);
        return k;
    }
    static void put(int16_t &pile, int n) { pile = int16_t(least(pile + n,LOTS)); }

    // Infusion material for a batch. A raw piece is worth a tenth of an enriched one or less.
    int soak(int inf, int need, bool rich)
    {
        for (int i = 0; i < nInfusion && need > 0; ++i) {
            const auto &m = infusion[i];
            if (m.inf != inf || m.rich != rich) continue;
            need -= grab(s.stock[m.key],portions(need,m.points)) * m.points;
            if (need > 0) need -= grab(s.coming[m.key],portions(need,m.points)) * m.points;
        }
        return need;
    }
    bool infuse(int inf, int need, int depth)
    {
        int k = least(need,s.points[inf]);
        s.points[inf] -= k;
        need = soak(inf,need-k,true);
        if (need > 0) {
            int best = 0;                          // raw material on its own is as good for a small job
            for (int i = 0; i < nInfusion; ++i)
                if (infusion[i].inf == inf && !infusion[i].rich && s.stock[infusion[i].key] > 0 && infusion[i].points > best)
                    best = infusion[i].points;
            for (int i = 0; i < nInfusion && need > 0; ++i) {
                const auto &m = infusion[i];
                if (m.inf != inf || !m.rich || !possible[m.key] || (best && portions(need,m.points) >= portions(need,best))) continue;
                State &before = saved[1][depth-1];
                before = s;
                int n = portions(need,m.points);
                if (strict(m.key,n,depth)) need -= n * m.points;
                else s = before;
            }
        }
        if (need > 0) {
            s.plain |= uint8_t(1u << inf);
            need = soak(inf,need,false);
        }
        for (int i = 0; i < nInfusion && need > 0; ++i) {
            const auto &m = infusion[i];
            if (m.inf != inf || m.rich || !possible[m.key]) continue;
            State &before = saved[1][depth-1];
            before = s;
            int n = portions(need,m.points);
            if (strict(m.key,n,depth)) need -= n * m.points;
            else s = before;
        }
        if (need > 0) return false;
        s.points[inf] -= need;
        return true;
    }
    bool run(const Route &r, int batches, int depth)
    {
        for (int i = 0; i < r.inputs; ++i) if (!strict(r.in[i],r.n[i]*batches,depth)) return false;
        if (r.inf && !infuse(r.inf,r.points*batches,depth)) return false;
        put(s.batches[&r-routes],batches);
        return true;
    }
    // Plan n of an item completely, or return false with the state in pieces.
    bool strict(int k, int n, int depth)
    {
        n -= grab(s.stock[k],n);
        n -= grab(s.coming[k],n);
        if (n <= 0) return true;
        if (depth >= DEPTH || active[k] || !possible[k] || ++tries > TRIES) return false;
        active[k] = true;
        State &before = saved[0][depth];
        for (int i = first[k]; i < first[k+1] && n > 0; ++i) {
            const Route &r = routes[i];
            if (!open(r,possible)) continue;
            // Not enough for all of it? This way as far as it goes, then the next.
            for (int b = portions(n,r.yield); b > 0 && n > 0;) {
                before = s;
                if (run(r,b,depth+1)) {
                    n -= b * r.yield;
                    if (n > 0) b = least(b,portions(n,r.yield));
                } else {
                    s = before;
                    b /= 2;
                }
            }
        }
        active[k] = false;
        if (n > 0) return false;
        put(s.coming[k],-n);
        return true;
    }
    // The same for an order that lacks something. Do what can be done and
    // write down what a player has to bring.
    void loose(int k, int n, int depth)
    {
        n -= grab(s.stock[k],n);
        n -= grab(s.coming[k],n);
        if (n <= 0) return;
        if (depth >= DEPTH || active[k]) { put(s.missing[k],n); return; }
        State &before = saved[2][depth];
        before = s;
        if (strict(k,n,depth)) return;
        s = before;
        const Route *way = nullptr;
        if (keys[k].made) {
            for (int i = first[k]; i < first[k+1] && !way; ++i) if (open(routes[i],buildable)) way = &routes[i];
            for (int i = first[k]; i < first[k+1] && !way; ++i) if (routes[i].type == keys[k].station) way = &routes[i];
            if (!way && keys[k].station >= 0 && !has(keys[k].station)) { s.noMachine |= uint64_t(1) << keys[k].station; return; }
        }
        if (!way) { put(s.missing[k],n); return; }
        if (!has(way->type)) { s.noMachine |= uint64_t(1) << way->type; return; }
        active[k] = true;
        int batches = portions(n,way->yield);
        for (int i = 0; i < way->inputs; ++i) loose(way->in[i],way->n[i]*batches,depth+1);
        if (way->inf) {
            State &pure = saved[2][depth];
            pure = s;
            if (!infuse(way->inf,way->points*batches,depth+1)) {
                s = pure;
                s.plain |= uint8_t(1u << way->inf);
                for (int i = 0; i < nInfusion; ++i)     // ask for the plain material that is easiest to find
                    if (infusion[i].inf == way->inf && !infusion[i].rich && !keys[infusion[i].key].made) {
                        put(s.missing[infusion[i].key],portions(way->points*batches,infusion[i].points));
                        break;
                    }
            }
        }
        put(s.batches[way-routes],batches);
        put(s.coming[k],batches*way->yield-n);
        active[k] = false;
    }

    // ---- handing out the work ----
    struct Box {            // a machine that can take something
        int type, share;    // how many machines divide the work
        int points[NUM_INF];
        int left, leftCount;    // what lies in the second slot: key or -1
    };
    struct Feed { int route, batches, left, leftCount; };

    // ready: what really lies in storage now, less what was handed out since.
    Feed feed(const Box &box, const int16_t *ready) const
    {
        for (int i = 0; i < nRoutes; ++i) {
            const Route &r = routes[i];
            if (r.type != box.type || s.batches[i] <= 0) continue;
            int n = least(portions(s.batches[i],box.share > 0 ? box.share : 1),STACK / r.n[0]);
            n = least(n,ready[r.in[0]] / r.n[0]);
            if (n <= 0) continue;
            if (r.inputs > 1) {
                int there = box.left == r.in[1] ? box.leftCount : 0;
                n = least(n,there + ready[r.in[1]]);
                if (n > 0) return {i,n,r.in[1],n > there ? n - there : 0};
                continue;
            }
            if (!r.inf) return {i,n,-1,0};
            int have = box.points[r.inf], bring = -1, each = 0;
            for (int j = 0; j < nInfusion; ++j) {
                const auto &m = infusion[j];
                if (m.inf != r.inf) continue;
                if (box.left == m.key) have += box.leftCount * m.points;
                if (bring < 0 && ready[m.key] > 0 && (m.rich || (s.plain >> r.inf & 1)) && (box.left < 0 || box.left == m.key)) {
                    bring = m.key;
                    each = m.points;
                }
            }
            int count = 0;
            if (have < n * r.points && bring >= 0) {
                int room = STACK - (box.left == bring ? box.leftCount : 0);
                count = least(least(portions(n * r.points - have,each),ready[bring]),room);
            }
            n = least(n,(have + count * each) / r.points);
            if (n > 0) return {i,n,count ? bring : -1,count};
        }
        return {-1,0,-1,0};
    }
    // Nothing to hand out, although there is work: whatever lies in the second
    // slot does not help. Back to storage with it, where the next plan counts it.
    bool stray(const Box &box) const { return box.left >= 0 && wanted(box.type); }
    // Something for this machine is planned, even if its parts are not there yet.
    bool wanted(int type) const
    {
        for (int i = 0; i < nRoutes; ++i) if (routes[i].type == type && s.batches[i] > 0) return true;
        return false;
    }
};

// The machine recipes, plus the four jobs that are written out in code and
// the furnace recipes the parts need.
enum { EXTRA_SOURCES = 8 };
template<class Recipe>
static int listSources(const Recipe *recipes, int n, Source *out)
{
    int k = 0;
    for (int i = 0; i < n; ++i) {
        const auto &r = recipes[i];
        out[k++] = {r.type,r.inId,r.inAux,1,0,r.outId,r.outAux,r.outCount,r.inf,r.infAmount};
    }
    static const Source more[EXTRA_SOURCES] = {
        {M_OVEN,COAL,0,1,0,COAL_COKE,0,1,0,0}, {M_OVEN,IRON_INGOT,0,1,COAL_COKE,STEEL_INGOT,0,1,0,0},
        {M_PRC,BIO_FUEL,0,2,0,SUBSTRATE,0,1,0,0},
        {M_SMELT,IRON_ORE,0,1,0,IRON_INGOT,0,1,0,0}, {M_SMELT,GOLD_ORE,0,1,0,GOLD_INGOT,0,1,0,0},
        {M_SMELT,ORE_ITEM_ID,V_ORE,1,0,OSMIUM_INGOT,0,1,0,0},
        {M_SMELT,SAND,0,1,0,GLASS,0,1,0,0}, {M_SMELT,COBBLESTONE,0,1,0,STONE,0,1,0,0}};
    for (const auto &s : more) out[k++] = s;
    return k;
}
} // namespace autocraft
