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
    // Compare digit runs as strings. Add-on names can have more digits
    // than a signed integer, and a zero prefix sorts like no number.
    while (*l == '0') ++l;
    while (*r == '0') ++r;
    const char *first = l, *second = r;
    while (*l >= '0' && *l <= '9') ++l;
    while (*r >= '0' && *r <= '9') ++r;
    if (l-first != r-second) return second==r || (first!=l && l-first < r-second);
    while (first<l) {
        if (*first != *second) return *first < *second;
        ++first;
        ++second;
    }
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

static void sortTitles(const WorkshopRecipes &d, const FinderSpace &f)
{
    // Stable merge. Offsets are still empty, so use them for the other run.
    const int size=d.itemCount-1;
    uint16_t *from=f.names, *to=f.offsets;
    for (int i=0;i<size;++i) from[i]=uint16_t(i+1);
    for (int width=1;width<size;width*=2) {
        for (int start=0;start<size;start+=2*width) {
            int mid=start+width < size ? start+width : size;
            int stop=mid+width < size ? mid+width : size;
            int left=start, right=mid;
            for (int i=start;i<stop;++i) {
                bool takeRight=left==mid || (right<stop && nameBefore(d,from[right],from[left]));
                to[i]=takeRight ? from[right++] : from[left++];
            }
        }
        uint16_t *tmp=from; from=to; to=tmp;
    }
    if (from!=f.names) for (int i=0;i<size;++i) f.names[i]=from[i];
}

static WorkshopIndex buildIndex(const WorkshopRecipes &d, uint16_t *all)
{
    const FinderSpace f(all,d);
    sortTitles(d,f);
    for (int i = 0; i < d.itemCount; ++i) f.result[i] = f.offsets[i] = 0;
    // Our own card comes before one of the game's, and a machine before both.
    if (d.recipeCount > d.ownCount) {
        // First exact output wins. Only a generic ingredient needs the
        // complete variant-aware search in recipeMaker.
        for (int i=d.ownCount;i<d.recipeCount;++i) {
            int made=d.recipes[i].output;
            if (!made || f.result[made] || !d.recipes[i].amount) continue;
            const auto &item=d.items[made];
            if (item.hint && *item.hint && recipePacks(&d,i)) continue;
            f.result[made]=uint16_t(i+1);
        }
        for (int i=1;i<d.itemCount;++i)
            if (workshopAnyPart(d.items[i].id,d.items[i].aux))
                f.result[i]=uint16_t(recipeMaker(&d,i,-1,-1)+1);
    }
    for (int i = 0; i < d.ownCount; ++i) f.result[d.recipes[i].output] = uint16_t(i+1);
    for (int i = 0; i < d.processCount; ++i) f.result[d.processes[i].product] = uint16_t(d.recipeCount+i+1);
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
