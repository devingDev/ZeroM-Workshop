// The game's own crafting recipes for the journal. The planner takes them one
// by one, as the game lists them, and writes cards behind our own ones. No
// game calls here, so the PC tests can feed it the recipes read from a Vita.
#pragma once
#include "workshop_recipe_data.h"

namespace gameRecipes {
// Groups of the game's recipe book, and where they stand behind our own.
enum { GROUPS = 7 };
static constexpr const char *groupNames[GROUPS] = {"Building", "Decoration", "Redstone", "Transport", "Tools", "Armor", "Food"};
static int groupOf(int game)
{
    static const uint8_t order[] = {0,4,6,5,2,3,1,1};   // structures, tools, food, armour, mechanisms, transport, decoration, beds
    return game >= 0 && game < 8 ? order[game] : -1;
}

struct Source {
    int group;              // the game's number
    bool shapeless;
    int id, aux, count;     // what comes out
    uint32_t cells[9];      // id | data << 24, data 255 takes any
};

// What such parts are called when several kinds do. English, like our cards.
static const char *looseName(int id)
{
    static const struct { uint16_t id; const char *name; } names[] = {
        {1,"Any Stone"}, {3,"Any Dirt"}, {5,"Wooden Planks"}, {6,"Any Sapling"}, {12,"Any Sand"}, {17,"Any Log"}, {18,"Any Leaves"},
        {19,"Any Sponge"}, {24,"Any Sandstone"}, {35,"Any Wool"}, {38,"Any Flower"}, {50,"Torch"}, {76,"Redstone Torch"}, {131,"Tripwire Hook"}, {44,"Any Stone Slab"}, {95,"Any Stained Glass"},
        {98,"Any Stone Bricks"}, {126,"Any Wooden Slab"}, {155,"Any Quartz Block"}, {159,"Any Terracotta"}, {160,"Any Glass Pane"},
        {162,"Any Dark Log"}, {168,"Any Prismarine"}, {171,"Any Carpet"}, {179,"Any Red Sandstone"}, {251,"Any Concrete"},
        {252,"Any Concrete Powder"}, {263,"Coal or Charcoal"}, {351,"Any Dye"}, {355,"Any Bed"}
    };
    for (const auto &n : names) if (n.id == id) return n.name;
    return nullptr;
}

// Where a part comes from when no card makes it, or only a packed block does.
static const char *hintOf(int id, int aux)
{
    static const struct { uint16_t id; int8_t aux; const char *text; } hints[] = {
        {1,0,"Smelt cobblestone in a furnace, or mine stone with Silk Touch."}, {1,-1,"Mine it with a pickaxe. Diorite, granite and andesite lie between the stone."},
        {3,-1,"Dig it up almost anywhere."}, {6,-1,"Leaves drop saplings when they fall or are cut."},
        {12,-1,"Dig it at beaches and in deserts. Red sand lies in the mesa."}, {13,-1,"Dig it under water and in caves."},
        {17,-1,"Chop a tree. Left or Right on the planks card changes wood."}, {162,-1,"Chop a tree in the savanna or in a dark forest."}, {30,-1,"Cut cobwebs in mineshafts with a sword or shears."},
        {24,-1,"Dig it below the sand of a desert."}, {37,-1,"Pick it in the grass."}, {38,-1,"Pick it in the grass. Each biome has its own flowers."},
        {39,-1,"Find it in dark caves, swamps and the Nether."}, {40,-1,"Find it in dark caves, swamps and the Nether."},
        {49,-1,"Pour water over lava and mine it with a diamond pickaxe."}, {81,-1,"Cut cactus in the desert. It hurts to touch."},
        {82,-1,"Dig for clay under shallow water."}, {86,-1,"Find pumpkins in the grass, or grow them on a farm."}, {87,-1,"Mine it in the Nether."},
        {106,-1,"Cut vines in the jungle or a swamp with shears."}, {111,-1,"Pick it up from the water of a swamp."}, {121,-1,"Mine it in the End."},
        {172,-1,"Smelt clay blocks in a furnace."}, {455,-1,"A young turtle drops it when it grows up."}, {464,-1,"Fish for it, or take it from a drowned."}, {463,-1,"Buried treasure. Follow the map from a shipwreck."},
        {1025,-1,"Find pumpkins in the grass, or grow them on a farm."}, {1063,-1,"Use an axe on a log."}, {1064,-1,"Use an axe on a log."},
        {1065,-1,"Use an axe on a log."}, {1066,-1,"Use an axe on a log."}, {1067,-1,"Use an axe on a log."}, {1068,-1,"Use an axe on a log."},
        {174,-1,"Mine it in the snowy biomes with Silk Touch."}, {175,-1,"Pick the tall plants of the forests and plains."},
        {260,-1,"Oak leaves drop apples when they fall or are cut."}, {263,1,"Smelt a log in a furnace."}, {263,-1,"Mine coal ore."}, {287,-1,"Hunt spiders, or cut cobwebs."},
        {289,-1,"Hunt creepers."}, {295,-1,"Break tall grass."}, {296,-1,"Grow wheat on farmland beside water."}, {318,-1,"Dig gravel. Now and then flint drops out."},
        {319,-1,"Hunt pigs."}, {332,-1,"Dig snow with a shovel."}, {334,-1,"Hunt cows, horses and llamas."}, {335,-1,"Use an empty bucket on a cow."},
        {336,-1,"Smelt a clay ball in a furnace."}, {337,-1,"Dig for clay under shallow water."}, {338,-1,"Cut sugar cane beside water."},
        {341,-1,"Hunt slimes in a swamp at night."}, {344,-1,"Collect the eggs that chickens lay."}, {348,-1,"Break glowstone under the roof of the Nether."},
        {349,-1,"Catch it with a fishing rod."}, {351,0,"Hunt squids for their ink."}, {351,2,"Smelt a cactus in a furnace."}, {351,3,"Pick the pods on jungle trees."},
        {351,4,"Mine lapis ore deep underground."}, {352,-1,"Hunt skeletons."}, {360,-1,"Grow melons on a farm."}, {367,-1,"Zombies drop it."},
        {368,-1,"Hunt Endermen at night."}, {369,-1,"Hunt Blazes in a Nether fortress."}, {370,-1,"Hunt Ghasts in the Nether."}, {371,-1,"Hunt zombie pigmen, or craft it from a gold ingot."},
        {372,-1,"Find it in a Nether fortress."}, {375,-1,"Hunt spiders."}, {388,-1,"Trade with villagers or mine emerald ore in the mountains."},
        {391,-1,"Zombies drop carrots now and then. Villages grow them."}, {392,-1,"Zombies drop potatoes now and then. Villages grow them."},
        {393,-1,"Bake a potato in a furnace."}, {397,-1,"Defeat Wither Skeletons."}, {399,-1,"Defeat the Wither."}, {405,-1,"Smelt netherrack in a furnace."},
        {406,-1,"Mine quartz ore in the Nether."}, {409,-1,"Hunt Guardians at an ocean monument."}, {410,-1,"Hunt Guardians at an ocean monument."},
        {412,-1,"Cook a rabbit in a furnace."}, {415,-1,"Hunt rabbits."}, {433,-1,"Smelt a chorus fruit in a furnace."}, {434,-1,"Grow it on a farm. Villages have the seeds."},
        {450,-1,"Hunt Shulkers in an End city."}, {264,-1,"Mine diamond ore near bedrock with an iron pickaxe or better."}
    };
    for (const auto &h : hints) if (h.id == id && (h.aux < 0 || h.aux == aux || aux == WORKSHOP_ANY)) return h.text;
    return "";
}

// The screen's font has plain letters only.
static int plainName(char *to, int cap, const uint16_t *from, int n)
{
    int k = 0;
    for (int i = 0; i < n; ++i) {
        const unsigned c = from[i];
        const char *more = nullptr;
        char one[2] = {char(c),0};
        if (c >= 32 && c < 127) more = one;
        else if (c == 0xC4) more = "Ae";
        else if (c == 0xD6) more = "Oe";
        else if (c == 0xDC) more = "Ue";
        else if (c == 0xE4) more = "ae";
        else if (c == 0xF6) more = "oe";
        else if (c == 0xFC) more = "ue";
        else if (c == 0xDF) more = "ss";
        else if (c >= 0xC0 && c <= 0xFF) {
            static const char base[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
            one[0] = base[c-0xC0];
            more = one;
        }
        else if (c == 0x2019) more = "'";
        for (; more && *more && k < cap-1; ++more) to[k++] = *more;
    }
    while (k && to[k-1] == ' ') --k;
    to[k] = 0;
    return k;
}

enum { CARDS = 6144, ITEMS = 6400, NAME = 33, TEXT = ITEMS*NAME };
static_assert(CARDS + sizeof workshop_recipes::data::processes / sizeof *workshop_recipes::data::processes < 16000, "a page number has fourteen bits");

struct Book {
    WorkshopRecipeItem items[ITEMS];
    WorkshopRecipe cards[CARDS];
    uint16_t order[CARDS];               // while sorting
    const char *categories[sizeof workshop_recipes::data::categories / sizeof *workshop_recipes::data::categories + GROUPS];
    uint16_t index[3*ITEMS + CARDS*RECIPE_KINDS + 512*RECIPE_KINDS];
    char text[TEXT];
    WorkshopIndex found;
    WorkshopRecipes all;
    int nItems, nCards, own, used, dropped;

    // The Finder's backing array is idle until the book and shelf have
    // finished loading. Borrow it for two temporary chained indexes. Slot
    // zero means absent. Card links store position+1, items start at one.
    enum { BUCKETS = 8192, NEXT = BUCKETS, FIRST = NEXT+ITEMS, MORE = FIRST+ITEMS };
    static_assert(MORE+CARDS <= sizeof index/sizeof *index, "catalogue workspace");
    static int bucket(int id, int aux) {
        return (((unsigned)id*257u + (unsigned)aux)*2654435769u) >> 19;
    }
    int lookup(int id, int aux) const {
        for (int i=index[bucket(id,aux)];i;i=index[NEXT+i])
            if (items[i].id == id && items[i].aux == aux) return i;
        return 0;
    }
    void link(int pos) {
        auto &head = index[bucket(items[pos].id,items[pos].aux)];
        index[NEXT+pos] = head;
        head = uint16_t(pos);
    }
    void rewind(int begin) {
        // Only the failed card's newly named items have been linked.
        while (nItems>begin) {
            --nItems;
            auto &it=items[nItems];
            index[bucket(it.id,it.aux)] = index[NEXT+nItems];
        }
    }
    void start(const WorkshopRecipes &ours)
    {
        all = ours;
        nItems = ours.itemCount;
        own = nCards = ours.recipeCount;
        used = dropped = 0;
        for (int i = 0; i < nItems; ++i) items[i] = ours.items[i];
        for (int i = 0; i < nCards; ++i) cards[i] = ours.recipes[i];
        for (int i=0;i<BUCKETS;++i) index[i]=0;
        for (int i=0;i<ITEMS;++i) index[FIRST+i]=0;
        for (int i=nItems-1;i>0;--i) if (items[i].id) link(i);
    }

    static bool sameKind(const WorkshopRecipeItem &item, int id, int aux)
    {
        return item.id == id && (item.aux == aux || item.aux == WORKSHOP_ANY || aux == WORKSHOP_ANY);
    }
    // "Any" of something that has one kind only is that kind.
    static int auxOf(int id, int aux) { return aux != WORKSHOP_ANY || workshopKinds(id) > 1 ? aux : 0; }

    // We may have written this very card by hand, with more to say about it.
    bool ours(const Source &s) const
    {
        for (int c = 0; c < own; ++c) {
            const WorkshopRecipe &card = cards[c];
            if (card.amount != s.count || !sameKind(items[card.output],s.id,s.aux)) continue;
            unsigned open = 0;
            for (int k = 0; k < 9; ++k) if (s.cells[k]) open |= 1u << k;
            bool same = true;
            for (int i = 0; same && i < 9; ++i) if (card.cells[i]) {
                same = false;
                for (int k = 0; !same && k < 9; ++k)
                    if ((open >> k & 1) && sameKind(items[card.cells[i]],s.cells[k] & 0xFFFFFF,auxOf(s.cells[k] & 0xFFFFFF,s.cells[k] >> 24))) {
                        open &= ~(1u << k);
                        same = true;
                    }
            }
            if (same && !open) return true;
        }
        return false;
    }

    // Names come from the game: name(id,aux,text,cap) returns the length.
    template<class Names> int item(int id, int aux, Names &&name)
    {
        aux = auxOf(id,aux);
        if (int i=lookup(id,aux)) return i;
        if (nItems == ITEMS || TEXT - used < NAME || id <= 0 || id > 0xFFFF || aux < 0 || aux > 255) return 0;
        const char *title = aux == WORKSHOP_ANY ? looseName(id) : nullptr;
        if (!title) {
            const int n = name(id,aux == WORKSHOP_ANY ? 0 : aux,text+used,int(NAME));
            if (n <= 0) return 0;
            title = text+used;
            used += n+1;
        }
        items[nItems] = {title,hintOf(id,aux),uint16_t(id),uint8_t(aux),0};
        link(nItems);
        return nItems++;
    }

    template<class Names> void add(const Source &s, Names &&name)
    {
        const int group = groupOf(s.group);
        if (group < 0 || s.id <= 0 || s.count < 1 || s.count > 64 || ours(s)) return;
        WorkshopRecipe card = {};
        card.station = "";
        card.category = uint8_t(all.categoryCount + group);
        card.amount = uint8_t(s.count);
        card.shapeless = s.shapeless;
        const int items0 = nItems, used0 = used;
        bool ok = nCards < CARDS;
        for (int k = 0; ok && k < 9; ++k) if (s.cells[k])
            ok = (card.cells[k] = uint16_t(item(s.cells[k] & 0xFFFFFF,s.cells[k] >> 24,name))) != 0;
        if (ok) ok = (card.output = uint16_t(item(s.id,s.aux < 0 ? 0 : s.aux,name))) != 0;
        int cells = 0;
        const RecipeList list = recipeList(&card);
        for (int k = 0; k < 9; ++k) cells += card.cells[k] != 0;
        for (int r = 0; r < list.size; ++r) cells -= list.count[r];
        if (!ok || cells || !list.size) {      // incomplete card or no room
            rewind(items0);
            used = used0;
            ++dropped;
            return;
        }
        auto &head=index[FIRST+card.output];
        for (int n=head;n;n=index[MORE+n-1]) {   // the game lists some twice
            int c=n-1;
            const WorkshopRecipe &old = cards[c];
            bool same = old.output == card.output && old.amount == card.amount;
            for (int k = 0; same && k < 9; ++k) same = old.cells[k] == card.cells[k];
            if (same) return;
        }
        index[MORE+nCards] = head;
        head = uint16_t(nCards+1);
        cards[nCards++] = card;
    }

    // Sort into our groups, in the game's order within one, and find links.
    const WorkshopRecipes &finish(bool finalize = true)
    {
        int n = own;
        for (int g = 0; g < GROUPS; ++g)
            for (int c = own; c < nCards; ++c) if (cards[c].category == all.categoryCount + g) order[n++] = uint16_t(c);
        // Follow each circle of moves once.
        for (int i = own; i < nCards; ++i) {
            int from = order[i];
            while (from < i) from = order[from];
            if (from == i) continue;
            const WorkshopRecipe swap = cards[i];
            cards[i] = cards[from];
            cards[from] = swap;
        }
        n = 0;
        for (; n < all.categoryCount; ++n) categories[n] = all.categories[n];
        for (int g = 0; g < GROUPS; ++g) {
            bool any = false;
            for (int c = own; c < nCards; ++c) any |= cards[c].category == n;
            // An empty group would leave a hole, so close it.
            if (any) { categories[n] = groupNames[g]; ++n; }
            else for (int c = own; c < nCards; ++c) if (cards[c].category > n) --cards[c].category;
        }
        all.ownCount = own;
        all.ownCategories = all.categoryCount;
        all.items = items;
        all.itemCount = nItems;
        all.recipes = cards;
        all.recipeCount = nCards;
        all.categories = categories;
        all.categoryCount = n;
        all.index = nullptr;
        if (finalize) indexCards();
        return all;
    }
    // The catalogue has finished adding names. Keep Creative-only titles in
    // its spare tail. If needed the caller appends the rest to the shelf.
    int spareNames() const { return (TEXT-used)/NAME; }
    int extraBytes(int unknown) const {
        return unknown > spareNames() ? (unknown-spareNames())*NAME : 0;
    }
    char *nextName(int i, char *extra) {
        return i < spareNames() ? text + used + i*NAME : extra + (i-spareNames())*NAME;
    }
    void indexCards() {
        found = workshop_recipes::buildIndex(all,index);
        all.index = &found;
    }
};
} // namespace gameRecipes
