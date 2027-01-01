// The game's own recipes as journal cards: every one of the 1300 the Vita
// lists when the dump is there, and a few written by hand in any case.
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "../src/machines.h"
#include "../src/quick_craft.h"
#include "../src/game_recipes.h"
#include "../src/machine_load.h"
using namespace gameRecipes;
using namespace quickCraft;

#include "game_fixture.inc"
static int find(const WorkshopRecipes &b, int id, int aux)
{
    for (int i = 1; i < b.itemCount; ++i) if (b.items[i].id == id && b.items[i].aux == aux) return i;
    return 0;
}

static void check(const WorkshopRecipes &b)
{
    const auto plain = workshop_recipes::catalogue();
    assert(b.ownCount == plain.recipeCount && b.ownCategories == plain.categoryCount && b.categoryCount <= plain.categoryCount + GROUPS);
    for (int i = 0; i < b.ownCount; ++i) assert(!memcmp(&b.recipes[i],&plain.recipes[i],sizeof plain.recipes[i]));
    for (int i = 0; i < plain.itemCount; ++i) assert(!memcmp(&b.items[i],&plain.items[i],sizeof plain.items[i]));
    std::set<std::pair<int,int>> seen;
    for (int i = 1; i < b.itemCount; ++i) {
        const auto &item = b.items[i];
        assert(item.name && *item.name && strlen(item.name) <= 32 && strlen(item.hint) <= 84);
        for (const char *p = item.name; *p; ++p) assert(*p >= 32 && *p < 127);
        if (item.id) assert(seen.insert({item.id,item.aux}).second);
        if (item.aux == WORKSHOP_ANY) assert(workshopKinds(item.id) > 1);
    }
    int last = 0, most = 0;
    for (int i = 0; i < b.recipeCount; ++i) {
        const auto &card = b.recipes[i];
        assert(card.category < b.categoryCount && (card.category == last || card.category == last+1));
        last = card.category;
        assert(card.output && card.output < b.itemCount && card.amount && card.amount <= 64);
        RecipeList list = recipeList(&card);
        assert(list.size);
        for (int r = 0; r < list.size; ++r) assert(list.item[r] < b.itemCount && list.count[r]);
        // One question to the storage must cover a page.
        const RecipeRange page = recipeSheet(&b,i);
        assert(page.first <= i && i <= page.last && page.last - page.first < BENCH_GROUP_SLOTS);
        if (page.first == i) {
            Stock stock;
            assert(stock.include(b,page.first,page.last));
            if (stock.size > most) most = stock.size;
        }
        // The parts make it, and nothing less does.
        Stack bag[SLOTS] = {};
        int n = 0;
        for (int r = 0; r < list.size; ++r) {
            const auto &part = b.items[list.item[r]];
            if (part.id) bag[n++] = {part.id,part.aux == WORKSHOP_ANY ? workshopKinds(part.id)-1 : part.aux,list.count[r],false};
        }
        Plan p;
        plan(p,b,i,bag,64);
        assert(p.status == BENCH_READY);
        bag[0].count--;
        if (!bag[0].count) bag[0] = {};
        plan(p,b,i,bag,64);
        assert(p.status == BENCH_MISSING);
    }
    assert(last == b.categoryCount-1);
    // Links from every item stop somewhere and never go in a circle of two.
    int made = 0, gathered = 0, bare = 0;
    for (int i = 1; i < b.itemCount; ++i) {
        const int entry = b.index->byItem[i], card = recipeMaker(&b,i,-1,-1);
        if (entry && entry <= b.recipeCount && !recipeProcess(&b,i)) assert(entry == card+1 || b.recipes[entry-1].output == i);
        if (entry) ++made;
        else if (*b.items[i].hint) ++gathered;
        else { ++bare; if (getenv("GAME_RECIPES")) printf("  no way to %s (%d:%d)\n",b.items[i].name,b.items[i].id,b.items[i].aux); }
        machineLoad::Supplies s = {};
        machineLoad::collect(b,i,machineLoad::DEPTH,s);
        assert(s.size <= machineLoad::KEYS);
    }
    printf("PASS  %d cards in %d groups, %d items (%d made, %d gathered, %d other), up to %d kinds asked for per page, %d bytes of names\n",
           b.recipeCount,b.categoryCount,b.itemCount-1,made,gathered,bare,most,game.used);
}

static void woodLinks(const WorkshopRecipes &b)
{
    const int planks = find(b,5,WORKSHOP_ANY);
    const int sticks = recipeMaker(&b,find(b,280,0),-1,-1);
    assert(sticks >= 0 && planks && needsPlanks(b,sticks));
    Stack bag[SLOTS] = {};
    Stock stock;
    assert(stock.include(b,sticks,sticks,true) && stock.size == 12);
    BenchWord missing = benchResult(sticks,BENCH_MISSING);
    assert(!nearbyWood(bag,&stock) && plankCard(&b,missing,sticks,planks) == -1);
    assert(!logChoice(17,4) && !logChoice(162,2) && !logChoice(17,-1));
    for (int wood = 0; wood < 6; ++wood) {
        const int id = wood < 4 ? 17 : 162, aux = wood % 4;
        bag[8] = {id,aux,3,false};
        BenchWord hint = nearbyWood(bag,&stock);
        int next = plankCard(&b,missing|hint,sticks,planks);
        assert(next >= b.ownCount && b.recipes[next].output == find(b,5,wood));
        assert(plankCard(&b,missing|hint,sticks+1,planks) < 0);
        assert(plankCard(&b,missing|hint,sticks,find(b,5,0)) < 0);
        assert(plankCard(&b,benchResult(sticks,BENCH_LISTED)|hint,sticks,planks) < 0);
        Plan p;
        plan(p,b,next,bag,64);
        assert(p.status == BENCH_READY && p.size && !p.takes);
        bag[8].tagged = true;
        assert(!nearbyWood(bag,&stock));
        for (int i = 0; i < stock.size; ++i)
            if (stock.items[i].id == id && stock.items[i].aux == aux) stock.items[i].count = 3;
        assert(nearbyWood(bag,&stock) == hint);
        bag[0] = {17,(aux+1)%4,1,false};
        assert(nearbyWood(bag,&stock) == logChoice(17,(aux+1)%4));
        bag[0] = {};
        assert(stock.include(b,sticks,sticks,true));
    }
    puts("PASS  Wooden Planks follows all six woods, bag before storage, ignores tags and stale replies");
}

static void torchLinks(const WorkshopRecipes &b)
{
    const int plain = find(b,50,0), any = find(b,50,WORKSHOP_ANY), crafted = find(b,50,5);
    // Keep distinct entries for saved Find positions and for exact output stacks.
    assert(plain == workshop_recipes::data::Torch && any && crafted);
    const int big = recipeMaker(&b,workshop_recipes::data::BigTorch,-1,-1);
    assert(big >= 0);
    const int child = recipeMaker(&b,plain,big,-1);
    assert(child >= b.ownCount && b.recipes[child].output == crafted && b.recipes[child].amount == 4);
    const Stack torches = {50,5,4,false};
    assert(torches.ingredient(b.items[plain]) && torches.ingredient(b.items[any]));
    assert(torches.matches(b.items[crafted]) && !torches.matches(b.items[plain]));
    puts("PASS  Big Torch links to four usable vanilla torches with exact output data");
}

static void largeBook()
{
    const int count = 5008;
    const auto base = handmade();
    game.start(workshop_recipes::catalogue());
    for (const auto &s : base) game.add(s,nameOf);
    const int initial = game.nCards;
    int dropped = game.dropped;
    for (int n=0;n<count;++n) {
        const int id = 3072+(n*97)%count;
        // Include two spellings of the same number, and long names at the
        // full text limit. Sorting by a signed integer would overflow.
        names[{id,0}] = n==0 ? "00012 Cart" : n==1 ? "12 cart" :
            n==2 ? "999999999999999999999999 Cart" :
            n==3 ? "1000000000000000000000000 Cart" :
            "Workshop recipe index test " + std::to_string(10000+id);
        if (n%91 == 0) {
            const int bytes=game.used, entries=game.nItems;
            game.add(make(2,false,9090,0,1,{unsigned(id),9100,100000}),nameOf);
            ++dropped;
            assert(game.dropped==dropped && bytes==game.used && entries==game.nItems);
            assert(!game.lookup(id,0) && !game.lookup(9100,0));
        }
        const auto s=make(n%8,false,id,0,1,{339,20,45,22});
        game.add(s,nameOf);
        if (n%9 == 0) game.add(s,nameOf);
        assert(game.lookup(id,0) && game.nCards==initial+n+1);
    }
    const auto &b=game.finish(false);
    assert(!b.index && game.used > 128*1024);
    for (int i=1;i<b.itemCount;++i) {
        const auto &item=b.items[i];
        if (item.id) assert(game.lookup(item.id,item.aux)==i);
    }
    // Creative-only titles must fit on either side of the text boundary.
    std::vector<char> extra(game.extraBytes(6912)+2,'!');
    assert(game.spareNames() > 0 && !game.extraBytes(game.spareNames()));
    for (int i=0;i<6912;++i) memset(game.nextName(i,extra.data()+1),'?',NAME);
    assert(extra.front()=='!' && extra.back()=='!');
    game.indexCards();
    const auto &f=*b.index;
    const int paper = find(b,339,0);
    assert(paper && f.offsets[paper+1]-f.offsets[paper] >= count);
    std::set<int> seen;
    for (int i=0;i<b.itemCount-1;++i) {
        int value=f.byName[i];
        assert(value && value<b.itemCount && seen.insert(value).second);
        if (i) {
            int prev=f.byName[i-1];
            assert(!workshop_recipes::nameBefore(b,value,prev));
            if (!workshop_recipes::nameBefore(b,prev,value)) assert(prev<value);
        }
        int entry=recipeMaker(&b,value,-1,-1)+1;
        for (int j=0;j<b.ownCount;++j) if (b.recipes[j].output==value) entry=j+1;
        for (int j=0;j<b.processCount;++j) if (b.processes[j].product==value) entry=b.recipeCount+j+1;
        assert(entry==f.byItem[value]);
    }
    assert(workshop_recipes::nameBefore(b,find(b,3072+2*97,0),find(b,3072+3*97,0)));
    int found=0;
    for (int i=f.offsets[paper];i<f.offsets[paper+1];++i) {
        const int item=f.uses[i];
        if (b.items[item].id>=3072 && b.items[item].id<3072+count) ++found;
        if (i>f.offsets[paper]) assert(!workshop_recipes::nameBefore(b,item,f.uses[i-1]));
    }
    assert(found==count);
    // After the Finder reused the temporary indexes, start a small book too.
    const auto &small=load(base);
    assert(!find(small,3072,0) && small.recipeCount==initial && !game.extraBytes(5008));
    puts("PASS  5008 cards, rollback, stable numeric names, Creative titles, makers and sorted uses");
}

int main()
{
    largeBook();
    auto trees = handmade();
    const auto &b = load(trees);
    check(b);
    assert(game.dropped == 0 && b.recipeCount == b.ownCount + 9);
    const int nine = recipeMaker(&b,find(b,999,0),-1,-1);
    assert(nine >= b.ownCount);
    const RecipeList rows = recipeList(&b.recipes[nine]);
    assert(rows.size == 9);
    for (int mask = 0; mask < 512; ++mask) {
        Stack bag[SLOTS] = {};
        Stock storage;
        assert(storage.include(b,nine,nine));
        assert(storage.size == 9);
        for (int i = 0; i < 9; ++i) {
            const auto &item = b.items[rows.item[i]];
            if (mask & (1 << i)) bag[i] = {item.id,workshopAux(&item),1,false};
            else storage.items[i].count = 1;
        }
        Plan action;
        plan(action,b,nine,bag,64);
        assert(action.status == (mask == 511 ? BENCH_READY : BENCH_MISSING));
        for (int i=0; i<9; ++i)
            assert(benchFilled(action.counts,&rows,i) == ((mask >> i) & 1));
        plan(action,b,nine,bag,64,&storage);
        assert(action.status == (mask == 511 ? BENCH_READY : BENCH_STORAGE));
        for (int i=0; i<9; ++i) {
            assert(benchFilled(action.counts,&rows,i) == 1);
            assert(benchStored(action.counts,&rows,i) == 1-((mask >> i) & 1));
        }
    }
    puts("PASS  Nine distinct ingredients across every bag and storage split");
    assert(!strcmp(b.categories[b.ownCategories],"Building") && !strcmp(b.categories[b.categoryCount-1],"Food"));
    // Iron comes from ore, the planks from a tree, the nuggets from iron.
    assert(recipeMaker(&b,find(b,265,0),-1,-1) < 0);
    assert(b.recipes[recipeMaker(&b,find(b,5,WORKSHOP_ANY),-1,-1)].output == find(b,5,0));
    assert(recipeMaker(&b,find(b,452,0),-1,-1) >= b.ownCount);
    assert(!recipeOrders(&b,b.ownCount));
    // A cake gives the three buckets back, and never empties a bucket in the storage.
    const int cake = recipeMaker(&b,find(b,354,0),-1,-1);
    Stack bag[SLOTS] = {{335,0,1,false},{335,0,1,false},{335,0,1,false},{353,0,2,false},{344,0,1,false},{296,0,3,false}};
    Plan p;
    plan(p,b,cake,bag,1);
    int buckets = 0, cakes = 0;
    for (int i = 0; i < p.size; ++i) { buckets += p.next[i].id == 325 && p.next[i].count == 1; cakes += p.next[i].id == 354; }
    assert(p.status == BENCH_READY && buckets == 3 && cakes == 1);
    bag[2] = {};
    Stock stock;
    assert(stock.include(b,cake,cake));
    for (int i = 0; i < stock.size; ++i) stock.items[i].count = 64;
    plan(p,b,cake,bag,1,&stock);
    assert(p.status == BENCH_MISSING_STORAGE);

    const uint16_t german[] = {'M',0xFC,'h','l','e',' ',0xDF,0xE9,0x4E2D,'!',' '};
    char text[NAME];
    assert(plainName(text,NAME,german,11) == 11 && !strcmp(text,"Muehle sse!"));
    char small[4];
    assert(plainName(small,4,german,11) == 3 && !strcmp(small,"Mue"));

    for (unsigned wood = 2; wood < 6; ++wood) {
        names[{5,wood}] = "Planks " + std::to_string(wood);
        trees.push_back(make(0,false,5,wood,4,{(wood < 4 ? 17u : 162u) | (wood % 4) << 24}));
    }
    woodLinks(load(trees));
    trees.push_back(make(1,false,50,5,4,{263,0,0,280}));
    trees.push_back(make(1,false,50,5,4,{263|(1u<<24),0,0,280}));
    trees.push_back(make(1,false,91,0,1,{86,0,0,50|ANY}));
    torchLinks(load(trees));
    const char *path = getenv("GAME_RECIPES");
    const auto all = dump(path);
    if (path) {
        assert(all.size() > 500);
        const auto &full = load(all);
        printf("%zu recipes read, %d dropped\n",all.size(),game.dropped);
        check(full);
        woodLinks(full);
        torchLinks(full);
        assert(!game.dropped);
        for (int c = full.ownCategories; c < full.categoryCount; ++c) {
            int n = 0;
            for (int i = full.ownCount; i < full.recipeCount; ++i) n += full.recipes[i].category == c;
            printf("  %s %d\n",full.categories[c],n);
        }
    }
    return 0;
}
