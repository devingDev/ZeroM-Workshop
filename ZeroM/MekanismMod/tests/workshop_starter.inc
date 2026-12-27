// Join the loader's controller to the server queue, the inventory adapter,
// quest discovery and the developer's bag command in a single host process.
// Use game-call doubles only at the boundary with engine-owned objects.
namespace starter {
namespace quickCraft { using namespace ::quickCraft; }
#include "quick_fixture.inc"

static ::persistence::World save;
static int lastCraft;

// Vary both hotbar placement and the wood pair. Other slots include a
// named ingot and worn equipment that Quick Craft must leave alone.
static WorkshopBench *start(WorkshopMarks marks, int seed)
{
    recipeBook = workshop_recipes::catalogue(nullptr,&bench);
    reset(0);
    for (auto &p : inventory.items) release(p);
    auto give = [&](int slot, int id, int count, int aux, bool tagged = false) {
        auto &stack = inventory.items[slot];
        assert(!stack.p);
        stack = sharedStack(itemById(id),count,aux);
        stack.p->value.tagged = tagged;
    };
    int pos = seed % SLOTS;
    auto next = [&]() { return pos = (pos+7)%SLOTS; };
    give(next(),265,1,0,true);
    give(next(),265,7,0);
    give(next(),331,7,0);
    give(next(),266,1,0);
    give(next(),20,5,0);
    give(next(),5,2,seed%6);
    give(next(),5,2,(seed+1)%6);
    give(37,311,1,7);
    save.milestones = marks;
    lastCraft = 0;
    return &bench;
}

static void serverTick()
{
    taskRunBatch(&queue);
    soleOwner();
    assert(checks == inventory.changed && checks-lastCraft <= 1);
    if (checks == lastCraft) return;
    lastCraft = checks;
    // The tracking fixture has its own native pointer identities.
    for (int i=0; i<40; ++i) {
        auto s = stackView(inventory.items[i]);
        ::inventory[i] = {s.item ? ::itemById(itemIdOf(s.item)) : nullptr,s.aux,s.count,s.tagged};
    }
    ::checkWorkshop(&save,-1);
}

static void printInventory()
{
    char line[1024];
    assert(devbag::format(line,sizeof line,40,[](int slot) {
        auto s = stackView(inventory.items[slot]);
        return devbag::Item{itemIdOf(s.item),s.count,s.aux,s.tagged};
    }));
    puts(line);
    printf("hotbar:");
    for (int i=0; i<9; ++i) {
        auto s = stackView(inventory.items[i]);
        if (!s.item) printf(" 0");
        else {
            printf(" %dx%d",itemIdOf(s.item),s.count);
            if (s.aux) printf(":%d",s.aux);
        }
    }
    puts("");
}

static void finish()
{
    for (auto &p : inventory.items) release(p);
    assert(!alive && queue.head == queue.tail && checks == 4 && !bench.reply);
}
} // namespace starter
