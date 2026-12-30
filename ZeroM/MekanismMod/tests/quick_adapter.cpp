// Exercise the real journal service, production server queue and inventory
// adapter. Game objects are represented by checked native-call doubles.
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../../common/include/container_slots.h"
#include "../src/workshop_recipe_data.h"
#include "../src/quick_craft.h"

#include "quick_fixture.inc"

static int faults, blocked, transactions;
static void testRecipe(int i)
{
    const auto &card = recipeBook.recipes[i];
    const auto &result = recipeBook.items[card.output];
    RecipeList list = recipeList(&card);
    reset(i);
    auto before = contents();
    BenchStatus status;
    RecipeRange group = recipeRange(&recipeBook,i);
    reads = 0;
    assert(call(group.first,BENCH_LIST) == BENCH_LISTED);
    assert(reads == SLOTS && network.quotes == 1 && !writes && !allocations);
    assert(benchOffers(bench.reply,group.first) & (1u<<(i-group.first)));
    assert(!benchOffers(bench.reply,group.first+1));
    assert(call(i,BENCH_PREVIEW) == BENCH_READY && network.quotes == 2);
    assert(!writes && !allocations && contents() == before);
    for (int j=0; j<list.size; ++j) assert(benchFilled(bench.reply,&list,j) == list.count[j]);
    assert(call(i) == BENCH_MADE && checks == 1 && inventory.changed == 1);
    assert(contents()[0].matches(result) && contents()[0].count == card.amount);
    for (int j=1; j<SLOTS; ++j) assert(!inventory.items[j].p);
    for (int j=0; j<list.size; ++j) assert(!benchFilled(bench.reply,&list,j));
    ++transactions;
    int totalWrites = writes;
    assert(totalWrites == list.size+1);
    assert(call(i) == BENCH_MISSING && checks == 1 && writes == totalWrites);
    for (int j=1; j<=totalWrites; ++j) {
        reset(i);
        failWrite = j;
        assert(call(i) == BENCH_RETRY && contents() == before && !checks && inventory.changed == 1);
        ++faults;
    }
    reset(i);
    failAlloc = 1;
    assert(call(i) == BENCH_RETRY && contents() == before && !writes && !checks && !inventory.changed);
    ++faults;
    reset(i);
    // Even if a tagged object looks like the ingredient, never consume it.
    inventory.items[35].p->value.tagged = true;
    assert(call(group.first,BENCH_LIST) == BENCH_LISTED);
    assert(!(benchOffers(bench.reply,group.first) & (1u<<(i-group.first))));
    assert(call(i) == BENCH_PROTECTED && !writes && !checks);
    reset(i);
    // Opening a card reserves nothing. A hopper or manual move may change a slot.
    assert(call(i,BENCH_PREVIEW) == BENCH_READY);
    release(inventory.items[35]);
    assert(call(i) == BENCH_MISSING && !writes && !checks);
    reset(i);
    absent = result.id;
    assert(call(i) == BENCH_ERROR && !writes && !checks);
    reset(i,2);
    status = call(i);
    if (status != BENCH_MADE) fprintf(stderr,"card %d %s status %d writes %d\n",i,result.name,int(status),writes);
    assert(status == BENCH_MADE && checks == 1);
    for (int j=0; j<list.size; ++j) assert(benchFilled(bench.reply,&list,j) == list.count[j]);
    assert(call(i) == BENCH_MADE && checks == 2);
    int total = 0;
    for (Stack s : contents()) if (s.id) { assert(s.matches(result)); total += s.count; }
    assert(total == card.amount*2);
    transactions += 2;
}
static void testPistonInputs()
{
    int recipes = 0;
    for (int i = 0; i < recipeBook.recipeCount; ++i) {
        const auto &card = recipeBook.recipes[i];
        const auto costs = recipeList(&card);
        int row = 0;
        while (row < costs.size && costs.item[row] != workshop_recipes::data::Piston) ++row;
        if (row == costs.size) continue;
        const int need = costs.count[row];       // the drill takes one, the others two
        assert(need == (recipeBook.items[card.output].id == 1051 ? 1 : 2));
        const int slot = 35 - row;
        const int first = recipeRange(&recipeBook,i).first;
        const auto &out = recipeBook.items[card.output];
        // The Creative menu gives the player 33:5. A crafted piston is 33:0.
        for (int facing = 0; facing < 6; ++facing) {
            reset(i);
            inventory.items[slot].p->value.aux = facing;
            auto before = contents();
            assert(call(first,BENCH_LIST) == BENCH_LISTED);
            assert(benchOffers(bench.reply,first) & (1u << (i-first)));
            assert(call(i,BENCH_PREVIEW) == BENCH_READY && benchFilled(bench.reply,&costs,row) == need);
            assert(!writes && contents() == before);
            assert(call(i) == BENCH_MADE && benchFilled(bench.reply,&costs,row) == 0);
            assert(contents()[0].matches(out) && contents()[0].count == 1);
            assert(!inventory.items[slot].p && call(i) == BENCH_MISSING);
        }
        // One crafted piston plus a larger Creative stack. Rollback and
        // successful crafting must both preserve the remaining facing.
        reset(i);
        inventory.items[slot].p->value = {itemById(33),5,4,false};
        inventory.items[8] = sharedStack(itemById(33),1,0);
        auto before = contents();
        failWrite = costs.size + need; // last write, including an extra stack and the output
        assert(call(i) == BENCH_RETRY && contents() == before);
        assert(call(i) == BENCH_MADE && !inventory.items[8].p);
        auto left = contents()[slot];
        assert(left.id == 33 && left.aux == 5 && left.count == 5 - need && !left.tagged);

        reset(i);
        auto &stack = inventory.items[slot].p->value;
        stack.aux = 5;
        stack.tagged = true;
        assert(call(i) == BENCH_PROTECTED && !writes);
        stack.tagged = false;
        for (int id : {29,34,36}) { // sticky piston, head and moving block
            stack.item = itemById(id);
            assert(call(i) == BENCH_MISSING && !benchFilled(bench.reply,&costs,row) && !writes);
        }
        ++recipes;
    }
    assert(recipes == 4);
    puts("PASS  Crusher, Reaction Chamber, Builder and Space Drill: all 6 piston facings, mixed stacks, rollback and protected items");
}

static void testTorchInputs()
{
    using namespace workshop_recipes::data;
    const int i = recipeMaker(&recipeBook,BigTorch,-1,-1);
    assert(i >= 0);
    const auto costs = recipeList(&recipeBook.recipes[i]);
    assert(costs.size == 3 && costs.item[0] == Torch && costs.count[0] == 4);
    const int first = recipeRange(&recipeBook,i).first;
    const uint64_t bit = uint64_t(1) << (i-first);
    // Both vanilla recipes give 50:5. A torch from the Grid may be 50:0.
    for (int facing = 0; facing < 6; ++facing) {
        reset(i);
        inventory.items[35].p->value.aux = facing;
        const auto before = contents();
        assert(call(first,BENCH_LIST) == BENCH_LISTED && (benchOffers(bench.reply,first) & bit));
        assert(call(i,BENCH_PREVIEW) == BENCH_READY && benchFilled(bench.reply,&costs,0) == 4);
        assert(!writes && contents() == before);
        assert(call(i) == BENCH_MADE);
        const auto result = contents();
        assert(result[0].id == 1028 && result[0].aux == 9 && result[0].count == 1);
        for (int j = 1; j < SLOTS; ++j) assert(!result[j].count);
        assert(call(i) == BENCH_MISSING);
    }

    reset(i);
    auto &stack = inventory.items[35].p->value;
    for (int id : {75,76,50}) {
        stack = {itemById(id),id == 50 ? 6 : 5,4,false};
        assert(call(i) == BENCH_MISSING && !benchFilled(bench.reply,&costs,0) && !writes);
    }
    stack = {itemById(50),5,4,true};
    assert(call(i) == BENCH_PROTECTED && !writes);

    reset(i);
    network.connected = true;
    inventory.items[35].p->value.count = 1;
    network.count(50,5) = 2;
    network.count(76,5) = 4;
    assert(call(i,BENCH_PREVIEW) == BENCH_MISSING_STORAGE && benchFilled(bench.reply,&costs,0) == 3);
    assert(!writes && !network.spends);
    network.count(50,5) = 4;
    assert(call(first,BENCH_LIST) == BENCH_LIST_STORAGE && (benchOffers(bench.reply,first) & bit));
    assert(call(i,BENCH_PREVIEW) == BENCH_STORAGE && benchStored(bench.reply,&costs,0) == 3);
    const auto before = contents();
    failWrite = 1;
    assert(call(i) == BENCH_RETRY && contents() == before && network.count(50,5) == 4);
    assert(call(i) == BENCH_MADE_STORAGE && contents()[0].matches(recipeBook.items[BigTorch]));
    assert(network.count(50,5) == 1 && network.count(76,5) == 4 && !network.count(50,0));
    puts("PASS  Big Torch: bag, storage, split stacks, refund, protected items and redstone torches");
}

static void testStorage()
{
    int paid = 0, failures = 0;
    for (int i=0; i<recipeBook.recipeCount; ++i) {
        const auto &card = recipeBook.recipes[i];
        const auto &out = recipeBook.items[card.output];
        const auto rows = recipeList(&card);
        const auto group = recipeRange(&recipeBook,i);
        // A bag-only craft always takes priority. A controller with complete
        // stock should be available on the following press, without reopening.
        reset(i);
        network.connected = true;
        for (int r=0; r<rows.size; ++r) {
            const auto &item = recipeBook.items[rows.item[r]];
            network.count(item.id,workshopAux(&item)) += rows.count[r];
        }
        assert(call(i,BENCH_PREVIEW) == BENCH_READY && !writes && !network.spends);
        assert(call(i) == BENCH_MADE && !network.spends);
        for (int r=0; r<rows.size; ++r)
            assert(benchStored(bench.reply,&rows,r) == rows.count[r]);
        reads = 0;
        assert(call(group.first,BENCH_LIST) == BENCH_LIST_STORAGE);
        assert(benchOffers(bench.reply,group.first) & (1u << (i-group.first)));
        assert(reads == SLOTS && network.quotes == 3 && !network.spends);
        assert(call(i,BENCH_PREVIEW) == BENCH_STORAGE);
        for (int r=0; r<rows.size; ++r) {
            assert(benchFilled(bench.reply,&rows,r) == rows.count[r]);
            assert(benchStored(bench.reply,&rows,r) == rows.count[r]);
        }
        assert(call(i) == BENCH_MADE_STORAGE && network.spends == 1 && network.quotes == 5);
        for (int r=0; r<rows.size; ++r) assert(!benchFilled(bench.reply,&rows,r));
        int made = 0;
        for (Stack s : contents()) if (s.id) { assert(s.matches(out)); made += s.count; }
        assert(made == 2*card.amount && checks == 2);
        const int before = orders;
        assert(call(i) == BENCH_MISSING_STORAGE && network.spends == 1);
        assert(ordersDone > 0 && orders == before + recipeOrders(&recipeBook,i));
        assert(call(i,BENCH_PREVIEW) == BENCH_MISSING_STORAGE && orders == before + recipeOrders(&recipeBook,i));
        // Out of reach nothing can be ordered, but a running order can be stopped.
        network.connected = false;
        orders = 0;
        assert(call(i) == BENCH_MISSING && !orders);
        bench.order = orderWord(ORDER_MAKING,(i+1) % recipeBook.recipeCount,1,2);
        assert(call(i) == BENCH_MISSING && !orders);
        bench.order = orderWord(ORDER_MAKING,i,1,2);
        assert(call(i) == BENCH_MISSING && orders == 1);
        bench.order = 0;
        network.connected = true;
        ++paid;

        // Move one plain unit from the bag to the controller. Fail every
        // possible bag write, including the last one. Retry the same batch.
        reset(i);
        network.connected = true;
        auto &first = inventory.items[35];
        int id = itemIdOf(first.p->value.item), aux = first.p->value.aux;
        if (variants(recipeBook.items[rows.item[0]])) aux = 5;
        int &stock = network.count(id,aux);
        stock = 1;
        if (!--first.p->value.count) release(first);
        auto original = contents();
        assert(call(i,BENCH_PREVIEW) == BENCH_STORAGE && benchStored(bench.reply,&rows,0) == 1);
        stock = 0; // a hopper depleted the controller after preview
        assert(call(i) == BENCH_MISSING_STORAGE && !network.spends && !writes && !checks);
        stock = 1;
        for (int mode=0; mode<4; ++mode) {
            network.installed = mode != 0;
            network.api.version = mode == 1 ? 5 : 6;
            network.api.craftSpend = mode == 2 ? nullptr : spendStock;
            network.connected = mode != 3;
            assert(call(i) == BENCH_MISSING && !network.spends && !writes && !checks);
        }
        network.connected = true;
        failAlloc = allocations+1;
        assert(call(i) == BENCH_RETRY && !network.spends && !writes && stock == 1);
        for (int mode : {1,2}) {
            network.rejects = mode;
            assert(call(i) == (mode == 1 ? BENCH_RETRY : BENCH_ERROR));
            assert(original == contents() && stock == 1 && !writes && !checks);
        }
        network.rejects = 0;
        Plan p;
        Stock remote = {};
        remote.items[remote.size++] = {id,aux,1};
        plan(p,recipeBook,i,original.data(),maxStackOf(itemById(out.id)),&remote);
        assert(p.status == BENCH_STORAGE);
        for (int j=1; j<=p.size; ++j) {
            failWrite = writes+j;
            assert(call(i) == BENCH_RETRY && original == contents() && stock == 1 && !checks);
            ++failures;
        }
        assert(call(i) == BENCH_MADE_STORAGE && checks == 1 && stock == 0);
        assert(contents()[0].matches(out) && contents()[0].count == card.amount);
        ++paid;

        // The output always goes in the bag. No room means no debit.
        reset(i);
        for (int k=0; k<SLOTS; ++k) {
            release(inventory.items[k]);
            inventory.items[k] = sharedStack(itemById(1),64,0);
        }
        network.connected = true;
        for (int r=0; r<rows.size; ++r) {
            const auto &item = recipeBook.items[rows.item[r]];
            network.count(item.id,workshopAux(&item)) = rows.count[r];
        }
        assert(call(i) == BENCH_FULL && !network.spends && !writes);
    }
    printf("PASS  %d storage batches, %d failed bag writes rolled back, bag priority, full bag, stale and disconnected controllers\n",
           paid,failures);
}

static void testGuards()
{
    const int i = 0;
    reset(i);
    auto initial = contents();
    for (int k=0;k<13;++k) {
        reset(i);
        switch (k) {
        case 0: zm->Server = nullptr; break;
        case 1: zm->Player = nullptr; break;
        case 2: local.dead = true; break;
        case 3: local.sleeping = true; break;
        case 4: local.spectator = true; break;
        case 5: persistence::ready = false; break;
        case 6: world.list.clear(); break;
        case 7: world.list.push_back(&other); break;
        case 8: world.list[0] = &other; break;
        case 9: client = true; break;
        case 10: haveInventory = false; break;
        case 11: inventory.size = SLOTS-1; break;
        case 12: break;
        }
        bool menu = k == 12;
        assert(call(i,menu ? BENCH_INACTIVE : BENCH_CRAFT) == (menu ? BENCH_MENU : BENCH_GAME));
        assert(contents() == initial && !writes && !checks);
        ++blocked;
    }
    reset(i);
    bench.request(i,BENCH_CRAFT);
    assert(benchStatus(bench.reply,i) == BENCH_CHECK);
    zm->Server = &other;
    taskRunBatch(&queue);
    assert(benchStatus(bench.reply,i) == BENCH_GAME && !writes);
    reset(i);
    bench.request(i,BENCH_CRAFT);
    bench.request(-1,BENCH_CLEAR);
    taskRunBatch(&queue);
    assert(!bench.reply && !writes);
    bench.request(i,BENCH_CRAFT);
    assert(call(i+1,BENCH_PREVIEW) == BENCH_MISSING && !writes);
    for (int j=0; j<5; ++j) bench.request(i,BENCH_CRAFT);
    assert(benchStatus(bench.reply,i) == BENCH_RETRY);
    taskRunBatch(&queue);
    assert(!writes && !checks && contents() == initial);
    assert(call(-1) == BENCH_NONE && call(recipeBook.recipeCount) == BENCH_NONE && !writes);
    // Multiple button events before the server tick must not duplicate a batch.
    for (int j=0;j<4;++j) bench.request(i,BENCH_CRAFT);
    taskRunBatch(&queue);
    assert(benchStatus(bench.reply,i) == BENCH_MADE && checks == 1);
    soleOwner();
}
// Creative: every card without a part in the bag, and every single thing of the catalogue.
static uint32_t taken(int item, int n)
{
    bench.taken = 0;
    bench.take(item,n);
    taskRunBatch(&queue);
    return bench.taken;
}
static void testCreative()
{
    int cards = 0, things = 0;
    for (int i = 0; i < recipeBook.recipeCount; ++i) {
        const auto &card = recipeBook.recipes[i];
        const auto &out = recipeBook.items[card.output];
        const auto rows = recipeList(&card);
        const int first = recipeRange(&recipeBook,i).first;
        reset(i);
        local.creative = true;
        for (auto &p : inventory.items) release(p);
        network.connected = true;
        assert(call(first,BENCH_LIST) == BENCH_LISTED && (benchOffers(bench.reply,first) & 1u << (i-first)) && bench.creative == 1);
        assert(call(i,BENCH_PREVIEW) == BENCH_READY && !writes);
        for (int j = 0; j < rows.size; ++j) assert(benchFilled(bench.reply,&rows,j) == rows.count[j]);
        assert(call(i) == BENCH_MADE && writes == 1 && contents()[0].matches(out) && contents()[0].count == card.amount);
        assert(!network.quotes && !network.spends);
        // Parts in the bag stay there.
        reset(i);
        local.creative = true;
        auto before = contents();
        assert(call(i) == BENCH_MADE);
        for (int k = 0; k < SLOTS; ++k) if (before[k].id && !before[k].matches(out)) assert(contents()[k] == before[k]);
        for (int k = 0; k < SLOTS; ++k) { release(inventory.items[k]); inventory.items[k] = sharedStack(itemById(1),64,0); }
        writes = 0;
        assert(call(i) == BENCH_FULL && !writes);
        ++cards;
    }
    for (int item = 1; item < recipeBook.itemCount; ++item) {
        const auto &out = recipeBook.items[item];
        reset(0);
        local.creative = true;
        for (auto &p : inventory.items) release(p);
        const uint32_t word = taken(item,0);
        if (!out.id) { assert(!word && !writes); continue; }            // a gas or water in mB
        const int most = maxStackOf(itemById(out.id));
        assert((word & 255) == 1 && int(word >> 8 & 255) == most && contents()[0].ingredient(out) && (contents()[0].aux == out.aux || !contents()[0].aux) && contents()[0].count == most);
        if (most == 64) {
            inventory.items[0].p->value.count = 60;                    // tops up a stack first
            assert((taken(item,9) >> 8 & 255) == 9);
            assert(contents()[0].count == 64 && contents()[1].count == 5);
        }
        for (int k = 0; k < SLOTS; ++k) { release(inventory.items[k]); inventory.items[k] = sharedStack(itemById(1),64,0); }
        if (out.id != 1) { writes = 0; const uint32_t full = taken(item,1); assert(full && !(full >> 8 & 255) && !writes); }
        ++things;
    }
    // Forty nearly full stacks: only as many places as one change can hold.
    reset(0);
    local.creative = true;
    int iron = 1;
    while (recipeBook.items[iron].id != 265) ++iron;
    for (auto &p : inventory.items) release(p);
    for (int k = 0; k < SLOTS; ++k) inventory.items[k] = sharedStack(itemById(265),63,0);
    assert((taken(iron,64) >> 8 & 255) == MAX_WRITES);
    // Never in Survival, for a guest or with a number that is no item.
    reset(0);
    assert(!taken(iron,1) && !writes && !bench.creative);
    local.creative = true;
    world.list.push_back(&other);
    assert(!taken(iron,1) && !taken(0,1) && !taken(recipeBook.itemCount,1) && !taken(iron,65) && !writes);
    soleOwner();
    local.creative = false;
    printf("PASS  Creative: %d cards for free, %d things taken alone, full bag, never in Survival\n",cards,things);
}
// The game's own Creative list: plain things join a stack, a potion keeps what
// makes it one and takes a free slot.
static uint32_t given(int thing, int n)
{
    bench.taken = 0;
    bench.give(thing,n);
    taskRunBatch(&queue);
    return bench.taken;
}
static void testShelf()
{
    static const WorkshopThing list[] = {{"Dirt",0,0},{"Healing Potion",0,1},{"Diamond Sword",0,2},{"Red Wool",0,0}};
    shelfThings = {{itemById(3),0,1,false},{itemById(373),5,1,true},{itemById(276),0,1,false},{itemById(35),14,1,false}};
    recipeBook.shelf = list;
    recipeBook.shelfCount = 4;
    const int before = alive;
    for (int thing = 0; thing < 4; ++thing) for (int n : {0,1}) {
        reset(0);
        local.creative = true;
        for (auto &p : inventory.items) release(p);
        const int most = maxStackOf(shelfThings[thing].item), count = n ? n : most;
        assert(int(given(thing,n) >> 8 & 255) == count);
        const Slot got = stackView(inventory.items[0]);
        assert(got.item == shelfThings[thing].item && got.aux == shelfThings[thing].aux && got.count == count && got.tagged == shelfThings[thing].tagged);
        for (int k = 1; k < SLOTS; ++k) assert(!inventory.items[k].p);
        // Once more: the same stack or the next slot, never over the limit.
        given(thing,1);
        assert(!!inventory.items[1].p == (shelfThings[thing].tagged || count == most));
        for (int k = 0; k < SLOTS; ++k) { release(inventory.items[k]); inventory.items[k] = sharedStack(itemById(1),64,0); }
        writes = 0;
        const uint32_t full = given(thing,n);
        assert(full && !(full >> 8 & 255) && !writes);
        for (auto &p : inventory.items) release(p);
        failAlloc = allocations + 1;
        assert(!(given(thing,n) >> 8 & 255) && !inventory.items[0].p);
        failAlloc = 0;
    }
    reset(0);
    assert(!given(0,1) && !writes);                         // Survival
    local.creative = true;
    assert(!given(-1,1) && !given(4,1) && !given(0,65) && !given(0,-1));
    world.list.push_back(&other);
    assert(!given(1,1) && !writes);
    soleOwner();
    local.creative = false;
    for (auto &p : inventory.items) release(p);
    assert(alive <= before);
    recipeBook.shelf = nullptr;
    recipeBook.shelfCount = 0;
    puts("PASS  Creative list: stacks and single things, potions keep their data, full bag, no memory, never in Survival");
}
#include "workshop_trip.inc"

int main()
{
    recipeBook = workshop_recipes::catalogue(nullptr,&bench);
    for (int i=0;i<recipeBook.recipeCount;++i) testRecipe(i);
    testPistonInputs();
    testTorchInputs();
    testStorage();
    testGuards();
    testCreative();
    testShelf();
    for (auto &p : inventory.items) release(p);
    assert(!alive && queue.head == queue.tail);
    printf("PASS  Server craft adapter, %d batches, %d injected failures, %d writes and %d removes, no retained stacks\n",
           transactions,faults,sets,clears);
    printf("PASS  %d server or menu guards, stale player, cancel, changed recipe, queue overflow and repeated input\n",blocked);
    puts("PASS  Group availability for every recipe, one 36-slot snapshot, one stock request, no inventory edits");
    workshopTrip::test();
}
