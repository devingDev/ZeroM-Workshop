// Reads the game's crafting table once, on the server thread. By then every
// mod has added its recipes and items. Our cards stay in front, so numbers
// that were handed out before still mean the same card.
#include "game_recipes.h"
#include "pictures.inc"

namespace gameRecipes {
static const uint32_t RECIPES = 0x81DA6570;           // Recipes *: the vectors of Recipe *, then the plain tables
static const uint32_t VT_SHAPED = 0x81D4F880, VT_SHAPELESS = 0x81D4F8BC, FN_HOVER_NAME = 0x812137D8;
enum { RECIPE_RESULT = 5, RECIPE_GROUP = 8, TABLES = 0x50, RECORD = 0x28, RECORD_GRID = 0x20 };
static Book *book;

static int stackName(SharedPtr &stack, char *to, int cap)
{
    GameWString name = {};
    int n = 0;
    if (stack.ptr) {
        gameFn<void (*)(GameWString *, void *)>(FN_HOVER_NAME)(&name,stack.ptr);
        const uint32_t size = name.raw[5];
        const uint16_t *text = name.raw[6] < 8 ? reinterpret_cast<uint16_t *>(&name.raw[1]) : reinterpret_cast<uint16_t *>(name.raw[1]);
        if (size && size < 256 && text) n = plainName(to,cap,text,int(size));
        gameFn<void (*)(GameWString *)>(FN_WSTRING_DTOR)(&name);
    }
    return n;
}
static int gameName(int id, int aux, char *to, int cap)
{
    void *item = itemById(id);
    if (!item || itemIdOf(item) != id) return 0;
    SharedPtr stack = sharedStack(item,1,aux);
    const int n = stackName(stack,to,cap);
    release(stack);
    return n;
}

// Inside the loader's own memory. The system has next to none left.
static void *pages(const char *what, uint32_t size)
{
    auto keep = reinterpret_cast<void *(*)(const char *, uint32_t)>(zm->getService ? zm->getService("zerom.memory.v1") : nullptr);
    void *memory = keep ? keep(what,size) : nullptr;
    LOG("%s: %u KiB%s",what,unsigned(size+1023)/1024,memory ? "" : " REFUSED");
    return memory;
}

// The Creative menu: eight tabs, each with some of the game's lists. An entry
// is an object that makes its stack afresh.
static const uint32_t CREATIVE_TABS = 0x81DAA81C, CREATIVE_LISTS = 0x81DDE8D0;
enum { TABS = 8, THINGS = 6912 };
static constexpr const char *tabNames[TABS] = {"Building", "Decoration", "Redstone", "Materials", "Food", "Tools", "Brewing", "Other"};
struct Shelf {
    WorkshopThing things[THINGS];
    void *makers[THINGS];
    const char *names[TABS];
    int count, groups, used, drawn;
};
static Shelf *shelf;

template<class F> static void eachThing(F &&f)
{
    void **tabs = *static_cast<void ***>(gameData(CREATIVE_TABS));
    for (int t = 0; tabs && t < TABS; ++t) {
        const int *lists = tabs[t] ? field<const int *>(tabs[t],0xC) : nullptr;
        for (int i = 0; lists && i < field<int>(tabs[t],8); ++i) {
            char *list = static_cast<char *>(gameData(CREATIVE_LISTS)) + 16*lists[i];
            void **p = field<void **>(list,4), **end = field<void **>(list,8);
            for (; p && p < end; ++p) if (*p) f(t,*p);
        }
    }
}
static SharedPtr shelfStackOf(void *maker)
{
    SharedPtr made = {};
    vslot<void (*)(SharedPtr *, void *)>(maker,0)(&made,maker);
    return made;
}

static int knownItem(const Slot &s)
{
    const int id = s.item && !s.tagged ? itemIdOf(s.item) : 0;
    return id > 0 ? book->lookup(id,s.aux) : 0;
}

// Pictures of the items first, then those of things that no card uses.
static void fillShelf(WorkshopRecipes &all)
{
    int most = 0;
    eachThing([&](int, void *) { ++most; });
    if (most > THINGS) most = THINGS;
    // Things that are also in the catalogue share its picture. Two in five do not.
    int room = all.itemCount;
    eachThing([&](int, void *maker) {
        SharedPtr stack = shelfStackOf(maker);
        const Slot s = stackView(stack);
        room += s.item && !knownItem(s);
        release(stack);
    });
    auto *art = static_cast<WorkshopPicture *>(pages("workshop_pictures",uint32_t(room)*sizeof(WorkshopPicture)));
    int blank = 0;
    if (art) {
        sceClibMemset(art,0,sizeof *art);
        for (int i = 1; i < all.itemCount; ++i) {
            const auto &item = all.items[i];
            SharedPtr stack = item.id && itemById(item.id) ? sharedStack(itemById(item.id),1,workshopAux(&item)) : SharedPtr();
            if (!pictures::picture(item.id,workshopAux(&item),stack,art[i]) && item.id) { ++blank; LOG("no picture of %s, %d:%d",item.name,item.id,item.aux); }
            release(stack);
        }
        all.pictures = art;
    }
    // Uncraftable Studio items still need names, even in a full shelf.
    const int unknown = room-all.itemCount < most ? room-all.itemCount : most;
    shelf = static_cast<Shelf *>(pages("workshop_shelf",sizeof(Shelf)+book->extraBytes(unknown)));
    if (!shelf) return;
    char *overflow = reinterpret_cast<char *>(shelf+1);
    int tab = -1, drawn = all.itemCount;
    shelf->count = shelf->groups = shelf->used = 0;
    eachThing([&](int t, void *maker) {
        if (shelf->count == most) return;
        SharedPtr stack = shelfStackOf(maker);
        const Slot s = stackView(stack);
        const int id = s.item ? itemIdOf(s.item) : 0;
        if (id > 0) {
            const int known = knownItem(s);
            WorkshopThing &thing = shelf->things[shelf->count];
            thing.name = nullptr;
            if (known) thing.name = all.items[known].name;
            else if (shelf->used < unknown) {
                char *text = book->nextName(shelf->used,overflow);
                if (stackName(stack,text,NAME) > 0) { thing.name = text; ++shelf->used; }
            }
            if (thing.name) {
                if (t != tab) { tab = t; shelf->names[shelf->groups++] = tabNames[t]; }
                thing.group = uint8_t(shelf->groups-1);
                thing.picture = uint16_t(known);
                if (!known && art && drawn < room) {
                    if (!pictures::picture(id,s.aux,stack,art[drawn])) { ++blank; LOG("no picture of %s, %d:%d",thing.name,id,s.aux); }
                    thing.picture = uint16_t(drawn++);
                }
                shelf->makers[shelf->count++] = maker;
            }
        }
        release(stack);
    });
    all.shelf = shelf->things;
    all.shelfNames = shelf->names;
    all.shelfCount = shelf->count;
    all.shelfGroups = shelf->groups;
    LOG("%d things in Creative, %d pictures, %d without",shelf->count,drawn-1,blank);
}

static bool read(Source &s, void *recipe, const uint32_t *record)
{
    const uint32_t vt = uint32_t(uintptr_t(*static_cast<void **>(recipe)) - zm->gameTextBase + IDA_TEXT);
    const uint32_t *grid = reinterpret_cast<const uint32_t *>(record[RECORD_GRID/4]);
    if ((vt != VT_SHAPED && vt != VT_SHAPELESS) || !grid) return false;
    void *out = vslot<void *(*)(void *)>(recipe,RECIPE_RESULT)(recipe);
    // Tipped arrows and banners carry more than a number. The table keeps those.
    if (!out || !field<void *>(out,II_ITEM) || field<void *>(out,II_TAG)) return false;
    s.group = vslot<int (*)(void *)>(recipe,RECIPE_GROUP)(recipe);
    s.shapeless = vt == VT_SHAPELESS;
    s.id = itemIdOf(field<void *>(out,II_ITEM));
    s.aux = field<int>(out,II_AUX);
    s.count = field<int>(out,II_COUNT);
    // The game packs damage in the high byte and a physical item number
    // below it. Recipe matching uses the same symbols as itemIdOf above.
    for (int i = 0; i < 9; ++i)
        s.cells[i] = (grid[i] & 0xff000000u) | wsids::localItem(grid[i] & 0xffffffu);
    return true;
}

static const uint8_t *publicIcon(int id,int aux) { return recipeIcon(wsids::localItem(id),aux); }

// Both views share recipe rows, pictures and keys. Publish immutable arrays
// so a client already reading the starter cards can finish after world load.
static void publish(WorkshopRecipes &source, bool complete)
{
    zm->registerService(WORKSHOP_RECIPE_SYMBOLS,&source);
    static WorkshopRecipes views[2];
    auto &dest = views[complete ? 1 : 0];
    const size_t size = sizeof(WorkshopRecipeItem) * unsigned(source.itemCount);
    auto *items = static_cast<WorkshopRecipeItem *>(pages(complete ? "workshop_ext" : "workshop_base", size));
    if (!items) return;
    for (int i = 0; i < source.itemCount; ++i) {
        items[i] = source.items[i];
        items[i].id = uint16_t(wsids::gameItem(items[i].id));
    }
    dest = source;
    dest.items = items;
    dest.icon = publicIcon;
    zm->registerService(WORKSHOP_RECIPES_SERVICE,&dest);
}

static void load()
{
    static bool tried;
    if (tried) return;
    tried = true;
    char *all = *static_cast<char **>(gameData(RECIPES));
    if (!all) return;
    void **first = field<void **>(all,4), **last = field<void **>(all,8);
    const char *table = field<char *>(all,TABLES);
    if (!first || last <= first || last - first > 10000 || !table) return;
    const uint64_t begin = sceKernelGetProcessTimeWide();
    book = static_cast<Book *>(pages("workshop_cards",sizeof(Book)));
    if (!book) return;
    book->start(recipeBook);
    Source s;
    for (int i = 0; first + i < last; ++i)
        if (first[i] && read(s,first[i],reinterpret_cast<const uint32_t *>(table + RECORD*i))) book->add(s,gameName);
    book->finish(false);
    auto packs = static_cast<const ZeroMPacks *>(zm->getService ? zm->getService(ZEROM_PACKS_SERVICE) : nullptr);
    if (packs && packs->version >= 1 && packs->bytes >= sizeof(ZeroMPacks))
        pictures::packBlock = packs->blockFor;
    fillShelf(book->all);
    book->indexCards();
    const WorkshopRecipes *full = &book->all;
    for (int i = full->ownItems; i < full->itemCount; ++i)
        if (!full->index->byItem[i] && !*full->items[i].hint) LOG("no way to %s, %d:%d",full->items[i].name,full->items[i].id,full->items[i].aux);
    __atomic_store_n(&recipeBookNow,full,__ATOMIC_RELEASE);
    publish(book->all,true);
    LOG("%d recipes of the game in %d groups, %d items, %d dropped, %d ms",full->recipeCount - full->ownCount,
        full->categoryCount - full->ownCategories,full->itemCount-1,book->dropped,int((sceKernelGetProcessTimeWide()-begin)/1000));
}
} // namespace gameRecipes
static SharedPtr shelfStack(int thing)
{
    const auto *s = gameRecipes::shelf;
    return s && thing >= 0 && thing < s->count ? gameRecipes::shelfStackOf(s->makers[thing]) : SharedPtr();
}
