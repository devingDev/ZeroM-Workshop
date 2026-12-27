// One press on Square does the next step of the current craft at the machine
// in view: put ingredients in, or take the product out. Pure rules: no game
// calls. The server asks for an offer, shows it, and asks again on the press.
#pragma once
#include "../../common/include/workshop_recipes.h"

namespace machineLoad {
enum { DEPTH = 4, KEYS = 48, STACK = 64 };

// Slots hold a catalogue item, OTHER for anything else, or 0 when empty.
enum { OTHER = 65535 };
struct Cell { int item, count; };
struct Machine {
    int card;        // catalogue item of the machine
    Cell in, left, out;
    int charged;     // batches the infusion tank already covers
    bool busy;       // working right now
};

// What the bag and the storage hold together, for the items on the way.
struct Supplies {
    uint16_t item[KEYS];
    int count[KEYS];
    int size;
    int *find(int i)
    {
        for (int k = 0; k < size; ++k) if (item[k] == i) return count+k;
        return nullptr;
    }
    bool add(int i)
    {
        if (!i || find(i)) return true;
        if (size == KEYS) return false;
        item[size] = uint16_t(i);
        count[size++] = 0;
        return true;
    }
    int have(int i) { int *n = find(i); return n ? *n : 0; }
};

struct Step { const WorkshopProcess *p; int need; };

// First pass: list everything that can matter for an item. The same walk as
// next(), without asking for amounts.
static void collect(const WorkshopRecipes &data, int item, int depth, Supplies &s)
{
    if (!s.add(item)) return;
    const WorkshopProcess *p = recipeProcess(&data,item);
    if (p) {
        s.add(p->layout.extra);
        for (int i = 0; i < processRows(&data,p); ++i) {
            if (depth) collect(data,p->inputs[i].item,depth-1,s);
            else s.add(p->inputs[i].item);
        }
        return;
    }
    int source = depth ? recipeMaker(&data,item,-1,-1) : -1;
    if (source < 0) return;
    RecipeList list = recipeList(&data.recipes[source]);
    for (int i = 0; i < list.size; ++i) collect(data,list.item[i],depth-1,s);
}

// The step this machine can do on the way to `need` more of an item. Parts
// that are already there need no work.
static Step next(const WorkshopRecipes &data, int item, int need, int machine, int depth, Supplies &s)
{
    if (need <= 0) return {nullptr,0};
    const WorkshopProcess *p = recipeProcess(&data,item);
    if (p) {
        if (p->machine == machine) return {p,need};
        int batches = processBatches(p,need,0);
        for (int i = 0; depth && i < processRows(&data,p); ++i) {
            const auto &in = p->inputs[i];
            Step step = next(data,in.item,processCost(&in,batches)-s.have(in.item),machine,depth-1,s);
            if (step.p) return step;
        }
        return {nullptr,0};
    }
    int source = depth ? recipeMaker(&data,item,-1,-1) : -1;
    if (source < 0) return {nullptr,0};
    const auto &card = data.recipes[source];
    int batches = (need + card.amount - 1) / card.amount;
    RecipeList list = recipeList(&card);
    for (int i = 0; i < list.size; ++i) {
        Step step = next(data,list.item[i],list.count[i]*batches-s.have(list.item[i]),machine,depth-1,s);
        if (step.p) return step;
    }
    return {nullptr,0};
}

static int least(int a, int b) { return a < b ? a : b; }

// How much of an item fits and is there, up to `want` in the slot.
static int portion(const Cell &slot, int item, int want, int have)
{
    if (!item || (slot.count && slot.item != item)) return 0;
    int n = least(least(want,STACK) - slot.count, have);
    return n > 0 ? n : 0;
}

static uint32_t add(int centre, int n, int left, int m)
{
    return n || m ? loadOffer(LOAD_ADD,n ? centre : 0,n,m ? left : 0,m) : 0;
}

// coal and coke are only used by the Coke Oven, which needs its own product
// back on the left before it takes the iron.
static uint32_t offer(const WorkshopRecipes &data, const Step &step, const Machine &m, Supplies &s, int room)
{
    const WorkshopProcess *p = step.p;
    // A reactor wants its water first. Leave that order to the player.
    if (!p || step.need <= 0 || p->layout.face == FACE_REACTOR) return 0;
    if (m.out.count && m.out.item == p->product) {
        // One press for the whole batch, unless the machine has stopped.
        if (m.busy && m.in.count && m.out.count < step.need) return 0;
        int n = least(m.out.count,room);
        return n > 0 ? loadOffer(LOAD_TAKE,m.out.item,n,0,0) : 0;
    }
    int centre = p->inputs[0].item, batches = processBatches(p,step.need,0);
    if (p->layout.face == FACE_COKE && p->layout.extra) {
        int coal = centre, iron = p->inputs[1].item, coke = p->layout.extra;
        if (m.in.count && m.in.item != iron) return 0;          // still baking
        int spare = s.have(coke) + (m.out.item == coke ? m.out.count : 0);
        int more = portion(m.left,coke,step.need,spare);
        int ready = (m.left.item == coke ? m.left.count : 0) + more;
        if (ready) return more || !m.in.count ? add(iron,portion(m.in,iron,least(step.need,ready),s.have(iron)),coke,more) : 0;
        return m.in.count ? 0 : add(coal,portion(m.in,coal,step.need,s.have(coal)),0,0);
    }
    if (m.out.count && m.out.item != p->layout.extra) return 0;  // another product blocks the way
    // Steel Dust: a half finished ingot goes through once more.
    int half = p->layout.face == FACE_CARBON ? p->layout.extra : 0;
    if (half) {
        int spare = s.have(half) + (m.out.item == half ? m.out.count : 0);
        if (spare && (!m.in.count || m.in.item == half)) {
            int left = p->inputs[1].item;
            int m2 = portion(m.left,left,processCost(&p->inputs[1],batches),m.charged >= step.need ? 0 : s.have(left));
            int n = portion(m.in,half,step.need,spare);
            return add(half,n,left,m2);
        }
        if (m.in.item == half) return 0;
    }
    if (!data.items[centre].id) return 0;                       // gas or water only
    int n = portion(m.in,centre,processCost(&p->inputs[0],batches),s.have(centre));
    int left = p->inputs[1].item, k = 0;
    if (left && data.items[left].id && m.charged < batches)
        k = portion(m.left,left,processCost(&p->inputs[1],batches-m.charged),s.have(left));
    return add(centre,n,left,k);
}
} // namespace machineLoad
