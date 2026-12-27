// Survival recipe planning. No game calls, allocations or ownership here.
// Every cost and output comes from the same grid that the player sees.
#pragma once
#include "../../common/include/workshop_recipes.h"
#include "../../common/include/pipez_api.h"

namespace quickCraft {
enum { SLOTS = 36, MAX_WRITES = 18 }; // at most 9 input and 9 output stacks
// Only input matching is loose, never output stacking.
static bool variants(const WorkshopRecipeItem &item) { return item.aux == WORKSHOP_ANY; }
struct Stack {
    int id, aux, count;
    bool tagged;
    bool operator==(const Stack &s) const {
        return id == s.id && aux == s.aux && count == s.count && tagged == s.tagged;
    }
    bool matches(const WorkshopRecipeItem &item) const {
        return id == item.id && aux == workshopAux(&item) && count > 0;
    }
    bool ingredient(const WorkshopRecipeItem &item) const {
        if (variants(item))
            return id == item.id && count > 0 && (workshopKinds(id) == 1 || unsigned(aux) < unsigned(workshopKinds(id)));
        return matches(item);
    }
};

// What stays behind in the grid: a full bucket gives the empty one back.
static int emptied(int id) { return id == 326 || id == 327 || id == 335 ? 325 : 0; }

struct Plan {
    BenchStatus status;
    BenchWord counts;
    int size;
    uint8_t slot[MAX_WRITES];
    Stack next[MAX_WRITES];
    int takes;
    PipeCraftItem take[9]; // exact keys, including the real plank and piston data
};

// Describe the footprint of a recipe in the native Minecraft menu only.
// Every journal recipe works from the player's bag.
static bool byHand(const WorkshopRecipe &card)
{
    int left = 3, top = 3, right = 0, bottom = 0, count = 0;
    for (int i = 0; i < 9; ++i) if (card.cells[i]) {
        ++count;
        if (i % 3 < left) left = i % 3;
        if (i % 3 > right) right = i % 3;
        if (i / 3 < top) top = i / 3;
        if (i / 3 > bottom) bottom = i / 3;
    }
    return count > 0 && count <= 4 && (card.shapeless || (right - left < 2 && bottom - top < 2));
}

// One quote covers a whole group. Plans only read it, since each checkmark
// means that one batch can be made from the same unspent supplies.
struct Stock {
    PipeCraftItem items[PIPE_CRAFT_KEYS];
    int size;

    bool includeKey(int id, int aux)
    {
        for (int k = 0; k < size; ++k)
            if (items[k].id == id && items[k].aux == aux) return true;
        if (size == PIPE_CRAFT_KEYS) return false;
        items[size++] = {id,aux,0};
        return true;
    }

    bool include(const WorkshopRecipes &book, int first, int last, bool logs = false)
    {
        size = 0;
        for (int i = first; i <= last; ++i) {
            const RecipeList rows = recipeList(&book.recipes[i]);
            for (int r = 0; r < rows.size; ++r) {
                if (rows.item[r] >= book.itemCount) return false;
                const auto &item = book.items[rows.item[r]];
                if (!item.id) return false;
                const bool any = variants(item);
                const int start = any ? 0 : item.aux, n = any ? workshopKinds(item.id) : 1;
                for (int aux = start; aux < start+n; ++aux)
                    if (!includeKey(item.id,aux)) return false;
            }
        }
        // Optional hints share the card's one storage walk. The crafting
        // ingredients always come first, even if the quote has little room.
        if (logs && size && size <= PIPE_CRAFT_KEYS-6)
            for (int i = 0; i < 6; ++i) includeKey(i < 4 ? 17 : 162,i % 4);
        return size > 0;
    }

    int reserve(Plan &p, const WorkshopRecipeItem &item, int need) const
    {
        int taken = 0;
        for (int i = 0; i < size && taken < need; ++i) {
            const auto &s = items[i];
            if (!Stack{s.id,s.aux,s.count,false}.ingredient(item)) continue;
            int k = 0;
            while (k < p.takes && (p.take[k].id != s.id || p.take[k].aux != s.aux)) ++k;
            int available = s.count - (k < p.takes ? p.take[k].count : 0);
            if (available <= 0) continue;
            int n = available < need-taken ? available : need-taken;
            if (k == p.takes) p.take[p.takes++] = {s.id,s.aux,n};
            else p.take[k].count += n;
            taken += n;
        }
        return taken;
    }

    void spent(const Plan &p)
    {
        for (int k = 0; k < p.takes; ++k)
            for (int i = 0; i < size; ++i)
                if (items[i].id == p.take[k].id && items[i].aux == p.take[k].aux) {
                    items[i].count -= p.take[k].count;
                    break;
                }
    }
};

static bool needsPlanks(const WorkshopRecipes &book, int index)
{
    for (int cell : book.recipes[index].cells) {
        const auto &item = book.items[cell];
        if (item.id == 5 && variants(item)) return true;
    }
    return false;
}

static BenchWord logChoice(int id, int aux)
{
    if (id == 17 && unsigned(aux) < 4) return BenchWord(1 + aux) << BENCH_WOOD;
    if (id == 162 && unsigned(aux) < 2) return BenchWord(5 + aux) << BENCH_WOOD;
    return 0;
}

static BenchWord nearbyWood(const Stack *bag, const Stock *stock)
{
    for (int i = 0; i < SLOTS; ++i)
        if (!bag[i].tagged && bag[i].count > 0)
            if (auto wood = logChoice(bag[i].id,bag[i].aux)) return wood;
    for (int i = 0; stock && i < stock->size; ++i)
        if (stock->items[i].count > 0)
            if (auto wood = logChoice(stock->items[i].id,stock->items[i].aux)) return wood;
    return 0;
}

// Drain the smallest stacks first. This can make a slot for the result
// even if every slot was occupied when the player opened the book.
static int smallest(const Stack *bag, const WorkshopRecipeItem &item)
{
    int best = -1;
    for (int i = 0; i < SLOTS; ++i) {
        const Stack &s = bag[i];
        if (s.tagged || !s.ingredient(item)) continue;
        if (best < 0 || s.count < bag[best].count ||
            (best < 9 && i >= 9 && s.count == bag[best].count)) best = i;
    }
    return best;
}

// Creative: as much of one item as fits, from nothing. Returns the amount.
static int gift(Plan &p, const WorkshopRecipeItem &out, int amount, const Stack *before, int limit)
{
    p.counts = 0;
    p.size = p.takes = 0;
    int left = amount;
    const int aux = workshopAux(&out);
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < SLOTS && left > 0 && p.size < MAX_WRITES; ++i) {
            const Stack &s = before[i];
            if (s.tagged || (pass == 0 ? !s.matches(out) : s.id || s.count)) continue;
            int n = limit - s.count < left ? limit - s.count : left;
            if (n <= 0) continue;
            p.slot[p.size] = (uint8_t)i;
            p.next[p.size++] = {out.id,aux,s.count + n,false};
            left -= n;
        }
    p.status = p.size ? BENCH_READY : BENCH_FULL;
    return amount - left;
}

// free: the parts count as there and stay where they are.
static void plan(Plan &p, const WorkshopRecipes &data, int index, const Stack *before,
                 int limit, const Stock *stock = nullptr, bool free = false)
{
    p.status = BENCH_ERROR;
    p.counts = 0;
    p.size = 0;
    p.takes = 0;
    if (!before || !data.recipes || !data.items || index < 0 || index >= data.recipeCount ||
        limit < 1 || limit > 64) return;
    const auto &card = data.recipes[index];
    if (!card.output || card.output >= data.itemCount || !card.amount || card.amount > 64) return;
    const auto &out = data.items[card.output];
    if (!out.id) return;
    RecipeList list = recipeList(&card);
    if (!list.size) return;
    int cost = 0;
    for (int i = 0; i < 9; ++i) cost += card.cells[i] != 0;
    Stack bag[SLOTS];
    for (int i = 0; i < SLOTS; ++i) bag[i] = before[i];
    bool missing = false, protectedItem = false;
    for (int r = 0; r < list.size; ++r) {
        if (list.item[r] >= data.itemCount) return;
        const auto &item = data.items[list.item[r]];
        if (!item.id) return;
        int need = list.count[r];
        cost -= need;
        if (free) {
            p.counts |= benchSupply(&list,r,need,0);
            continue;
        }
        while (need > 0) {
            int i = smallest(bag, item);
            if (i < 0) break;
            int n = bag[i].count < need ? bag[i].count : need;
            need -= n;
            bag[i].count -= n;
            if (!bag[i].count) bag[i] = emptied(item.id) ? Stack{emptied(item.id),0,1,false} : Stack{};
        }
        int stored = stock && need && !emptied(item.id) ? stock->reserve(p,item,need) : 0;
        need -= stored;
        p.counts |= benchSupply(&list,r,list.count[r]-need,stored);
        if (need) {
            missing = true;
            for (const auto &s : bag)
                if (s.tagged && s.ingredient(item)) protectedItem = true;
        }
    }
    if (cost) return; // refuse an incomplete list if a future card exceeds five materials
    if (missing) {
        p.status = protectedItem ? BENCH_PROTECTED : stock ? BENCH_MISSING_STORAGE : BENCH_MISSING;
        return;
    }
    int remain = card.amount;
    for (int pass = 0; pass < 2 && remain; ++pass)
        for (auto &s : bag) {
            if (!remain) break;
            if (s.tagged || (pass == 0 ? !s.matches(out) : s.id || s.count)) continue;
            int room = limit - s.count;
            if (room <= 0) continue;
            int n = remain < room ? remain : room;
            s = {out.id,workshopAux(&out),s.count + n,false};
            remain -= n;
        }
    if (remain) { p.status = BENCH_FULL; return; }
    for (int i = 0; i < SLOTS; ++i) if (!(bag[i] == before[i])) {
        if (p.size >= MAX_WRITES) { p.size = 0; return; }
        p.slot[p.size] = (uint8_t)i;
        p.next[p.size++] = bag[i];
    }
    if (p.size) p.status = p.takes ? BENCH_STORAGE : BENCH_READY;
}

// Stage every replacement and hold the original references before the first
// write. One server tick owns the transaction, including any rollback.
template<class Bag> struct Delivery {
    const Plan &p;
    const Stack *before;
    Bag &inventory;

    static int apply(void *context)
    {
        auto &d = *static_cast<Delivery *>(context);
        const auto &p = d.p;
        for (int i = 0; i < p.size; ++i) {
            if (d.inventory.write(i,p.slot[i],p.next[i])) continue;
            bool ok = true;
            for (int j = i; j >= 0; --j)
                if (!d.inventory.restore(j,p.slot[j],d.before[p.slot[j]])) ok = false;
            d.inventory.changed();
            return ok ? 0 : -1;
        }
        d.inventory.changed();
        return 1;
    }
};

template<class Bag>
static BenchStatus commit(const Plan &p, const Stack *before, Bag &inventory,
                          const PipezStorageApi *api = nullptr, void *level = nullptr,
                          const int *controller = nullptr)
{
    if (!benchReady(p.status)) return p.status;
    if (p.size <= 0 || p.size > MAX_WRITES || p.takes < 0 || p.takes > 9 ||
        bool(p.takes) != (p.status == BENCH_STORAGE)) return BENCH_ERROR;
    if (p.takes && (!api || api->version < 6 || !api->craftSpend || !level || !controller))
        return BENCH_RETRY;
    for (int i = 0; i < p.size; ++i)
        if (!inventory.stage(i,p.slot[i],before[p.slot[i]],p.next[i])) return BENCH_RETRY;
    Delivery<Bag> d = {p,before,inventory};
    int result = p.takes ? api->craftSpend(level,controller,p.take,p.takes,d.apply,&d) : d.apply(&d);
    if (result != 1) return result == 0 ? BENCH_RETRY : BENCH_ERROR;
    return p.takes ? BENCH_MADE_STORAGE : BENCH_MADE;
}
} // namespace quickCraft
