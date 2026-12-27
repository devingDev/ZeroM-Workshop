// The finder borrows the two spare list rows above the five ingredient
// slots. The item occupies the low byte and the top byte, and the filter
// occupies the old parent field. Restore the complete origin from the trail.
// The active recipe number remains the last real card until the user opens
// a result. No raw material can masquerade as a craft request.
static int finderItem(BookCursor cursor) { return (int)(cursor & 255) | (int)(cursor >> 56) << 8; }

static int finderFilter(BookCursor cursor)
{
    return recipeParent(cursor)+1;
}

static BookCursor finderCursor(BookCursor cursor, int item, int filter, int depth)
{
    uint32_t flags = (cursor & BOOK_CIRCLE_OK) | RECIPE_BROWSE | ((unsigned)item & 255);
    return recipeCursor(flags,recipeIndex(cursor),RECIPE_KINDS,depth,filter-1) | (BookCursor)(item >> 8) << 56;
}

static int finderUseCount(const WorkshopRecipes *data, int item)
{
    const WorkshopIndex *m = data->index;
    return m && item > 0 && item < data->itemCount ? m->offsets[item+1]-m->offsets[item] : 0;
}

static int finderLetter(const WorkshopRecipes *data, int item)
{
    char c = *workshopItemTitle(&data->items[item]);
    return c >= 'A' && c <= 'Z' ? c : '#';
}

typedef struct FinderPage {
    const uint16_t *items;
    int count, selected, filter;
} FinderPage;

static FinderPage finderPage(const WorkshopRecipes *data, BookCursor cursor)
{
    FinderPage page = {NULL,0,-1,finderFilter(cursor)};
    if (!data->index || page.filter >= data->itemCount) return page;
    const WorkshopIndex *m = data->index;
    page.items = page.filter ? m->uses + m->offsets[page.filter] : m->byName;
    page.count = page.filter ? finderUseCount(data,page.filter) : data->itemCount-1;
    for (int i=0; i<page.count; ++i) {
        if (page.items[i] == finderItem(cursor)) { page.selected = i; break; }
    }
    return page;
}

static BookCursor finderEnter(const WorkshopRecipes *data, BookCursor cursor, RecipeTrail *trail, int filter)
{
    int depth = recipeDepth(cursor);
    // Leave one trail slot for the selected result.
    if (!data->index || depth >= RECIPE_DEPTH-1) return cursor;
    int index = recipeIndex(cursor), item;
    if (filter) {
        if (!finderUseCount(data,filter)) return cursor;
        item = data->index->uses[data->index->offsets[filter]];
    } else {
        const WorkshopProcess *p = bookEntryProcess(data,index);
        item = p ? p->product : data->recipes[index].output;
    }
    trail->back[depth] = cursor;
    return finderCursor(cursor,item,filter,depth+1);
}

static BookCursor finderMove(const WorkshopRecipes *data, BookCursor cursor, enum BookAction action,
                           RecipeTrail *trail)
{
    int depth = recipeDepth(cursor);
    if (!depth) return cursor;
    if (action == BOOK_BACK || action == BOOK_FIND) return trail->back[depth-1];
    FinderPage page = finderPage(data,cursor);
    if (page.selected < 0) return trail->back[depth-1];
    int item = finderItem(cursor);
    int entry = data->index->byItem[item]-1;
    if (!page.filter && (action == BOOK_NEXT || (action == BOOK_OPEN && entry < 0)))
        return finderEnter(data,cursor,trail,item);
    if (entry >= 0 && (action == BOOK_RECIPES || action == BOOK_OPEN)) {
        BookCursor origin = trail->back[0] | RECIPE_BROWSE;
        if (action == BOOK_RECIPES)
            return recipeCursor(origin,entry,RECIPE_LIST,0,-1);
        if (depth >= RECIPE_DEPTH) return cursor;
        trail->back[depth] = cursor;
        // Opening a use lands on the part that brought the player here.
        const WorkshopProcess *p = bookEntryProcess(data,entry);
        if (p) {
            unsigned focus = 0;
            for (int i=0; page.filter && i<3; ++i)
                if (p->inputs[i].item == page.filter) focus = i+1;
            return processCursor(recipeCursor(origin,entry,0,depth+1,-1),focus);
        }
        RecipeList list = recipeList(&data->recipes[entry]);
        int row = 0;
        for (int i=0; i<list.size; ++i)
            if (list.item[i] == page.filter) row = i;
        return recipeCursor(origin,entry,row,depth+1,-1);
    }
    int pos = page.selected, n = page.count;
    if (action == BOOK_UP) pos = pos ? pos-1 : n-1;
    if (action == BOOK_DOWN) pos = pos+1 == n ? 0 : pos+1;
    if (action == BOOK_L) pos = pos >= 7 ? pos-7 : pos ? 0 : n-1;
    if (action == BOOK_R) pos = pos+7 < n ? pos+7 : pos+1 < n ? n-1 : 0;
    if (action == BOOK_LEFT || action == BOOK_RIGHT) {
        int letter = finderLetter(data,item);
        int delta = action == BOOK_LEFT ? n-1 : 1;
        for (int i=0; i<n; ++i) {
            pos = (pos+delta) % n;
            if (finderLetter(data,page.items[pos]) != letter) break;
        }
        int dest = finderLetter(data,page.items[pos]);
        while (pos && finderLetter(data,page.items[pos-1]) == dest) --pos;
    }
    return finderCursor(cursor,page.items[pos],page.filter,depth);
}
