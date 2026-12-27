// Included in workshop_recipes. Each grid has up to five distinct parts. A
// process has three supplies, a machine and an optional intermediate or refill.
// Repeated grid cells count as one use. The space belongs to the caller.
struct FinderSpace {
    uint16_t *names, *result, *uses, *offsets;   // items - 1, items, usesOf(), items + 1
    static int usesOf(const WorkshopRecipes &d) { return (d.recipeCount + d.processCount) * RECIPE_KINDS; }
    static int sizeOf(const WorkshopRecipes &d) { return 3*d.itemCount + usesOf(d); }
    explicit FinderSpace(uint16_t *all, const WorkshopRecipes &d)
        : names(all), result(all + d.itemCount-1), uses(result + d.itemCount + d.itemCount+1), offsets(result + d.itemCount) {}
};

static char fold(char c) { return c >= 'A' && c <= 'Z' ? c + ('a'-'A') : c; }
static bool nameBefore(const WorkshopRecipes &d, int a, int b)
{
    const char *l = workshopItemTitle(&d.items[a]);
    const char *r = workshopItemTitle(&d.items[b]);
    // Keep the four disk tiers in numeric order.
    int x = 0, y = 0;
    while (*l >= '0' && *l <= '9') x = 10*x + *l++ - '0';
    while (*r >= '0' && *r <= '9') y = 10*y + *r++ - '0';
    if (x != y) return !y || (x && x < y);
    while (*l && fold(*l) == fold(*r)) { ++l; ++r; }
    return fold(*l) < fold(*r);
}

// The parts of the way an item is made, each once.
static int partsOf(const WorkshopRecipes &d, int entry, uint16_t *part)
{
    int n = 0;
    auto add = [&](int item) {
        if (!item) return;
        for (int i = 0; i < n; ++i) if (part[i] == item) return;
        if (n < RECIPE_KINDS) part[n++] = uint16_t(item);
    };
    if (entry < d.recipeCount) for (int item : d.recipes[entry].cells) add(item);
    else {
        const auto &p = d.processes[entry-d.recipeCount];
        add(p.machine);
        add(p.layout.extra);
        for (const auto &s : p.inputs) add(s.item);
    }
    return n;
}

static WorkshopIndex buildIndex(const WorkshopRecipes &d, uint16_t *all)
{
    const FinderSpace f(all,d);
    for (int i = 0; i < d.itemCount; ++i) f.result[i] = f.offsets[i] = 0;
    // Our own card comes before one of the game's, and a machine before both.
    if (d.recipeCount > d.ownCount) for (int i = 1; i < d.itemCount; ++i) f.result[i] = uint16_t(recipeMaker(&d,i,-1,-1)+1);
    for (int i = 0; i < d.ownCount; ++i) f.result[d.recipes[i].output] = uint16_t(i+1);
    for (int i = 0; i < d.processCount; ++i) f.result[d.processes[i].product] = uint16_t(d.recipeCount+i+1);
    for (int item = 1; item < d.itemCount; ++item) {
        int low = 0, high = item-1;
        while (low < high) {
            const int mid = (low+high)/2;
            if (nameBefore(d,item,f.names[mid])) high = mid;
            else low = mid+1;
        }
        for (int at = item-1; at > low; --at) f.names[at] = f.names[at-1];
        f.names[low] = uint16_t(item);
    }
    // Count, then fill in the order of the names.
    uint16_t part[RECIPE_KINDS];
    int n = 0;
    f.offsets[d.itemCount] = 0;
    for (int i = 1; i < d.itemCount; ++i)
        if (f.result[i]) for (int k = partsOf(d,f.result[i]-1,part); k-- > 0;) ++f.offsets[part[k]];
    for (int i = 1; i < d.itemCount; ++i) { const int size = f.offsets[i]; f.offsets[i] = uint16_t(n); n += size; }
    for (int i = 0; i < d.itemCount-1; ++i) {
        const int item = f.names[i];
        if (f.result[item]) for (int k = partsOf(d,f.result[item]-1,part); k-- > 0;) f.uses[f.offsets[part[k]]++] = uint16_t(item);
    }
    for (int i = d.itemCount; i > 0; --i) f.offsets[i] = i > 1 ? f.offsets[i-1] : 0;
    return {f.names,f.result,f.uses,f.offsets};
}
