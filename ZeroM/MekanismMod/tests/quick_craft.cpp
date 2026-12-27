#include "../src/workshop_recipe_data.h"
#include "../src/quick_craft.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <map>
#include <utility>
using namespace quickCraft;
static const WorkshopRecipes book = workshop_recipes::catalogue();
using Inventory = std::array<Stack,SLOTS>;
using Counts = std::map<std::pair<int,int>,int>;

struct TestBag {
    Inventory bag, originals;
    int failStage, failWrite, writes = 0, dirty = 0;
    TestBag(const Inventory &inv, int prep = -1, int fail = -1)
        : bag(inv), originals(inv), failStage(prep), failWrite(fail) {}
    bool stage(int i, int slot, Stack before, Stack next) {
        assert(!writes && before == bag[slot] && !before.tagged && !next.tagged);
        return i != failStage;
    }
    bool write(int i, int slot, Stack next) {
        ++writes;
        bag[slot] = next; // fail after writing to exercise the full rollback
        return i != failWrite;
    }
    bool restore(int, int slot, Stack before) {
        assert(before == originals[slot]);
        bag[slot] = before;
        return true;
    }
    void changed() { ++dirty; }
};

static Counts totals(const Inventory &bag)
{
    Counts result;
    for (const auto &s : bag) if (s.count)
        result[{s.id,s.aux}] += s.count;
    return result;
}

static int tests, faults, hand, inputs, rolls;
static Stack part(int item, int n)
{
    return {book.items[item].id,workshopAux(&book.items[item]),n,false};
}
static void expectNoCraft(const Inventory &v, int index, BenchStatus expected)
{
    Plan p = {};
    plan(p,book,index,v.data(),64);
    TestBag test(v);
    assert(p.status == expected && commit(p,v.data(),test) == expected);
    assert(!test.writes && !test.dirty && test.bag == v);
    ++tests;
}
static Inventory expectCraft(const Inventory &v, int index, int limit)
{
    const auto &card = book.recipes[index];
    const auto &out = book.items[card.output];
    Plan p = {};
    plan(p,book,index,v.data(),limit);
    assert(p.status == BENCH_READY);
    RecipeList list = recipeList(&card);
    BenchWord reply = benchResult(index,p.status) | p.counts;
    assert(benchStatus(reply,index) == p.status && benchStatus(reply,index+1) == BENCH_NONE);
    for (int i = 0; i < list.size; ++i) assert(benchFilled(reply,&list,i) == list.count[i]);
    for (int i = 0; i < p.size; ++i) {
        TestBag allocation(v,i), reject(v,-1,i);
        assert(commit(p,v.data(),allocation) == BENCH_RETRY && allocation.bag == v && !allocation.writes);
        assert(commit(p,v.data(),reject) == BENCH_RETRY && reject.bag == v && reject.dirty == 1);
        faults += 2;
    }
    TestBag test(v);
    assert(commit(p,v.data(),test) == BENCH_MADE && test.dirty == 1);
    auto counts = totals(v);
    for (int item : card.cells) if (item) {
        auto k = std::make_pair(book.items[item].id,workshopAux(&book.items[item]));
        assert(counts[k] > 0);
        if (!--counts[k]) counts.erase(k);
    }
    counts[{out.id,workshopAux(&out)}] += card.amount;
    assert(counts == totals(test.bag));
    for (int i = 0; i < SLOTS; ++i) {
        if (v[i].tagged) assert(v[i] == test.bag[i]);
        if (test.bag[i].matches(out)) assert(test.bag[i].count <= limit);
    }
    ++tests;
    return test.bag;
}

static void recipe(int i)
{
    const auto &card = book.recipes[i];
    RecipeList costs = recipeList(&card);
    Inventory v = {};
    for (int r = 0; r < costs.size; ++r) v[r] = part(costs.item[r],costs.count[r]);
    if (byHand(card)) ++hand;
    auto result = expectCraft(v,i,card.amount == 1 ? 1 : 64);
    expectNoCraft(result,i,BENCH_MISSING);
    for (int r = 0; r < costs.size; ++r) {
        ++inputs;
        auto tmp = v;
        tmp[r].tagged = true;
        expectNoCraft(tmp,i,BENCH_PROTECTED);
        tmp[29] = v[r]; // never consume the named stack, even if it's first
        expectCraft(tmp,i,64);
        tmp = v;
        // Every wood and every piston facing is a valid ingredient.
        if (!variants(book.items[costs.item[r]])) {
            ++tmp[r].aux;
            expectNoCraft(tmp,i,BENCH_MISSING);
        }
        tmp = v;
        if (!--tmp[r].count) tmp[r] = {};
        expectNoCraft(tmp,i,BENCH_MISSING);
    }
    Inventory full;
    full.fill({1,0,64,false});
    for (int r = 0; r < costs.size; ++r) full[r] = part(costs.item[r],costs.count[r]+1);
    expectNoCraft(full,i,BENCH_FULL);
    full[31] = part(card.output,64);
    expectNoCraft(full,i,BENCH_FULL);
    full[31].count -= card.amount;
    expectCraft(full,i,64);
    if (card.amount > 1) {
        ++full[31].count;
        expectNoCraft(full,i,BENCH_FULL);
        full[32] = part(card.output,63);
        expectCraft(full,i,64);
    }
    full[31] = part(costs.item[0],1); // free exactly one slot by using the small stack
    expectCraft(full,i,64);
    Inventory scattered = {};
    int slot = 0;
    for (auto item : card.cells) if (item) scattered[slot++] = part(item,1);
    for (int n = 0; n < SLOTS; ++n) {
        expectCraft(scattered,i,64);
        std::rotate(scattered.begin(),scattered.begin()+1,scattered.end());
        ++rolls;
    }
}
static void mixedPlanks()
{
    for (int i=0; i<book.recipeCount; ++i) {
        if (book.items[book.recipes[i].output].id != 54) continue;
        Inventory v = {};
        for (int j=0; j<6; ++j) v[j] = {5,j,j==4 ? 4 : 1,false};
        v[6] = {5,6,1,false};
        v[7] = {5,5,1,true};
        Plan p;
        plan(p,book,i,v.data(),64);
        TestBag test(v);
        assert(commit(p,v.data(),test) == BENCH_MADE);
        assert(test.bag[0].id == 54 && test.bag[0].count == 1);
        assert(test.bag[4].aux == 4 && test.bag[4].count == 1);
        assert(test.bag[6] == v[6] && test.bag[7] == v[7]);
        return;
    }
    assert(false);
}
// Every batch has at most nine cells. Exhaust all partitions of the
// actual recipes into bag cells, controller cells and missing cells.
static unsigned splits;
static void combined(int i)
{
    const auto &card = book.recipes[i];
    RecipeList rows = recipeList(&card);
    int cells = 0, trials = 1;
    for (int j=0; j<rows.size; ++j) {
        cells += rows.count[j];
        trials *= (rows.count[j]+1)*(rows.count[j]+2)/2;
    }
    assert(cells <= 9);
    Stock stock;
    assert(stock.include(book,i,i));
    for (int k=0; k<trials; ++k) {
        int n = k, supplied = 0, fromStore = 0;
        int filled[RECIPE_KINDS], stored[RECIPE_KINDS];
        Inventory v = {};
        for (int j=0; j<rows.size; ++j) {
            int need = rows.count[j];
            int states = (need+1)*(need+2)/2;
            int local = n % states;
            n /= states;
            int have = 0;
            while (local > have) local -= ++have;
            filled[j] = have;
            supplied += have;
            fromStore += stored[j] = have - local;
            if (local) v[j] = part(rows.item[j],local);
            const auto &item = book.items[rows.item[j]];
            int matches = 0;
            for (int x=0; x<stock.size; ++x) {
                auto &key = stock.items[x];
                if (key.id == item.id && key.aux == workshopAux(&item)) {
                    key.count = stored[j];
                    ++matches;
                }
            }
            assert(matches == 1);
        }
        Plan p;
        plan(p,book,i,v.data(),64,&stock);
        assert(p.status == (supplied < cells ? BENCH_MISSING_STORAGE : fromStore ? BENCH_STORAGE : BENCH_READY));
        int debits = 0;
        for (int j=0; j<rows.size; ++j) {
            assert(benchFilled(p.counts,&rows,j) == filled[j]);
            assert(benchStored(p.counts,&rows,j) == stored[j]);
        }
        for (int x=0; x<p.takes; ++x) debits += p.take[x].count;
        assert(debits == fromStore);
        if (p.takes) {
            TestBag test(v);
            assert(commit(p,v.data(),test) == (supplied == cells ? BENCH_RETRY : BENCH_MISSING_STORAGE));
            assert(!test.writes && !test.dirty && test.bag == v);
        }
        ++splits;
    }
}
int main()
{
    mixedPlanks();
    for (int i = 0; i < book.recipeCount; ++i) {
        recipe(i);
        combined(i);
    }
    std::printf("PASS  %d portable recipes, %d fit native 2x2, %d material checks, %d bag layouts, %d outcomes, %d forced failures\n",
                book.recipeCount,hand,inputs,rolls,tests,faults);
    std::printf("PASS  %u bag/storage/missing combinations, exact combined and stored counts on every row\n",splits);
}
