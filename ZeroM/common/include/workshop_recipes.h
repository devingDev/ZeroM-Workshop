#pragma once
#include <stddef.h>
#include <stdint.h>
#include "workshop_marks.h"

// The public view carries live engine item IDs, including native additions.
#define WORKSHOP_RECIPES_SERVICE "workshop.recipes.v13"
#define WORKSHOP_RECIPE_SYMBOLS "workshop.cards.symbols"

// Optional service, owned by MekanismMod. One immutable
// catalogue for the journal. Our own cards and items come first and fit in a
// byte, which the machine words need. The game's own recipes follow, read from
// its table once. Up to BOOK_ENTRIES in all. Item 0 denotes a blank
// grid slot. "icon" returns an existing 16x16 RGBA image or NULL. No game
// object or item stack may be followed by the display hook.
enum { WORKSHOP_ANY = 255 };  // as aux: any kind, like planks of every wood
typedef struct WorkshopRecipeItem {
    const char *name;  // English display name, up to 32 glyphs
    const char *hint;  // source tip for a material without a table recipe, up to 84 glyphs
    uint16_t id;       // zero for gases and water measured in mB
    uint8_t aux;
    uint8_t source;    // optional machine card for a process input
} WorkshopRecipeItem;

// Workshop 93 saved Find cursors by item index. Its plain torch (50:0)
// and the game's generic torch are separate entries. Keep both keys, but
// accept any valid facing as an ingredient. Both native recipes make 50:5.
static inline int workshopAnyPart(int id, int aux)
{
    return aux == WORKSHOP_ANY || (id == 50 && aux == 0);
}

// Number of usable item variants, e.g. six woods or six block facings.
static inline int workshopKinds(int id)
{
    static const uint8_t many[][2] = {
        {1,7}, {3,3}, {5,6}, {6,6}, {12,2}, {17,4}, {18,4}, {19,2}, {24,3}, {31,3}, {33,6}, {35,16}, {37,1}, {38,9}, {43,8}, {44,8}, {50,6}, {76,6},
        {95,16}, {97,6}, {98,4}, {125,6}, {126,6}, {131,3}, {139,2}, {145,3}, {155,3}, {159,16}, {160,16}, {161,2}, {162,2}, {168,3}, {171,16},
        {175,6}, {179,3}, {251,16}, {252,16}
    };
    if (id == 263) return 2;                // coal and charcoal
    if (id == 351 || id == 355) return 16;  // dyes, beds
    for (unsigned i = 0; i < sizeof many / sizeof *many; ++i) if (many[i][0] == id) return many[i][1];
    return 1;
}
// The data value of one such item in the hand.
static inline int workshopAux(const WorkshopRecipeItem *item) { return item->aux == WORKSHOP_ANY ? 0 : item->aux; }

// Call after checking the ID. Output stacks still require exact data.
static inline int workshopPartMatches(const WorkshopRecipeItem *part, int aux)
{
    if (!workshopAnyPart(part->id,part->aux)) return aux == part->aux;
    const int n = workshopKinds(part->id);
    return n == 1 || (unsigned)aux < (unsigned)n;
}

typedef struct WorkshopRecipe {
    WorkshopMarks marks;    // suggested first recipe for matching quest bits
    const char *station;    // native crafting menu group / column, up to 32 glyphs
    uint8_t category;       // zero based, contiguous sections
    uint16_t output;
    uint8_t amount;
    uint8_t shapeless;
    uint16_t cells[9];      // row major, top left aligned
    const char *note;       // optional warning or shortcut before spending supplies
} WorkshopRecipe;

// A processing example describes one material, without registering another
// craft. It cannot be submitted to the server as a table recipe. One unit
// of an infusion material may cover more than one batch.
typedef struct WorkshopSupply {
    uint8_t item;      // use the same artwork and links as table ingredients
    uint8_t batches;   // batches per portion, zero for an input that stays in the machine
    uint16_t amount;   // size of that portion, in items or mB
} WorkshopSupply;

// Machine examples are read-only. The first supply is the centre input.
// The face selects the role of the left slot and the order of the meters.
// Extra identifies an intermediate or water bucket. A refill can return
// an empty bucket to a different slot.
enum WorkshopFace {
    FACE_FUEL, FACE_COKE, FACE_CARBON, FACE_REDSTONE, FACE_DIAMOND,
    FACE_FILTER, FACE_HYDROGEN, FACE_OXYGEN, FACE_DISSOLVE, FACE_WASH,
    FACE_REACTION, FACE_REACTOR, FACE_BARREL, FACE_SEPARATOR, FACE_CLOCHE
};
typedef struct WorkshopLayout {
    uint8_t face, extra, guideRuns, returnItem;
    WorkshopMarks guides; // optional shortcuts from the matching quest guides
} WorkshopLayout;
typedef struct WorkshopProcess {
    uint8_t product, machine, yield;
    WorkshopSupply inputs[3];
    const char *steps;
    const char *tip;
    WorkshopLayout layout;
} WorkshopProcess;

// Quote whole batches for the shortfall. Keep one example visible when the
// player already has enough. No storage or inventory query happens here.
static inline int processBatches(const WorkshopProcess *p, int needed, int have)
{
    return needed > have && p->yield ? (needed - have + p->yield - 1) / p->yield : 1;
}
static inline int processCost(const WorkshopSupply *s, int batches)
{
    return s->batches ? (batches + s->batches - 1) / s->batches * s->amount : s->amount;
}

enum { RECIPE_KINDS = 9 };
typedef struct RecipeList {
    int size;
    uint16_t item[RECIPE_KINDS];
    uint8_t count[RECIPE_KINDS];
} RecipeList;

// Label ingredients in reading order. The grid and the controller share
// this order even when a recipe needs several of one material.
static inline RecipeList recipeList(const WorkshopRecipe *card)
{
    RecipeList list = {0, {0}, {0}};
    for (int i = 0; i < 9; ++i) {
        int item = card->cells[i];
        if (!item) continue;
        int row = 0;
        while (row < list.size && list.item[row] != item) ++row;
        if (row >= RECIPE_KINDS) continue;
        if (row == list.size) list.item[list.size++] = item;
        ++list.count[row];
    }
    return list;
}

// Only input can request a craft. The display sees a single published
// word: card + 1 (14 bits), an outcome (4) and two nine-cell supply masks.
// List mode uses the top 46 bits for crafts available on that page.
enum BenchStatus {
    BENCH_NONE, BENCH_CHECK, BENCH_READY, BENCH_STORAGE, BENCH_MISSING, BENCH_MISSING_STORAGE,
    BENCH_FULL, BENCH_MADE, BENCH_PROTECTED, BENCH_GAME, BENCH_MENU, BENCH_RETRY, BENCH_ERROR,
    BENCH_LISTED, BENCH_LIST_STORAGE, BENCH_MADE_STORAGE
};
enum BenchAction { BENCH_PREVIEW, BENCH_CRAFT, BENCH_CLEAR, BENCH_INACTIVE, BENCH_LIST };
enum { BENCH_GROUP_SLOTS = 46, BENCH_SUPPLY = 18 };
typedef uint64_t BenchWord;
typedef struct WorkshopBench {
    void (*request)(int recipe, enum BenchAction action);
    BenchWord reply;
    // The craft the player is gathering for: card + 1, or 0. Only input
    // writes job. The server answers about once a second, like a preview.
    BenchWord jobReply;
    uint32_t job;
    // What Square can do for the job at the machine in view. The server
    // writes offer. load gets the word the player saw, or it does nothing.
    uint32_t offer;
    void (*load)(uint32_t offer);
    // The card whose parts storage is making, and how that goes. Square on
    // a card with missing parts starts or stops it (BENCH_CRAFT).
    uint32_t order;
    const char *(*status)(int code);   // a machine's own words for ORDER_STUCK
    // In Creative everything is free. The server writes creative and answers
    // take in taken: 1 | count << 8 | a running number << 16, count 0 when
    // the bag is full. A count of 0 in take asks for a whole stack.
    uint32_t creative;
    void (*take)(int item, int count);
    void (*give)(int thing, int count);    // one thing of the Creative shelf, 0 for a whole stack
    uint32_t taken;
} WorkshopBench;

enum OrderKind {
    ORDER_NONE, ORDER_CHECK, ORDER_MAKING, ORDER_NEEDS, ORDER_MACHINE, ORDER_STUCK, ORDER_FULL, ORDER_AWAY, ORDER_READY
};
static inline uint32_t orderWord(enum OrderKind kind, int card, int item, int n)
{
    return (unsigned)kind | (unsigned)(card+1) << 4 | (unsigned)item << 12 | (unsigned)(n < 4095 ? n : 4095) << 20;
}
static inline enum OrderKind orderKind(uint32_t w, int card)
{
    return w && (int)(w >> 4 & 255) == card+1 ? (enum OrderKind)(w & 15) : ORDER_NONE;
}
static inline int orderItem(uint32_t w) { return w >> 12 & 255; }
static inline int orderCount(uint32_t w) { return w >> 20; }

enum LoadKind { LOAD_NONE, LOAD_ADD, LOAD_TAKE };
static inline uint32_t loadOffer(int kind, int item, int n, int left, int m)
{
    return (unsigned)kind | (unsigned)item << 2 | (unsigned)n << 10 | (unsigned)left << 17 | (unsigned)m << 25;
}
static inline int loadKind(uint32_t w) { return w & 3; }
static inline int loadItem(uint32_t w, int side) { return (w >> (side ? 17 : 2)) & 255; }
static inline int loadCount(uint32_t w, int side) { return (w >> (side ? 25 : 10)) & 127; }

static inline BenchWord benchResult(int recipe, enum BenchStatus state)
{
    return (unsigned)(recipe + 1) | ((unsigned)state << 14);
}
static inline enum BenchStatus benchStatus(BenchWord word, int recipe)
{
    return (word & 16383) == (unsigned)(recipe + 1) ? (enum BenchStatus)((word >> 14) & 15) : BENCH_NONE;
}
static inline int benchReady(enum BenchStatus state)
{
    return state == BENCH_READY || state == BENCH_STORAGE;
}
static inline int benchMade(enum BenchStatus state)
{
    return state == BENCH_MADE || state == BENCH_MADE_STORAGE;
}
static inline int benchListed(enum BenchStatus state)
{
    return state == BENCH_LISTED || state == BENCH_LIST_STORAGE;
}
// Group the nine costs by material in the order shown on the card. A bit per
// unit keeps exact bag and storage counts in the same atomic display update.
static inline int benchOffset(const RecipeList *list, int row)
{
    int start = BENCH_SUPPLY;
    for (int i = 0; i < row; ++i) start += list->count[i];
    return start;
}
static inline BenchWord benchSupply(const RecipeList *list, int row, int have, int stored)
{
    int start = benchOffset(list,row);
    return ((BenchWord)((1u << have) - 1) << start) | ((BenchWord)((1u << stored) - 1) << (start + 9));
}
static inline int benchFilled(BenchWord word, const RecipeList *list, int row)
{
    return __builtin_popcount((unsigned)(word >> benchOffset(list,row)) & ((1u << list->count[row]) - 1));
}
static inline int benchStored(BenchWord word, const RecipeList *list, int row)
{
    return benchFilled(word >> 9,list,row);
}
static inline uint64_t benchOffers(BenchWord word, int first)
{
    return benchListed(benchStatus(word,first)) ? word >> BENCH_SUPPLY : 0;
}

// Compact reverse index. The provider builds this once before publishing
// the catalogue. Scrolling never searches inventories or queries game objects.
// byName and uses hold item indices. byItem is the matching entry + 1, or 0
// for a gathered material. The offsets delimit each item's sorted uses.
typedef struct WorkshopIndex {
    const uint16_t *byName, *byItem, *uses;
    const uint16_t *offsets;
} WorkshopIndex;

static inline const char *workshopItemTitle(const WorkshopRecipeItem *item)
{
    const char *name = item->name;
    return !item->id && name[0] == 'm' && name[1] == 'B' && name[2] == ' ' ? name+3 : name;
}

// 16 x 16 in fifteen colours of its own (5 bits each of blue, green and red
// below the top bit). Ink 0 is clear. Two pixels per byte, the left one low.
typedef struct WorkshopPicture {
    uint16_t ink[16];
    uint8_t pixels[128];
} WorkshopPicture;

// Everything the game's Creative menu holds, in its order. Potions and books
// carry data of their own, so only the server knows how to make one.
typedef struct WorkshopThing {
    const char *name;
    uint16_t picture;       // number in pictures
    uint8_t group;
} WorkshopThing;

typedef struct WorkshopRecipes {
    const WorkshopRecipeItem *items;
    const WorkshopRecipe *recipes;
    const char *const *categories;
    int itemCount, recipeCount, categoryCount;
    const uint8_t *(*icon)(int id, int aux);
    WorkshopBench *bench;
    const WorkshopProcess *processes;
    int processCount;
    const WorkshopIndex *index;
    int ownCount, ownCategories;    // the first cards and groups are written by hand, the rest is the game's
    int ownItems;
    // One per item, then those of the shelf. NULL without the game's sheets.
    const WorkshopPicture *pictures;
    const WorkshopThing *shelf;
    const char *const *shelfNames;
    int shelfCount, shelfGroups;
} WorkshopRecipes;

typedef struct RecipeRange { int first, last; } RecipeRange;
static inline RecipeRange recipeRange(const WorkshopRecipes *data, int index)
{
    int category = data->recipes[index].category;
    RecipeRange range = {index,index};
    while (range.first && data->recipes[range.first-1].category == category) --range.first;
    while (range.last+1 < data->recipeCount && data->recipes[range.last+1].category == category) ++range.last;
    return range;
}

// The game's groups are long. Their pictures come in pages, and one answer
// about what can be made covers one page.
enum { RECIPE_PAGE = 45 };
static inline RecipeRange recipeSheet(const WorkshopRecipes *data, int index)
{
    RecipeRange range = recipeRange(data,index);
    if (index < data->ownCount) return range;
    range.first = index - (index - range.first) % RECIPE_PAGE;
    if (range.last > range.first + RECIPE_PAGE-1) range.last = range.first + RECIPE_PAGE-1;
    return range;
}

// Does this card only pack or unpack its one material, like nine nuggets for
// an ingot? Another card then leads straight back.
static inline int recipePacks(const WorkshopRecipes *data, int index)
{
    RecipeList list = recipeList(&data->recipes[index]);
    if (list.size != 1) return 0;
    for (int i = 0; i < data->recipeCount; ++i) {
        if (data->recipes[i].output != list.item[0]) continue;
        RecipeList from = recipeList(&data->recipes[i]);
        if (from.size == 1 && from.item[0] == data->recipes[index].output) return 1;
    }
    return 0;
}

// Single-card replies use bits 16..33 for quantities. The next three
// describe wood in reach, from 1 (oak) to 6 (dark oak). Never read this
// on a list, which needs every high bit for its check marks.
enum { BENCH_WOOD = BENCH_SUPPLY + 18 };
static inline int plankCard(const WorkshopRecipes *data, BenchWord reply, int from, int item)
{
    if (item <= 0 || item >= data->itemCount || data->items[item].id != 5 ||
        data->items[item].aux != WORKSHOP_ANY || from < 0 || from >= data->recipeCount) return -1;
    enum BenchStatus status = benchStatus(reply,from);
    int aux = (int)((reply >> BENCH_WOOD) & 7) - 1;
    if (aux < 0 || aux > 5 || status == BENCH_NONE || benchListed(status)) return -1;
    for (int i = data->ownCount; i < data->recipeCount; ++i) {
        const WorkshopRecipe *card = &data->recipes[i];
        const WorkshopRecipeItem *out = &data->items[card->output];
        if (out->id == 5 && out->aux == aux && card->amount == 4 && i != from) return i;
    }
    return -1;
}

// The card that makes an item, or -1. Skip the card being read, and its
// parent when the item can also be gathered.
static inline int recipeMaker(const WorkshopRecipes *data, int item, int except, int parent)
{
    if (item <= 0 || item >= data->itemCount) return -1;
    const WorkshopRecipeItem *part = &data->items[item];
    const char *hint = part->hint;
    const int generic = workshopAnyPart(part->id,part->aux);
    for (int i = 0; i < data->recipeCount; ++i) {
        int made = data->recipes[i].output;
        // A generic ingredient has a default card even without a live quote.
        if (made != item && (!generic || i < data->ownCount || data->items[made].id != part->id ||
                             !workshopPartMatches(part,data->items[made].aux))) continue;
        if (!data->recipes[i].amount || i == except) continue;
        if (i >= data->ownCount && hint && *hint && recipePacks(data,i)) continue;
        // Avoid bouncing between unpacking a block and packing ingots.
        // Show the natural source when the reverse recipe leads back.
        if (i == parent && hint && *hint) continue;
        return i;
    }
    return -1;
}
// A card whose parts are not all there: the order for it shows and stops from
// anywhere, a new one needs the storage in reach.
static inline int benchLacks(enum BenchStatus s) { return s == BENCH_MISSING || s == BENCH_MISSING_STORAGE; }
// Storage can fetch the parts of every card but the ones that only unpack a
// block: it would pack the block out of what the card gives.
static inline int recipeOrders(const WorkshopRecipes *data, int index)
{
    if (index >= data->ownCount) return 0;      // the game's recipes: from what is there
    RecipeList list = recipeList(&data->recipes[index]);
    if (list.size != 1 || data->recipes[index].amount <= list.count[0]) return 1;
    for (int i = 0; i < data->recipeCount; ++i) {
        if (data->recipes[i].output != list.item[0] || !data->recipes[i].amount) continue;
        RecipeList from = recipeList(&data->recipes[i]);
        if (from.size == 1 && from.item[0] == data->recipes[index].output) return 0;
    }
    return 1;
}

static inline const WorkshopProcess *recipeProcess(const WorkshopRecipes *data, int item)
{
    if (!data->processes || item <= 0 || item >= data->itemCount) return NULL;
    for (int i = 0; i < data->processCount; ++i) {
        const WorkshopProcess *process = &data->processes[i];
        if (process->product == item && process->yield && process->machine &&
            process->machine < data->itemCount) return process;
    }
    return NULL;
}

static inline int processRows(const WorkshopRecipes *data, const WorkshopProcess *step)
{
    int rows = 0;
    while (rows < 3 && step->inputs[rows].item && step->inputs[rows].item < data->itemCount) ++rows;
    return rows;
}
