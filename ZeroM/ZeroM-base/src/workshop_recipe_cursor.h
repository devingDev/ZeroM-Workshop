#pragma once
#include "../../common/include/workshop_recipes.h"

// The low ten bits still belong to the quest map and guide. Above them fit
// the catalogue flag (bit 17), ingredient (3 at 18 plus bit 16, shared
// with IDEA_DIRECT outside a recipe), depth (3 at 21) and a
// read-only processing guide (31). A guide has a tip flag (30), four bits
// for nested methods and two for the focus (0 = machine, 1..3 = supplies)
// from bit 24. The upper word holds the open card (14 at 32) and its parent
// (14 at 46). In a guide the parent is already in the trail. The finder keeps
// the high six item bits at 24, disjoint from process mode.
// Store card + 1 so a regular quest cursor has no recipe bits.
// Only input touches the history. Rendering needs just the atomic cursor.
enum { RECIPE_DEPTH = 7, RECIPE_RETURN = 1023, RECIPE_BROWSE = 1 << 17, RECIPE_LIST = 15,
       BOOK_ENTRIES = 16000 }; // cards and guides: + 1 has to fit 14 bits, here and in the bench words
#define RECIPE_PROCESS (UINT32_C(1) << 31)
#define RECIPE_TIP (UINT32_C(1) << 30)  // only when RECIPE_PROCESS is set
#define RECIPE_GROUPS (UINT32_C(1) << 24)  // only in the list: the D-pad is on the groups at the left
typedef struct RecipeTrail { BookCursor back[RECIPE_DEPTH]; } RecipeTrail;

static int recipeIndex(BookCursor cursor) { return (int)((cursor >> 32) & 16383) - 1; }
static int recipeRow(BookCursor cursor) { return (int)(((cursor >> 18) & 7) | ((cursor >> 13) & 8)); }
static int recipeBrowsing(BookCursor cursor) { return (cursor & RECIPE_BROWSE) && recipeRow(cursor) >= RECIPE_KINDS; }
static int recipeFinding(BookCursor cursor) { return recipeBrowsing(cursor) && recipeRow(cursor) != RECIPE_LIST; }
static int recipeGrouping(BookCursor cursor) { return recipeBrowsing(cursor) && !recipeFinding(cursor) && (cursor & RECIPE_GROUPS); }
static int recipeDepth(BookCursor cursor) { return (cursor >> 21) & 7; }
static int recipeParent(BookCursor cursor) { return cursor & RECIPE_PROCESS ? -1 : (int)((cursor >> 46) & 16383) - 1; }
static unsigned processPath(BookCursor cursor) { return (cursor >> 24) & 63; }
static BookCursor processCursor(BookCursor cursor, unsigned path)
{
    return (cursor & UINT64_C(0x3fff00ffffff)) | RECIPE_PROCESS | (path << 24);
}

static BookCursor recipeCursor(BookCursor quest, int index, int row, int depth, int parent)
{
    return (quest & (RECIPE_RETURN | RECIPE_BROWSE)) | ((BookCursor)(index + 1) << 32) |
           ((uint32_t)(row & 7) << 18) | ((uint32_t)(row & 8) << 13) |
           ((uint32_t)depth << 21) | ((BookCursor)(parent + 1) << 46);
}

static int recipeReady(const WorkshopRecipes *data)
{
    return data && data->recipes && data->items && data->categories &&
           data->recipeCount > 0 && data->recipeCount <= BOOK_ENTRIES &&
           data->itemCount > 1 && data->itemCount <= BOOK_ENTRIES && data->categoryCount > 0;
}

// The last list is a read-only index. Keep its entries outside recipeCount
// so neither preview nor craft can submit a process to the server.
static int bookEntryCount(const WorkshopRecipes *data)
{
    return data->recipeCount + (data->processes && data->processCount > 0 &&
           data->processCount <= BOOK_ENTRIES-data->recipeCount ? data->processCount : 0);
}
// The game's Creative list stands behind all that, for the list view only.
static int bookTotal(const WorkshopRecipes *data)
{
    int entries = bookEntryCount(data);
    return data->shelf && data->shelfCount > 0 && data->shelfCount <= BOOK_ENTRIES-entries ? entries + data->shelfCount : entries;
}
static int bookThing(const WorkshopRecipes *data, int index)
{
    return index >= bookEntryCount(data) && index < bookTotal(data) ? index - bookEntryCount(data) : -1;
}
static RecipeRange bookEntryRange(const WorkshopRecipes *data, int index)
{
    if (index < data->recipeCount) return recipeRange(data,index);
    int thing = bookThing(data,index);
    if (thing >= 0) {
        RecipeRange range = {index,index};
        for (int i = thing; i > 0 && data->shelf[i-1].group == data->shelf[thing].group; --i) --range.first;
        for (int i = thing+1; i < data->shelfCount && data->shelf[i].group == data->shelf[thing].group; ++i) ++range.last;
        return range;
    }
    RecipeRange range = {data->recipeCount,bookEntryCount(data)-1};
    return range;
}
static const WorkshopProcess *bookEntryProcess(const WorkshopRecipes *data, int index)
{
    return index < data->recipeCount || index >= bookEntryCount(data) ? NULL :
           &data->processes[index-data->recipeCount];
}

// Groups shown as pictures, and the part of one that fits the screen.
enum { GRID_ACROSS = 9 };
static int bookGrid(const WorkshopRecipes *data, int index)
{
    return bookThing(data,index) >= 0 || (index >= data->ownCount && index < data->recipeCount);
}
static RecipeRange bookSheet(const WorkshopRecipes *data, int index)
{
    if (index < data->recipeCount) return recipeSheet(data,index);
    RecipeRange range = bookEntryRange(data,index);
    if (bookThing(data,index) < 0) return range;
    range.first = index - (index - range.first) % RECIPE_PAGE;
    if (range.last > range.first + RECIPE_PAGE-1) range.last = range.first + RECIPE_PAGE-1;
    return range;
}
// Up and down by a row, across pages and around the ends of the group.
static int gridStep(RecipeRange range, int index, int down)
{
    int at = index - range.first, count = range.last - range.first + 1, column = at % GRID_ACROSS, last = (count-1)/GRID_ACROSS;
    int row = at/GRID_ACROSS + (down ? 1 : -1);
    if (row < 0) row = last;
    if (row > last) row = 0;
    at = row*GRID_ACROSS + column;
    return range.first + (at < count ? at : count-1);
}

#include "workshop_finder.h"

static int recipeSource(const WorkshopRecipes *data, BookCursor cursor, int item)
{
    return recipeMaker(data,item,recipeIndex(cursor),recipeParent(cursor));
}

static int processFromGuide(const WorkshopRecipes *data, BookCursor cursor)
{
    return recipeIndex(cursor) >= data->recipeCount && !(cursor & RECIPE_BROWSE) &&
           (cursor & BOOK_DETAIL) && recipeDepth(cursor) > 0;
}

typedef struct ProcessView {
    const WorkshopProcess *step;
    int forItem, needed, have, focus, parentFocus;
} ProcessView;

// Only the root material has a bag count. Follow the path from the outside
// in, quoting whole batches at each step without requesting another scan.
static ProcessView processView(const WorkshopRecipes *data, BookCursor cursor,
                               const RecipeList *list, int have)
{
    ProcessView view = {NULL,0,0,have,0,0};
    int index = recipeIndex(cursor), row = recipeRow(cursor);
    view.step = bookEntryProcess(data,index);
    if (view.step) {
        view.needed = view.step->yield;
        if (processFromGuide(data,cursor))
            view.needed *= view.step->layout.guideRuns;
        view.have = -1;
    } else {
        if (!list || row >= list->size || index < 0 || index >= data->recipeCount) return view;
        view.step = recipeProcess(data,list->item[row]);
        view.forItem = data->recipes[index].output;
        view.needed = list->count[row];
    }
    unsigned path = processPath(cursor);
    view.focus = (int)(path & 3);
    // Number only links to other processes. Each method has at most two,
    // even when all three supply rows are occupied. A one-based binary
    // tree fits three links (crystal -> wash -> dissolve -> gas) in 4 bits.
    unsigned node = 1 + (path >> 2);
    if (node >= 16) view.step = NULL;
    for (unsigned bit = node >= 8 ? 4 : node >= 4 ? 2 : node >> 1; bit && view.step; bit >>= 1) {
        int which = (node & bit) != 0;
        const WorkshopProcess *next = NULL;
        for (int i = 0; i < 3 && view.step->inputs[i].item; ++i) {
            const WorkshopSupply *s = &view.step->inputs[i];
            const WorkshopProcess *child = recipeProcess(data,s->item);
            if (!child || which-- > 0) continue;
            int runs = processBatches(view.step,view.needed,view.have < 0 ? 0 : view.have);
            view.parentFocus = i+1;
            view.forItem = view.step->product;
            view.needed = processCost(s,runs);
            view.have = -1;
            next = child;
            break;
        }
        view.step = next;
    }
    return view;
}

// Shared by the button hint and navigation. A material with only a mining
// tip has no action. A bolt opens another process, a machine opens its card.
static int processStation(const WorkshopRecipes *data, const ProcessView *view)
{
    if (!view->focus) return view->step->machine;
    int item = view->step->inputs[view->focus-1].item;
    if (!item || item >= data->itemCount) return 0;
    if (data->items[item].source) return data->items[item].source;
    // A mined ingredient can have an alternative crafting recipe (uranium).
    return recipeSource(data,0,item) >= 0 ? item : 0;
}

// Return the new path, or zero when the selected row is a terminal source.
static unsigned processChildPath(const WorkshopRecipes *data, BookCursor cursor, const ProcessView *view)
{
    unsigned node = 1 + (processPath(cursor) >> 2);
    if (!view->focus || node >= 8) return 0;
    unsigned branch = 0;
    for (int i = 0; i < view->focus; ++i) {
        if (!recipeProcess(data,view->step->inputs[i].item)) continue;
        if (branch >= 2) return 0;
        if (i+1 == view->focus) return (2*node + branch - 1) << 2;
        ++branch;
    }
    return 0;
}

// Only guide pages with a matching example replace the Next shortcut.
// The base map keeps Next, including when the player has just finished a job.
static int guideExample(const WorkshopRecipes *data, WorkshopMarks goal)
{
    if (!data || !data->processes) return -1;
    int end = bookEntryCount(data);
    for (int i=data->recipeCount; i<end; ++i)
        if (data->processes[i-data->recipeCount].layout.guides & goal) return i;
    return -1;
}

// Both the table preview and its processing guide refer to the same
// inventory snapshot. Only the table preview may spend ingredients.
static int recipeCanCraft(BookCursor cursor)
{
    return recipeIndex(cursor) >= 0 && !recipeBrowsing(cursor) && !(cursor & RECIPE_PROCESS);
}

// A tip about something craftable is named after it, or after the last word
// of a long name. A short label can point at it with the picture. Others open the list.
static int tipRecipe(const WorkshopRecipes *data, const WorkshopQuest *tip)
{
    if (tip->chapter == WORKSHOP_TOOLS && tip->project) return -1; // about a metal, not its ingot
    for (int i = 0; i < data->recipeCount; ++i) {
        const char *name = data->items[data->recipes[i].output].name;
        size_t whole = strlen(name), part = strlen(tip->label);
        if (whole >= part && !strcmp(name + whole - part, tip->label) &&
            (whole == part || name[whole - part - 1] == ' ')) return i;
    }
    for (int i = 0; tip->picture && (tip->chapter >= WORKSHOP_BEYOND || tip->chapter == WORKSHOP_TOOLS) && i < data->recipeCount; ++i) {
        const WorkshopRecipeItem *made = &data->items[data->recipes[i].output];
        if ((unsigned)made->id << 5 == (tip->picture & ~31u) && workshopAux(made) == (int)(tip->picture & 31)) return i;
    }
    return -1;
}

static int recipeSuggestion(const WorkshopRecipes *data, WorkshopMarks quest, WorkshopMarks marks)
{
    int first = -1;
    for (int i = 0; i < data->recipeCount; ++i) {
        WorkshopMarks match = data->recipes[i].marks & quest;
        if (match & ~marks) return i; // first missing piece of a set
        if (match && first < 0) first = i;
    }
    return first >= 0 ? first : 0;
}

// Back on a machine card goes to the material instructions, even when the
// player reached those instructions through several other ingredients. Use
// the matching Processing entry for the caption. Keep the full return
// cursor on the input thread so the renderer never has to read the trail.
static int recipeOrigin(const WorkshopRecipes *data, BookCursor cursor)
{
    int index = recipeIndex(cursor);
    if (recipeFinding(cursor)) return -1;
    if (!(cursor & RECIPE_PROCESS) || index < 0 || bookEntryCount(data) == data->recipeCount)
        return index;
    RecipeList list;
    int linked = index < data->recipeCount;
    if (linked) list = recipeList(&data->recipes[index]);
    ProcessView view = processView(data,cursor,linked ? &list : NULL,-1);
    return view.step ? data->recipeCount + (int)(view.step-data->processes) : index;
}

static BookCursor processExit(const WorkshopRecipes *data, BookCursor cursor, const RecipeTrail *trail)
{
    int index = recipeIndex(cursor), depth = recipeDepth(cursor);
    if (processFromGuide(data,cursor) ||
        (index >= data->recipeCount && depth && recipeFinding(trail->back[depth-1])))
        return trail->back[depth-1];
    if (index >= data->recipeCount) return recipeCursor(cursor,index,RECIPE_LIST,0,-1);
    int parent = depth ? recipeOrigin(data,trail->back[depth-1]) : -1;
    return recipeCursor(cursor,index,recipeRow(cursor),depth,parent);
}

static BookCursor recipeVisit(const WorkshopRecipes *data, BookCursor cursor, int item, RecipeTrail *trail)
{
    int source = -1;
    if (data->bench && item > 0 && item < data->itemCount && data->items[item].id == 5)
        source = plankCard(data,__atomic_load_n(&data->bench->reply,__ATOMIC_ACQUIRE),recipeIndex(cursor),item);
    if (source < 0) source = recipeSource(data,cursor,item);
    if (source < 0) return cursor;
    int depth = recipeDepth(cursor);
    // Return to an earlier card instead of growing a cyclic trail.
    for (int i = depth - 1; i >= 0; --i) {
        BookCursor previous = trail->back[i];
        if (recipeFinding(previous)) break;
        if (recipeIndex(previous) == source)
            return previous & RECIPE_PROCESS ? processExit(data,previous,trail) : previous;
    }
    if (depth >= RECIPE_DEPTH) return cursor;
    trail->back[depth] = cursor;
    return recipeCursor(cursor,source,0,depth+1,recipeOrigin(data,cursor));
}

static BookCursor processMove(const WorkshopRecipes *data, BookCursor cursor,
                            enum BookAction action, RecipeTrail *trail)
{
    unsigned path = processPath(cursor);
    int index = recipeIndex(cursor);
    int standalone = index >= data->recipeCount;
    if (action == BOOK_RECIPES || (action == BOOK_BACK && path < 4)) return processExit(data,cursor,trail);
    if (standalone && !processFromGuide(data,cursor) && path < 4 &&
        (action == BOOK_LEFT || action == BOOK_RIGHT)) {
        RecipeRange range = bookEntryRange(data,index);
        if (action == BOOK_LEFT) index = index == range.first ? range.last : index-1;
        else index = index == range.last ? range.first : index+1;
        return processCursor(recipeCursor(cursor,index,0,recipeDepth(cursor),-1),0);
    }
    RecipeList list;
    if (!standalone) list = recipeList(&data->recipes[index]);
    ProcessView view = processView(data,cursor,standalone ? NULL : &list,-1);
    if (!view.step) return processExit(data,cursor,trail);
    int rows = processRows(data,view.step);
    if (view.focus > rows) return processExit(data,cursor,trail);
    if (action == BOOK_BACK) {
        unsigned parent = (1 + (path >> 2)) >> 1;
        return processCursor(cursor,((parent - 1) << 2) | (unsigned)view.parentFocus);
    }
    if (action == BOOK_FIND && view.focus)
        return finderEnter(data,cursor,trail,view.step->inputs[view.focus-1].item);
    if (action == BOOK_R || action == BOOK_L) return cursor ^ RECIPE_TIP;
    if (action == BOOK_UP || action == BOOK_DOWN) {
        int next = (view.focus + (action == BOOK_DOWN ? 1 : rows)) % (rows+1);
        return processCursor(cursor,(path & ~3u) | (unsigned)next);
    }
    if (action != BOOK_OPEN) return cursor;
    unsigned child = processChildPath(data,cursor,&view);
    if (child) return processCursor(cursor,child);
    return recipeVisit(data,cursor,processStation(data,&view),trail);
}

// What Square takes for free in Creative, or 0: the selected line of a list,
// the product of a machine page or its selected part. Count 0 is a stack.
// A table recipe is left out, because its card is crafted as always.
static int creativeTake(const WorkshopRecipes *data, BookCursor cursor, int *count)
{
    int index = recipeIndex(cursor), item = 0;
    *count = 0;
    if (!recipeReady(data) || index < 0 || index >= bookEntryCount(data) || recipeCanCraft(cursor) || recipeGrouping(cursor)) return 0;
    int entry = index;
    if (recipeFinding(cursor)) {
        item = finderItem(cursor);
        if (!data->index || item <= 0 || item >= data->itemCount) return 0;
        entry = data->index->byItem[item]-1;
    } else if (cursor & RECIPE_PROCESS) {
        RecipeList list;
        if (index < data->recipeCount) list = recipeList(&data->recipes[index]);
        ProcessView view = processView(data,cursor,index < data->recipeCount ? &list : NULL,-1);
        if (!view.step || view.focus > processRows(data,view.step)) return 0;
        item = view.focus ? view.step->inputs[view.focus-1].item : view.step->product;
        entry = -1;
    } else {
        const WorkshopProcess *p = bookEntryProcess(data,index);
        item = p ? p->product : data->recipes[index].output;
    }
    if (entry >= 0 && entry < data->recipeCount) *count = data->recipes[entry].amount;
    return item > 0 && item < data->itemCount && data->items[item].id ? item : 0;
}

#include "workshop_ideas.h"

static BookCursor workshopMove(const WorkshopBook *book, const WorkshopRecipes *data,
                             WorkshopMarks marks, BookCursor cursor, enum BookAction action,
                             RecipeTrail *trail)
{
    BookCursor quest = cursor & RECIPE_RETURN;
    int index = recipeIndex(cursor);
    if (!recipeReady(data)) return bookMove(book, marks, quest, action);
    if (index < 0) {
        if (ideaShown(cursor)) return ideaMove(book,data,marks,cursor,action,trail);
        if ((cursor & IDEA_LINK) && (action == BOOK_BACK || action == BOOK_FIND))
            return ideaCursor(cursor & ~(BookCursor)BOOK_DETAIL,ideaAt(cursor));
        if (action == BOOK_FIND) {
            const WorkshopQuest *q = bookAt(book,bookPage(book,marks,quest));
            int first = q->marks == Q_GRAVITY && !(marks & Q_GRAVITY) ? IDEA_SPACE : ideaStart(marks);
            return ideaCursor(quest,first);
        }
        // A guide opened from the list remembers the exact tier. Changing
        // page or opening the map deliberately drops this return address.
        int origin = recipeParent(cursor);
        if ((quest & BOOK_DETAIL) && origin >= 0 && origin < data->recipeCount &&
            (action == BOOK_BACK || action == BOOK_RECIPES)) {
            int row = action == BOOK_BACK ? RECIPE_LIST : 0;
            return recipeCursor(quest | RECIPE_BROWSE, origin, row, 0, -1);
        }
        if ((quest & BOOK_DETAIL) && action == BOOK_NEXT) {
            int page = bookPage(book,marks,quest);
            int example = guideExample(data,bookAt(book,page)->marks);
            if (example >= 0) {
                // Save the exact guide, including a link from a recipe tier.
                trail->back[0] = cursor;
                return processCursor(recipeCursor(quest,example,0,1,-1),0);
            }
        }
        if (action != BOOK_RECIPES) return bookMove(book, marks, quest, action);
        int page = bookPage(book, marks, quest);
        quest = (quest & ~BOOK_PAGE_MASK) | (uint32_t)page;
        if (page >= book->count) {
            index = tipRecipe(data, bookAt(book, page));
            if (index < 0) return recipeCursor(quest | RECIPE_BROWSE, 0, RECIPE_LIST, 0, -1);
        } else index = recipeSuggestion(data, book->quests[page].marks, marks);
        return recipeCursor(quest, index, 0, 0, -1);
    }
    int total = bookEntryCount(data), thing = bookThing(data,index);
    if (index >= total && (thing < 0 || !recipeBrowsing(cursor))) return quest;
    int depth = recipeDepth(cursor);
    int parent = recipeParent(cursor);
    int row = recipeRow(cursor);
    int browse = (cursor & RECIPE_BROWSE) != 0;
    if (recipeFinding(cursor)) return finderMove(data,cursor,action,trail);
    if (recipeBrowsing(cursor)) {
        if (action == BOOK_BACK) return quest;
        if (action == BOOK_FIND) return thing >= 0 ? cursor : finderEnter(data,cursor,trail,0);
        int grid = bookGrid(data,index);
        const WorkshopProcess *entry = bookEntryProcess(data,index);
        BookCursor side = cursor & RECIPE_GROUPS;
        if (side) {
            if (action == BOOK_OPEN || action == BOOK_RIGHT) return cursor ^ RECIPE_GROUPS;
            if (action == BOOK_LEFT || action == BOOK_RECIPES || (action == BOOK_NEXT && entry)) return cursor;
            if (action == BOOK_UP) action = BOOK_L;
            if (action == BOOK_DOWN) action = BOOK_R;
        } else if (action == BOOK_LEFT && (!grid || !((index - bookEntryRange(data,index).first) % GRID_ACROSS))) return cursor | RECIPE_GROUPS;
        if (action == BOOK_RIGHT && !grid) return cursor;
        if (thing >= 0 && (action == BOOK_OPEN || action == BOOK_RECIPES || action == BOOK_NEXT)) return cursor;
        if (action == BOOK_OPEN) {
            BookCursor card = recipeCursor(cursor,index,0,0,-1);
            return entry ? processCursor(card,0) : card;
        }
        if (action == BOOK_RECIPES) {
            if (entry) return recipeVisit(data,cursor,entry->machine,trail);
            WorkshopMarks marksForCard = data->recipes[index].marks;
            // A main quest can also be a worked example in another chapter.
            // Send Item Pipe to Pipes even though Storage teaches that craft.
            int guide = -1;
            for (int i = 0; i < book->count; ++i) {
                const WorkshopQuest *page = &book->quests[i];
                if (!(page->marks & marksForCard)) continue;
                if (guide < 0 || !page->project) guide = i;
                if (!page->project) break;
            }
            return guide < 0 ? quest :
                recipeCursor((quest & BOOK_CIRCLE_OK) | BOOK_DETAIL | (uint32_t)guide, -1, 0, 0, index);
        }
        RecipeRange range = bookEntryRange(data,index);
        if (action == BOOK_NEXT && entry) {
            // Jump by a screen in the long alphabetical Processing list.
            // Square on a catalogue row never submits a crafting request.
            int page = range.first + 7 * ((index - range.first) / 7 + 1);
            index = page > range.last ? range.first : page;
        } else if (action == BOOK_NEXT && data->bench) {
            RecipeRange sheet = bookSheet(data,index);
            uint64_t offers = benchOffers(__atomic_load_n(&data->bench->reply,__ATOMIC_ACQUIRE),sheet.first);
            int count = sheet.last-sheet.first+1;
            for (int i=1; offers && i<=count; ++i) {
                int offset = (index-sheet.first+i) % count;
                if (offset < BENCH_GROUP_SLOTS && (offers >> offset & 1)) {
                    index = sheet.first+offset;
                    side = 0;
                    break;
                }
            }
        }
        if (grid && (action == BOOK_UP || action == BOOK_DOWN)) index = gridStep(range,index,action == BOOK_DOWN);
        else if (action == BOOK_UP || action == BOOK_LEFT) index = index == range.first ? range.last : index - 1;
        else if (action == BOOK_DOWN || action == BOOK_RIGHT) index = index == range.last ? range.first : index + 1;
        // The Creative list and the recipes each go around on their own.
        int begin = thing >= 0 ? total : 0, end = thing >= 0 ? bookTotal(data) : total;
        if (action == BOOK_L)
            index = bookEntryRange(data,range.first > begin ? range.first-1 : end-1).first;
        if (action == BOOK_R)
            index = range.last + 1 == end ? begin : range.last+1;
        return recipeCursor(cursor,index,RECIPE_LIST,0,-1) | side;
    }
    if (cursor & RECIPE_PROCESS) return processMove(data,cursor,action,trail);
    if (index >= data->recipeCount) return quest;
    if (action == BOOK_BACK && depth) return trail->back[depth - 1];
    if (action == BOOK_BACK || action == BOOK_RECIPES)
        return browse ? recipeCursor(cursor,index,RECIPE_LIST,0,-1) : quest;
    if (action == BOOK_LEFT || action == BOOK_RIGHT || action == BOOK_L || action == BOOK_R) {
        RecipeRange range = recipeRange(data, index);
        if (action == BOOK_LEFT) index = index == range.first ? range.last : index - 1;
        if (action == BOOK_RIGHT) index = index == range.last ? range.first : index + 1;
        if (action == BOOK_L) index = recipeRange(data, range.first ? range.first - 1 : data->recipeCount - 1).first;
        if (action == BOOK_R) index = range.last + 1 == data->recipeCount ? 0 : range.last + 1;
        return recipeCursor(cursor, index, 0, depth, parent);
    }
    RecipeList list = recipeList(&data->recipes[index]);
    if (!list.size || row >= list.size) return cursor;
    if (action == BOOK_FIND) return finderEnter(data,cursor,trail,list.item[row]);
    if (action == BOOK_UP) row = row ? row - 1 : list.size - 1;
    if (action == BOOK_DOWN) row = row + 1 == list.size ? 0 : row + 1;
    if (action == BOOK_OPEN) {
        int item = list.item[row];
        if (recipeProcess(data,item)) return processCursor(cursor,0);
        return recipeVisit(data,cursor,item,trail);
    }
    return recipeCursor(cursor, index, row, depth, parent);
}
