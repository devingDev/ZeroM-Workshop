// Recipe cards borrow the journal canvas. Resolve art from the immutable
// catalogue on a page change only. A key works even without item textures.
#include "../../common/include/workshop_marks.h"
#include "order_text.h"

static const char *recipeStatusText(const WorkshopRecipe *card, enum BenchStatus state);

static void processIcon(const WorkshopRecipes *data, int item, int x, int y);

// "+64 added" once Square took something in Creative, or NULL.
static const char *takenText(char *text)
{
    int n = bookTaken >> 8 & 255;
    if (!bookTaken) return NULL;
    if (n) sceClibSnprintf(text,16,"+%d added",n);
    else sceClibSnprintf(text,16,"Bag full");
    return text;
}
// The same two in one word, for the replay of a page on the PC. 0 in Survival.
static uint32_t bookFreeWord(uint32_t creative, uint32_t taken) { return creative ? 1u | (taken ? 2u : 0) | (taken & 0xff00u) : 0; }
static int takenColor(void) { return bookTaken >> 8 & 255 ? WB_GREEN : WB_ROSE; }

#include "workshop_finder_view.inc"

// The game's groups are long, and everybody knows a door from a boat. Five
// rows of nine pictures, with the name and the parts of the one selected.
static void catalogueGrid(const WorkshopRecipes *data, int index, RecipeRange sheet, uint64_t offers, int side)
{
    int thing = bookThing(data,index);
    for (int i = sheet.first; i <= sheet.last; ++i) {
        int at = i - sheet.first, x = 110 + at%GRID_ACROSS*26, y = 27 + at/GRID_ACROSS*25, selected = i == index && !side;
        int ready = thing < 0 && !bookFree && (offers >> at & 1);
        bookFill(x,y,25,24,selected ? WB_LIP : ready ? WB_EMERALD : WB_PAPER);
        if (selected) bookFrame(x,y,25,24,WB_GOLD);
        if (thing >= 0) {
            const WorkshopThing *t = &data->shelf[bookThing(data,i)];
            if (t->picture && t->picture < data->itemCount) processIcon(data,t->picture,x+5,y+4);
            else if (!data->pictures || !bookPicture(x+5,y+4,&data->pictures[t->picture])) bookGlyph(x+10,y+7,WB_MIST,t->name[0]);
        } else {
            processIcon(data,data->recipes[i].output,x+5,y+4);
            if (ready) bookSymbol(x+16,y+14,WB_GREEN,BG_CHECK);
        }
    }
    bookFill(110,154,237,27,WB_PAPER);
    if (thing >= 0) {
        bookText(115,162,WB_WHITE,data->shelf[thing].name);
        return;
    }
    const WorkshopRecipe *card = &data->recipes[index];
    char text[12];
    int x = 115;
    if (card->amount > 1) {
        sceClibSnprintf(text,sizeof text,"%dx",card->amount);
        bookText(x,155,WB_GOLD,text);
        x += bookWidth(text) + 5;
    }
    bookText(x,155,WB_WHITE,data->items[card->output].name);
    RecipeList list = recipeList(card);
    x = 115;
    for (int i = 0; i < list.size; ++i) {
        processIcon(data,list.item[i],x,165);
        x += 18;
        if (list.count[i] > 1) { bookGlyph(x,169,WB_MIST,'0' + list.count[i]); x += 7; }
        x += 9;
    }
}

// The catalogue lists results by name. Full names and icons stay visible,
// including the three factory tiers and each individual pipe variant.
static void recipeCatalogue(const WorkshopRecipes *data, BookCursor cursor, int index, BenchWord reply)
{
    RecipeRange range = bookEntryRange(data,index), sheet = bookSheet(data,index);
    int things = bookThing(data,index) >= 0;        // the Creative menu
    int processes = !things && index >= data->recipeCount;
    uint64_t offers = processes || things ? 0 : benchOffers(reply,sheet.first);
    enum BenchStatus status = processes || things ? BENCH_NONE : benchStatus(reply,sheet.first);
    int category = things ? data->shelf[bookThing(data,index)].group : processes ? data->categoryCount : data->recipes[index].category;
    int groups = things ? data->shelfGroups : data->categoryCount + (bookEntryCount(data) > data->recipeCount);
    int groupCount = range.last - range.first + 1;
    int first = index - 3;
    if (first > range.last - 6) first = range.last - 6;
    if (first < range.first) first = range.first;
    int circle = cursor & BOOK_CIRCLE_OK;
    char text[28];
    bookFill(0,0,WB_W,WB_H,WB_NAVY);
    bookFill(0,0,WB_W,23,WB_INK);
    bookMark(9,5);
    bookText(32,6,WB_TEAL,things ? "CREATIVE" : "CRAFTING");
    bookFill(105,5,1,12,WB_LINE);
    if (things) bookText(116,6,WB_WHITE,data->shelfNames[category]);
    else if (data->index) finderStart(116,6,"Find");
    else bookText(116,6,WB_WHITE,processes ? "Processing" : data->categories[category]);
    if (takenText(text)) bookCenter(239,6,takenColor(),text);
    else if (bookFree) bookCenter(239,6,WB_GREEN,"Creative: free");
    else if (processes) bookCenter(239,6,WB_GOLD,"Machine steps");
    else if (benchListed(status)) {
        sceClibSnprintf(text,sizeof text,"%d ready%s",__builtin_popcountll(offers),
                        status == BENCH_LIST_STORAGE ? " + storage" : "");
        bookCenter(239,6,offers ? WB_GREEN : WB_DIM,text);
    } else if (status == BENCH_MENU || status == BENCH_GAME || status == BENCH_RETRY)
        bookCenter(239,6,WB_GOLD,recipeStatusText(&data->recipes[index],status));
    // Keep the right edge of the storage status clear at four digits.
    sceClibSnprintf(text,sizeof text,groupCount >= 100 ? "%d/%d" : "%d of %d",
                    index-range.first+1,groupCount);
    bookText(349-bookWidth(text),6,WB_MIST,text);

    int card = things ? bookEntryCount(data) : 0;
    enum { SHOWN = 9, STEP = 17 };
    int side = recipeGrouping(cursor) != 0;
    int top = category - SHOWN/2;
    if (top > groups - SHOWN) top = groups - SHOWN;
    if (top < 0) top = 0;
    for (int i = 0; i < groups && i < top + SHOWN; ++i) {
        int start = card;
        if (things) card = bookEntryRange(data,card).last+1;
        else while (card < data->recipeCount && data->recipes[card].category == i) ++card;
        if (i < top) continue;
        int y = 28 + (i-top) * STEP, current = i == category;
        int labelY = y + 3;
        bookFill(6,y,95,STEP-1,current ? side ? WB_LIP : WB_EMERALD : WB_PAPER);
        if (current) bookFill(6,y,2,STEP-1,side ? WB_GOLD : WB_TEAL);
        int extra = !things && i == data->categoryCount;
        bookText(12,labelY,current ? WB_WHITE : WB_MIST,things ? data->shelfNames[i] : extra ? "Processing" : data->categories[i]);
        sceClibSnprintf(text,sizeof text,"%d",extra ? data->processCount : card-start);
        bookText(96-bookWidth(text),labelY,extra ? WB_GOLD : current ? WB_TEAL : WB_DIM,text);
    }
    bookFill(105,27,1,153,WB_LINE);
    if (groups > SHOWN) {
        int h = 153*SHOWN/groups;
        bookFill(102,27,2,153,WB_LINE);
        bookFill(102,27+(153-h)*top/(groups-SHOWN),2,h,side ? WB_GOLD : WB_TEAL);
    }
    int grid = bookGrid(data,index);
    if (grid) catalogueGrid(data,index,sheet,offers,side);
    for (int i = first; !grid && i <= range.last && i < first + 7; ++i) {
        int y = 27 + (i-first)*22, selected = i == index && !side;
        const WorkshopProcess *p = bookEntryProcess(data,i);
        int output = p ? p->product : data->recipes[i].output;
        int amount = p ? p->yield : data->recipes[i].amount;
        if (!output || output >= data->itemCount) continue;
        const WorkshopRecipeItem *item = &data->items[output];
        bookFill(110,y,237,21,selected ? WB_LIP : WB_PAPER);
        if (selected) bookFill(110,y,2,21,WB_GOLD);
        processIcon(data,output,115,y+2);
        bookText(136,y+5,selected ? WB_WHITE : WB_MIST,workshopItemTitle(item));
        int row = i-range.first;
        if (p) bookSymbol(item->id ? 305 : 291,y+6,WB_GOLD,BG_BOLT);
        else if (!bookFree && row < BENCH_GROUP_SLOTS && (offers >> row & 1)) {
            int tick = amount > 1 ? 304 : 322;
            BOOK_ASSERT(136+bookWidth(item->name) < tick);
            bookSymbol(tick,y+6,WB_GREEN,BG_CHECK);
        }
        if (!item->id) {
            sceClibSnprintf(text,sizeof text,"%d mB",amount);
            bookText(331-bookWidth(text),y+5,WB_ICE,text);
        } else if (amount > 1) {
            sceClibSnprintf(text,sizeof text,"%dx",amount);
            bookText(319,y+5,WB_GOLD,text);
        }
        if (selected) bookGlyph(337,y+5,WB_GOLD,'>');
    }
    if (grid) {
        // One mark per page at the right edge.
        int pages = (groupCount + RECIPE_PAGE-1)/RECIPE_PAGE;
        for (int i = 0; pages > 1 && i < pages; ++i)
            bookFill(351,27 + 125*i/pages,2,125*(i+1)/pages - 125*i/pages - 1,i == (index-range.first)/RECIPE_PAGE ? WB_TEAL : WB_LINE);
    } else if (groupCount > 7) {
        int h = 153*7/groupCount;
        bookFill(351,27,2,153,WB_LINE);
        bookFill(351,27+(153-h)*(first-range.first)/(groupCount-7),2,h,WB_TEAL);
    }

    bookFill(0,185,WB_W,19,WB_INK);
    bookSymbol(9,191,WB_MIST,BG_HORIZONTAL);
    bookText(22,190,WB_MIST,side ? "Items" : "Group");
    bookSymbol(65,191,WB_MIST,BG_VERTICAL);
    bookText(78,190,WB_MIST,side ? "Group" : "Item");
    if (things) {
        if (!side) {
            bookSymbol(115,191,circle ? WB_ROSE : WB_BLUE,circle ? BG_CIRCLE : BG_CROSS);
            bookText(128,190,WB_GREEN,"Take a stack");
            bookSymbol(207,191,WB_LILAC,BG_SQUARE);
            bookText(220,190,WB_GREEN,"Take one");
        }
        bookSymbol(302,191,circle ? WB_BLUE : WB_ROSE,circle ? BG_CROSS : BG_CIRCLE);
        bookText(315,190,WB_MIST,"Exit");
        return;
    }
    if (!side) {
        bookSymbol(115,191,circle ? WB_ROSE : WB_BLUE,circle ? BG_CIRCLE : BG_CROSS);
        bookText(128,190,WB_WHITE,processes ? "Steps" : "Recipe");
    }
    // On the groups only what works there. Square still finds the next craft.
    int takes = bookFree && data->items[processes ? bookEntryProcess(data,index)->product : data->recipes[index].output].id;
    if (!side || (!processes && !bookFree)) {
        bookSymbol(171,191,takes || processes || offers ? WB_LILAC : WB_STEEL,BG_SQUARE);
        if (takes) bookText(184,190,WB_GREEN,"Take");
        else if (processes) bookText(184,190,WB_WHITE,"Page");
        else bookText(184,190,offers ? WB_GREEN : WB_STEEL,"Ready");
    }
    if (!side) {
        bookSymbol(234,191,WB_TEAL,BG_TRIANGLE);
        bookText(247,190,WB_WHITE,processes ? "Machine" : data->recipes[index].marks ? "Guide" : "Journal");
    }
    bookSymbol(302,191,circle ? WB_BLUE : WB_ROSE,circle ? BG_CROSS : BG_CIRCLE);
    bookText(315,190,WB_MIST,"Exit");
}

static const char *recipeStatusText(const WorkshopRecipe *card, enum BenchStatus state)
{
    switch (state) {
    case BENCH_CHECK: return "Checking...";
    case BENCH_READY: return "Ready";
    case BENCH_STORAGE: return "Bag + storage";
    case BENCH_MISSING: return "Items missing";
    case BENCH_MISSING_STORAGE: return "Still missing";
    case BENCH_FULL: return "Bag full";
    case BENCH_MADE: case BENCH_MADE_STORAGE: return "Crafted!";
    case BENCH_PROTECTED: return "Tags protected";
    case BENCH_GAME: return "Play locally";
    case BENCH_MENU: return "Close menus";
    case BENCH_RETRY: return "Retry";
    case BENCH_ERROR: return "Unavailable";
    default: return card->shapeless ? "Any order" : "As shown";
    }
}

static void recipeStatus(const WorkshopRecipe *card, enum BenchStatus state)
{
    int color = WB_DIM;
    switch (state) {
    case BENCH_READY: case BENCH_MADE: case BENCH_MADE_STORAGE: color = WB_GREEN; break;
    case BENCH_STORAGE: color = WB_TEAL; break;
    case BENCH_GAME: case BENCH_MENU: color = WB_GOLD; break;
    case BENCH_NONE: case BENCH_CHECK: break;
    default: color = WB_ROSE; break;
    }
    bookCenter(309,55,color,recipeStatusText(card,state));
}

// Some goals need a machine operation. The native grid builds its equipment.
// Explain that link only on the suggested card, never on a browsed ingredient.
static const char *recipePurpose(WorkshopMarks match)
{
    switch (match) {
    case Q_STEEL:     return "Machine for steel";
    case Q_POWER_STEEL: return "Infuse twice for steel";
    case Q_CIRCUIT:   return "Machine for circuits";
    case Q_DOUBLE:    return "Machine for 2x ore";
    case Q_FACTORY:   return "Example factory upgrade";
    case Q_BIO:       return "Machine for Bio Fuel";
    case Q_SUBSTRATE: return "Machine for Substrate";
    case Q_GAS_POWER: return "Power from gas";
    case Q_CLUMP:     return "Machine for clumps";
    case Q_SHARD:     return "Machine for shards";
    case Q_CRYSTAL:   return "Machine for 5x ore";
    case Q_STORAGE_CRAFT: return "Try crafting 8 pipes";
    case Q_REMOTE:    return "Link and use the Grid";
    case Q_DIG:       return "Card for the Builder";
    case Q_BURN:      return "Ore for Fissile Fuel";
    case Q_CORE:      return "Barrel for Decay Cores";
    case Q_CHARGE:    return "Cube for power storage";
    case Q_FLIGHT:    return "Module for flight";
    case Q_WIRELESS:  return "Cube for wireless power";
    default:          return NULL;
    }
}

static void recipeSteps(const char *purpose, BookCursor cursor)
{
    BOOK_ASSERT(93 + bookWidth(purpose) < 238);
    bookText(93, 6, WB_GOLD, purpose);
    // Triangle returns to the original screen. From the map, confirm then
    // opens the guide. Confirm on the recipe itself drills into an ingredient.
    int guide = cursor & BOOK_DETAIL;
    bookSymbol(guide ? 286 : 243, 7, WB_TEAL, BG_TRIANGLE);
    if (!guide) {
        int circle = cursor & BOOK_CIRCLE_OK;
        bookText(256, 6, WB_MIST, "then");
        bookSymbol(286, 7, circle ? WB_ROSE : WB_BLUE, circle ? BG_CIRCLE : BG_CROSS);
    }
    bookText(299, 6, WB_WHITE, "for steps");
}

static void bookHoldHint(BookCursor cursor)
{
    int circle = cursor & BOOK_CIRCLE_OK;
    bookText(244,6,WB_MIST,"Hold");
    bookSymbol(272,7,circle ? WB_BLUE : WB_ROSE,circle ? BG_CROSS : BG_CIRCLE);
    bookText(285,6,WB_WHITE,"to play");
}

static void recipeHeading(const WorkshopQuest *quest, const WorkshopRecipes *data, BookCursor cursor,
                          enum BenchStatus status, int link, int steps)
{
    int index = recipeIndex(cursor);
    int parent = recipeParent(cursor);
    int depth = recipeDepth(cursor);
    const WorkshopRecipe *card = &data->recipes[index];
    WorkshopMarks match = card->marks & quest->marks;
    const char *purpose = recipePurpose(match);
    int category = card->category;
    int groups = data->categoryCount;
    bookFill(0, 0, WB_W, 22, WB_INK);
    bookMark(9, 5);
    bookText(32, 6, WB_TEAL, "RECIPES");
    bookFill(83, 5, 1, 12, WB_LINE);
    // The way back to the steps of a quest matters more than a note.
    if (card->note && !(purpose && parent < 0 && !(cursor & RECIPE_BROWSE))) {
        BOOK_ASSERT(93 + bookWidth(card->note) < 322);
        bookText(93, 6, WB_GOLD, card->note);
    } else if (parent >= 0 && parent < bookEntryCount(data)) {
        const WorkshopProcess *p = bookEntryProcess(data,parent);
        bookText(92, 6, WB_DIM, "Back");
        const char *name = data->items[p ? p->product : data->recipes[parent].output].name;
        bookText(124, 6, WB_WHITE, name);
        if (124 + bookWidth(name) < 236) bookHoldHint(cursor);
    } else if (cursor & RECIPE_BROWSE) {
        bookText(93,6,WB_MIST,"Quick Craft");
        bookHoldHint(cursor);
    } else if (purpose) {
        recipeSteps(purpose, cursor);
    } else {
        bookText(94, 6, WB_DIM, match ? "Quest" : "From");
        bookText(132, 6, WB_WHITE, quest->title);
    }
    for (int i = 0; i < depth; ++i)
        bookFill(348 - 4 * i, 8, 3, 6, i == 0 ? WB_TEAL : WB_EMERALD);

    bookFill(0, 22, WB_W, 18, WB_PAPER);
    bookFill(0, 39, WB_W, 1, WB_LINE);
    bookFill(120, 22, 120, 16, WB_EMERALD);
    bookFill(120, 38, 120, 2, WB_TEAL);
    bookCenter(180, 25, WB_WHITE, data->categories[category]);
    if (groups > 1) {
        bookFrame(9, 25, 13, 12, WB_STEEL);
        bookText(13, 26, WB_WHITE, "L");
        bookCenter(71, 25, WB_MIST, data->categories[category ? category - 1 : groups - 1]);
        bookCenter(289, 25, WB_MIST, data->categories[category + 1 == groups ? 0 : category + 1]);
        bookFrame(338, 25, 13, 12, WB_STEEL);
        bookText(342, 26, WB_WHITE, "R");
    }

    int hasIcon = itemPicture(data,card->output,12,46);
    int start = hasIcon ? 35 : 10;
    if (hasIcon) bookFrame(9, 43, 22, 22, WB_LINE);
    char text[32];
    sceClibSnprintf(text, sizeof text, "%dx", card->amount);
    bookText(start, 43, WB_GOLD, text);
    bookText(start + bookWidth(text) + 5, 43, WB_WHITE, data->items[card->output].name);
    if (!data->bench || status == BENCH_ERROR || status == BENCH_GAME) {
        bookText(start,55,WB_DIM,"Menu");
        bookText(start+30,55,WB_ICE,card->station);
    } else if (benchReady(status)) {
        bookSymbol(start,56,WB_LILAC,BG_SQUARE);
        bookText(start+14,55,WB_GREEN,bookFree ? "Craft for free" : status == BENCH_STORAGE ? "Craft with storage" : "Craft from bag");
    } else if (benchMade(status)) {
        bookText(start,55,WB_GREEN,status == BENCH_MADE_STORAGE ? "Used stored supplies" : "Added to your inventory");
    } else if (bookOrder && benchLacks(status)) {
        char say[JOB_LINE];
        int tone = orderSay(data,bookOrder,say);
        BOOK_ASSERT(start + bookWidth(say) < 354);
        bookText(start,55,tone == SAY_WAIT ? WB_GOLD : tone == SAY_GOOD ? WB_GREEN : WB_TEAL,say);
    } else if (status == BENCH_MISSING_STORAGE && recipeOrders(data,index)) {
        bookSymbol(start,56,WB_LILAC,BG_SQUARE);
        bookText(start+14,55,WB_TEAL,"Order the parts");
    } else if (link) {
        int circle = cursor & BOOK_CIRCLE_OK;
        bookSymbol(start,56,circle ? WB_ROSE : WB_BLUE,circle ? BG_CIRCLE : BG_CROSS);
        bookText(start+14,55,WB_ICE,steps ? "Show machine slots" : "Open ingredient recipe");
    } else {
        bookText(start,55,WB_ICE,"Select a part for help");
    }
    if (data->index && depth < RECIPE_DEPTH-1 && data->bench && !bookOrder && status != BENCH_ERROR && status != BENCH_GAME)
        finderStart(190,55,"Uses");
    RecipeRange range = recipeRange(data, index);
    sceClibSnprintf(text, sizeof text, "<  %d / %d  >", index - range.first + 1, range.last - range.first + 1);
    bookCenter(309, 43, WB_WHITE, text);
    if (!bookOrder || !benchLacks(status)) recipeStatus(card,status);
}

static void recipeGrid(const WorkshopRecipes *data, const WorkshopRecipe *card, const RecipeList *list, int selected)
{
    for (int i = 0; i < 9; ++i) {
        int x = 10 + 26 * (i % 3), y = 69 + 26 * (i / 3);
        int row = 0;
        while (row < list->size && list->item[row] != card->cells[i]) ++row;
        int active = row == selected;
        bookFill(x, y, 24, 24, active ? WB_LIP : WB_INK);
        bookFrame(x, y, 24, 24, active ? WB_GOLD : WB_LINE);
        if (row == list->size) continue;
        int color = recipeColors[row];
        if (itemPicture(data,list->item[row],x + 5,y + 5)) {
            bookFill(x + 1, y + 1, 7, 9, WB_INK);
            bookGlyph(x + 2, y, color, 'A' + row);
        } else {
            // Double the key letter when no inventory art was supplied.
            for (int j = 0; j < 10; ++j) {
                int bits = font[('A' + row) * 10 + j];
                for (int k = 0; k < 6; ++k)
                    if (bits & (128 >> k)) bookFill(x + 7 + k * 2, y + 2 + j * 2, 2, 2, color);
            }
        }
    }
}

static void recipeMaterials(const WorkshopRecipes *data, const RecipeList *list,
                            const int *sources, int selected, BenchWord supply)
{
    // Follow the selection on longer recipes. Keep full-size names and
    // stock counts, and keep the letters aligned with the entire 3x3 grid.
    const int rows = list->size > 5 ? 5 : list->size;
    int first = selected > 2 ? selected - 2 : 0;
    if (first + rows > list->size) first = list->size - rows;
    const int top = 67 + (5 - rows) * 8;
    bookFill(94, 69, 1, 76, WB_LINE);
    if (rows < list->size) {
        const int height = 76 * rows / list->size;
        bookFill(353, 69, 2, 76, WB_LINE);
        bookFill(353, 69 + first * (76 - height) / (list->size - rows), 2, height, WB_TEAL);
    }
    for (int i = first; i < first + rows; ++i) {
        int y = top + (i - first) * 16;
        int active = i == selected;
        bookFill(103, y, 248, 15, active ? WB_LIP : WB_PAPER);
        if (active) bookFill(103, y, 2, 15, WB_GOLD);
        bookFill(109, y + 2, 11, 11, recipeColors[i]);
        bookGlyph(112, y + 2, WB_INK, 'A' + i);
        if (supply) {
            int have = benchFilled(supply,list,i);
            int ink = have == list->count[i] ? WB_GREEN : WB_ROSE;
            bookGlyph(125,y+2,ink,'0' + have);
            bookGlyph(131,y+2,WB_DIM,'/');
            bookGlyph(137,y+2,ink,'0' + list->count[i]);
            int stored = benchStored(supply,list,i);
            if (stored) {
                char text[12];
                int end = 148 + bookWidth(data->items[list->item[i]].name);
                sceClibSnprintf(text,sizeof text,end > 280 ? "%d net" : "%d stored",stored);
                int x = 332 - bookWidth(text);
                BOOK_ASSERT(end < x);
                bookText(x,y+2,WB_TEAL,text);
            }
        } else {
            bookGlyph(126, y + 2, active ? WB_GOLD : WB_MIST, '0' + list->count[i]);
            bookGlyph(132, y + 2, active ? WB_GOLD : WB_MIST, 'x');
        }
        bookText(148, y + 2, active ? WB_WHITE : WB_MIST, data->items[list->item[i]].name);
        if (sources[i] >= 0) bookGlyph(342, y + 2, WB_TEAL, '>');
        else if (recipeProcess(data, list->item[i])) bookSymbol(339, y + 3, WB_GOLD, BG_BOLT);
    }
}

// Count just the missing part of a batch. For example, a reactor needs two
// Advanced Circuits but a player carrying one only needs to make one more.
static int recipeBatches(const RecipeList *list, int row, BenchWord supply, int amount)
{
    int missing = list->count[row] - benchFilled(supply,list,row);
    return missing > 0 && amount > 0 ? (missing + amount - 1) / amount : 0;
}

static void recipeHint(const WorkshopRecipes *data, const RecipeList *list, int row,
                       int source, int full, BenchWord supply)
{
    const char *hint = data->items[list->item[row]].hint;
    int natural = hint && *hint;
    int enough = !natural && benchFilled(supply,list,row) >= list->count[row];
    bookFill(0, 150, WB_W, 35, WB_PAPER);
    bookFill(0, 150, WB_W, 1, WB_LINE);
    bookText(10, 162, enough ? WB_GREEN : WB_GOLD, natural ? "FIND" : enough ? "HAVE" : "MAKE");
    bookFill(41, 157, 1, 22, WB_LINE);
    if (natural) {
        bookParagraph(50, 157, 302, 2, WB_WHITE, hint);
    } else if (source >= 0 && !full) {
        const WorkshopRecipe *part = &data->recipes[source];
        int batches = recipeBatches(list,row,supply,part->amount);
        int missing = list->count[row] - benchFilled(supply,list,row);
        char text[56];
        if (enough)
            sceClibSnprintf(text, sizeof text, "You have enough for one batch.");
        else if (batches > 1)
            sceClibSnprintf(text, sizeof text, "Craft %d times to make %d in total.", batches, batches * part->amount);
        else if (part->amount > 1)
            sceClibSnprintf(text, sizeof text, "One batch makes %d. You need %d more.", part->amount, missing);
        else if (missing < list->count[row])
            sceClibSnprintf(text, sizeof text, "Make 1 more, then return to this recipe.");
        else
            sceClibSnprintf(text, sizeof text, "Open the %s recipe.", data->items[list->item[row]].name);
        bookText(50, 157, WB_WHITE, text);
        bookText(50,168,WB_ICE,data->bench ? "Back returns to this part." : part->station);
    } else {
        bookText(50, 162, WB_MIST, full ? "Go back one step to open another recipe." : "See the quest guide for help.");
    }
}

static void recipeFooter(BookCursor cursor, int canOpen, int steps, const char *craft)
{
    int circle = cursor & BOOK_CIRCLE_OK;
    bookFill(0, 185, WB_W, 19, WB_INK);
    bookFill(0, 185, WB_W, 1, WB_LINE);
    bookSymbol(6, 191, WB_MIST, BG_HORIZONTAL);
    bookText(18, 190, WB_MIST, "Card");
    bookSymbol(49, 191, WB_MIST, BG_VERTICAL);
    bookText(61, 190, WB_MIST, "Item");
    bookFrame(92, 189, 23, 12, WB_STEEL);
    bookText(95, 190, WB_WHITE, "L/R");
    bookText(118, 190, WB_MIST, "Group");
    bookSymbol(155, 191, canOpen ? (circle ? WB_ROSE : WB_BLUE) : WB_STEEL, circle ? BG_CIRCLE : BG_CROSS);
    bookText(168, 190, canOpen ? WB_WHITE : WB_STEEL, steps ? "Slots" : "Open");
    if (craft) {
        bookSymbol(205,191,WB_LILAC,BG_SQUARE);
        bookText(218,190,WB_WHITE,craft);
    }
    bookSymbol(258, 191, circle ? WB_BLUE : WB_ROSE, circle ? BG_CROSS : BG_CIRCLE);
    bookText(271, 190, WB_MIST, "Back");
    bookSymbol(303, 191, WB_TEAL, BG_TRIANGLE);
    bookText(316, 190, WB_WHITE, (cursor & RECIPE_BROWSE) ? "List" : cursor & BOOK_DETAIL ? "Guide" : "Map");
}

static void processIcon(const WorkshopRecipes *data, int item, int x, int y)
{
    int id = data->items[item].id;
    if (!id) {
        // A measure of fluid or gas is not a bucket or a stack in the bag.
        bookFrame(x+3,y+1,10,14,WB_DIM);
        bookFill(x+4,y+2,8,12,WB_INK);
        int ink = data->items[item].aux == 2 ? WB_TEAL : data->items[item].aux == 1 ? WB_GOLD : WB_BLUE;
        bookFill(x+5,y+5,6,8,ink);
        bookFill(x+5,y+5,6,1,WB_ICE);
        bookFill(x+5,y+8,2,1,WB_NAVY);
        bookFill(x+5,y+11,2,1,WB_NAVY);
        return;
    }
    if (!itemPicture(data,item,x,y)) bookGlyph(x+5,y+3,WB_MIST,data->items[item].name[0]);
}

#include "workshop_machine_view.inc"

static void processFooter(const WorkshopRecipes *data, BookCursor cursor, const ProcessView *view)
{
    int circle = cursor & BOOK_CIRCLE_OK;
    int station = processStation(data,view);
    int nested = processChildPath(data,cursor,view) != 0;
    bookFill(0,185,WB_W,19,WB_INK);
    bookSymbol(10,191,WB_MIST,BG_VERTICAL);
    bookText(23,190,WB_MIST,"Select");
    if (nested || (recipeDepth(cursor) < RECIPE_DEPTH && recipeSource(data,cursor,station) >= 0)) {
        bookSymbol(77,191,circle ? WB_ROSE : WB_BLUE,circle ? BG_CIRCLE : BG_CROSS);
        const char *label = nested ? "Show steps" : view->focus ? data->items[station].name : "Machine recipe";
        BOOK_ASSERT(91 + bookWidth(label) < 230);
        bookText(91,190,WB_WHITE,label);
    } else if (station) bookText(77,190,WB_DIM,"Go back for more links");
    else bookText(77,190,WB_DIM,"Gather in the world");
    bookSymbol(234,191,circle ? WB_BLUE : WB_ROSE,circle ? BG_CROSS : BG_CIRCLE);
    bookText(248,190,WB_MIST,"Back");
    bookSymbol(296,191,WB_TEAL,BG_TRIANGLE);
    bookText(310,190,WB_WHITE,processFromGuide(data,cursor) ? "Guide" :
             recipeIndex(cursor) >= data->recipeCount ? "List" : "Recipe");
}

static void recipeProcessPage(const WorkshopQuest *quest, const WorkshopRecipes *data,
                              const ProcessView *view, BookCursor cursor)
{
    const WorkshopProcess *p = view->step;
    int needed = view->needed, have = view->have, focus = view->focus;
    const char *machine = data->items[p->machine].name;
    const WorkshopRecipeItem *product = &data->items[p->product];
    int goal = processFromGuide(data,cursor);
    int batches = processBatches(p, needed, have < 0 ? 0 : have);
    char text[36];
    bookFill(0, 0, WB_W, WB_H, WB_NAVY);
    bookFill(0, 0, WB_W, 22, WB_INK);
    bookMark(9, 5);
    bookText(32, 6, WB_TEAL, "PROCESSING");
    bookFill(103, 5, 1, 12, WB_LINE);
    if (view->forItem) {
        bookText(113,6,WB_DIM,"For");
        const char *name = data->items[view->forItem].name;
        bookText(138,6,WB_WHITE,name);
        if (138 + bookWidth(name) < 236) bookHoldHint(cursor);
    } else if (goal) {
        BOOK_ASSERT(150+bookWidth(quest->title) < 356);
        bookText(113,6,WB_DIM,"Quest");
        bookText(150,6,WB_WHITE,quest->title);
    } else {
        bookText(113,6,WB_WHITE,"Machine guide");
        sceClibSnprintf(text,sizeof text,"<  %d / %d  >",recipeIndex(cursor)-data->recipeCount+1,data->processCount);
        bookCenter(308,6,WB_MIST,text);
    }

    bookFill(0, 22, WB_W, 43, WB_PAPER);
    const uint8_t *art = product->id ? recipeArt(data,p->product) : NULL;
    if (art) bookIcon(10,28,2,art);
    else if (!product->id || !recipeStampScaled(10,28,product->id,2)) {
        bookFrame(12,28,28,28,WB_LINE);
        processIcon(data,p->product,18,34);
    }
    bookText(51,28,WB_WHITE,workshopItemTitle(product));
    if (!focus) {
        bookFill(47, 40, bookWidth(machine)+31, 20, WB_LIP);
        bookFill(46, 40, 2, 20, WB_GOLD);
    }
    processIcon(data,p->machine,51,42);
    bookText(73, 45, focus ? WB_TEAL : WB_WHITE, machine);
    int tone = have >= needed ? WB_GREEN : WB_GOLD;
    if (takenText(text)) tone = takenColor();
    else if (bookFree && data->items[focus ? p->inputs[focus-1].item : p->product].id) {
        sceClibSnprintf(text,sizeof text,"Take");
        tone = WB_GREEN;
        bookSymbol(349-bookWidth(text)-14,29,WB_LILAC,BG_SQUARE);
    } else if (!view->forItem) sceClibSnprintf(text,sizeof text,goal ? "Quest total" : "One batch");
    else if (have < 0) sceClibSnprintf(text,sizeof text,product->id ? "Recipe needs %d" : "Needs %d mB",needed);
    else if (have >= needed) sceClibSnprintf(text, sizeof text, "Have enough");
    else sceClibSnprintf(text, sizeof text, "Need %d more", needed - have);
    bookText(349 - bookWidth(text), 28, tone, text);
    sceClibSnprintf(text,sizeof text,product->id ? "Makes %d" : "Makes %d mB",batches * p->yield);
    BOOK_ASSERT(73 + bookWidth(machine) < 347 - bookWidth(text));
    bookText(349 - bookWidth(text), 45, WB_MIST, text);

    if (focus && recipeDepth(cursor) < RECIPE_DEPTH-1 && finderUseCount(data,p->inputs[focus-1].item))
        finderStart(10,69,"Uses");
    else bookText(10,69,WB_ICE,have >= needed ? "ONE EXAMPLE" : "MATERIALS");
    sceClibSnprintf(text,sizeof text,batches == 1 ? "1 run" : "%d runs",batches);
    bookText(162-bookWidth(text),69,WB_GOLD,text);
    int rows = processRows(data,p);
    for (int i = 0; i < rows; ++i) {
        const WorkshopSupply *s = &p->inputs[i];
        const WorkshopRecipeItem *item = &data->items[s->item];
        int selected = focus == i+1, y = 82 + 21 * i;
        bookFill(8,y,156,19,selected ? WB_LIP : WB_PAPER);
        if (selected) bookFill(8,y,2,19,WB_GOLD);
        processIcon(data,s->item,12,y+1);
        sceClibSnprintf(text, sizeof text, "%d", processCost(s, batches));
        int left = 35 + bookWidth(text);
        BOOK_ASSERT(left + bookWidth(item->name) <= 152);
        bookText(31,y+4,WB_GOLD,text);
        bookText(left,y+4,selected ? WB_WHITE : WB_MIST,item->name);
        if (recipeProcess(data,s->item)) bookSymbol(154,y+5,WB_GOLD,BG_BOLT);
        else if (item->source || recipeSource(data,cursor,s->item) >= 0) bookText(155,y+4,WB_TEAL,">");
    }
    machineDiagram(data,p,focus,batches);
    bookFill(0,148,WB_W,37,WB_PAPER);
    int tip = (cursor & RECIPE_TIP) != 0;
    bookText(8,152,WB_GOLD,tip ? "TIP" : focus ? "GET" : "STEPS");
    bookFrame(8,166,12,12,WB_STEEL);
    bookGlyph(11,167,WB_WHITE,'R');
    bookText(23,167,WB_ICE,tip ? focus ? "Get" : "How" : "Tip");
    bookFill(47,152,1,29,WB_LINE);
    const char *message = tip ? p->tip : focus ? data->items[p->inputs[focus-1].item].hint : p->steps;
    bookParagraph(54,150,298,3,WB_WHITE,message);
    processFooter(data,cursor,view);
}

static int recipePage(const WorkshopQuest *quest, const WorkshopRecipes *data, BookCursor cursor, BenchWord reply)
{
    int index = recipeIndex(cursor);
    if (index < 0 || index >= bookTotal(data)) return 0;
    if (bookThing(data,index) >= 0 && !recipeBrowsing(cursor)) return 0;
    if (recipeFinding(cursor)) {
        finderView(data,cursor);
        return 1;
    }
    if (index >= data->recipeCount) {
        if (recipeBrowsing(cursor)) recipeCatalogue(data,cursor,index,0);
        else if (cursor & RECIPE_PROCESS) {
            ProcessView view = processView(data,cursor,NULL,-1);
            if (!view.step || view.focus > processRows(data,view.step)) return 0;
            recipeProcessPage(quest,data,&view,cursor);
        } else return 0;
        return 1;
    }
    const WorkshopRecipe *card = &data->recipes[index];
    if (card->category >= data->categoryCount || !card->amount || !card->output ||
        card->output >= data->itemCount) return 0;
    if (recipeBrowsing(cursor)) {
        recipeCatalogue(data,cursor,index,reply);
        return 1;
    }
    enum BenchStatus status = benchStatus(reply,index);
    int counts = (status >= BENCH_READY && status <= BENCH_PROTECTED) || status == BENCH_MADE_STORAGE;
    RecipeList list = recipeList(card);
    int row = recipeRow(cursor);
    if (row >= list.size) return 0;
    if (cursor & RECIPE_PROCESS) {
        ProcessView view = processView(data,cursor,&list,counts ? benchFilled(reply,&list,row) : -1);
        if (!view.step || view.focus > processRows(data,view.step)) return 0;
        recipeProcessPage(quest,data,&view,cursor);
        return 1;
    }
    const WorkshopProcess *process = recipeProcess(data, list.item[row]);
    int sources[RECIPE_KINDS];
    for (int i = 0; i < list.size; ++i) {
        if (list.item[i] >= data->itemCount) return 0;
        sources[i] = recipeSource(data, cursor, list.item[i]);
    }
    int full = recipeDepth(cursor) == RECIPE_DEPTH;
    bookFill(0, 40, WB_W, 110, WB_NAVY);
    int link = process || (sources[row] >= 0 && !full);
    recipeHeading(quest, data, cursor, status, link, process != NULL);
    recipeGrid(data, card, &list, row);
    recipeMaterials(data, &list, sources, row, counts ? reply : 0);
    recipeHint(data, &list, row, sources[row], full, counts ? reply : 0);
    recipeFooter(cursor, link, process != NULL, !data->bench ? NULL : bookOrder && benchLacks(status) ? "Stop" :
                 status == BENCH_MISSING_STORAGE && recipeOrders(data,recipeIndex(cursor)) ? "Order" : "Craft");
    return 1;
}
