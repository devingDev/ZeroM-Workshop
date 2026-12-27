// Spend the guide's shopping list without resetting the bag between recipes.
// Only the player actions outside Quick Craft (collect, place, use the oven)
// are supplied here. The oven itself is exercised by the machine tests.
namespace workshopTrip {
using namespace workshop_recipes::data;
static int cursor, batches;

static void collect(int id, int n, int aux = 0)
{
    for (int i = 0; i < SLOTS; ++i) {
        cursor = (cursor+7) % SLOTS;
        auto &stack = inventory.items[cursor];
        if (stack.p) continue;
        stack = sharedStack(itemById(id),n,aux);
        assert(stack.p);
        return;
    }
    assert(false && "no room to collect supplies");
}

static void use(int id, int n = 1, int aux = 0)
{
    for (auto &s : inventory.items) {
        if (!s.p || s.p->value.tagged) continue;
        Slot &stack = s.p->value;
        if (itemIdOf(stack.item) != id || stack.aux != aux) continue;
        int amount = stack.count < n ? stack.count : n;
        n -= amount;
        stack.count -= amount;
        if (!stack.count) release(s);
        if (!n) return;
    }
    assert(false && "missing supply or placement");
}

static void place(Item item, int n = 1)
{
    use(items[item].id,n,items[item].aux);
}

static void craft(Item item)
{
    int index = 0;
    while (index < recipeBook.recipeCount && recipeBook.recipes[index].output != item) ++index;
    assert(index < recipeBook.recipeCount);
    int first = recipeRange(&recipeBook,index).first;
    assert(call(first,BENCH_LIST) == BENCH_LISTED);
    if (!(benchOffers(bench.reply,first) & (1u << (index-first)))) {
        fprintf(stderr,"Starter trip cannot make %s after %d crafts\n",items[item].name,checks);
        std::abort();
    }
    assert(call(index,BENCH_PREVIEW) == BENCH_READY);
    assert(call(index) == BENCH_MADE);
    assert(checks == inventory.changed);
    ++batches;
}

static void run(int start, int species)
{
    reset(0);
    for (auto &s : inventory.items) release(s);
    cursor = start;
    collect(265,1);
    const int protectedSlot = cursor;
    Reference *named = inventory.items[cursor].p;
    named->value.tagged = true;
    collect(265,16); collect(1100,3); collect(331,10); collect(20,5); collect(266,1);
    collect(263,6); collect(336,12); collect(4,36);
    for (int n : {1,2,3,6,8}) collect(5,n,species++ % 6);
    for (int i = 0; i < 3; ++i) craft(OvenBricks);
    place(OvenBricks,27);
    // Bake three coal, then bring back the steel from three iron.
    use(263,3); use(265,3); collect(1104,3);
    craft(Furnace);
    craft(Heat);
    place(Heat);
    craft(Controller);
    place(Controller);
    craft(Chest);
    place(Chest);
    craft(Cable);
    place(Cable);
    craft(Chest);
    place(Chest);
    craft(Table);
    craft(Grid);
    place(Grid);
    craft(Furnace);
    craft(Furnace);
    craft(Infuser);
    place(Infuser);
    assert(checks == 14 && alive == 2);
    // One placed cable. Seven remain, including two for the storage ports.
    collect(265,35); collect(331,18); collect(20,12); collect(5,20,species % 6);
    collect(4,7); collect(266,1); collect(264,1); collect(388,1); collect(368,1);
    craft(Chest); craft(Hopper); craft(Importer); place(Importer);
    craft(Dropper); craft(Exporter); place(Exporter);
    craft(Chest); craft(Drive); place(Drive);
    for (Item disk : {Disk1,Disk4,Disk16,Disk64}) { craft(disk); place(disk); }
    craft(Table); craft(Grid); craft(Wireless); place(Wireless);
    craft(ItemPipe); place(ItemPipe,8);
    assert(checks == 29);
    place(Cable,5);
    soleOwner();
    assert(alive == 1 && inventory.items[protectedSlot].p == named);
    assert(named->value.tagged && named->value.count == 1 && itemIdOf(named->value.item) == 265);
    release(inventory.items[protectedSlot]);
    assert(!alive && queue.head == queue.tail);
}

static void test()
{
    for (int slot = 0; slot < SLOTS; ++slot)
        for (int species = 0; species < 6; ++species) run(slot,species);
    assert(batches == SLOTS*6*29);
    printf("PASS  %d continuous inventory trips, %d batches, starter through Infuser and all 11 Storage products, named iron untouched\n",
           SLOTS*6,batches);
}
} // namespace workshopTrip
