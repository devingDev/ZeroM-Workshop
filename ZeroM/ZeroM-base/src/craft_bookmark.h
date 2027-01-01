#pragma once

// Keep only navigation. Inventory, network access, quest progress and queued
// actions must always come from the current world, never the preferences file.
#include "craft_choice.h"
#include "../../common/include/block_status.h"
#include "craft_job.h"
typedef struct CraftBookmark {
    uint32_t version, choice;
    BookCursor cursor;
    RecipeTrail trail;
} CraftBookmark;

// The return quest and regional buttons belong to the current session.
// Find uses the quest byte for its selected item, even for nested results.
static BookCursor craftPage(BookCursor cursor, BookCursor origin)
{
    BookCursor mask = recipeFinding(cursor) ? (BookCursor)BOOK_CIRCLE_OK : (BookCursor)RECIPE_RETURN;
    if (recipeGrouping(cursor)) cursor ^= RECIPE_GROUPS;   // open on the items again
    return (cursor & ~mask) | (origin & mask);
}

static int validCraftPage(const WorkshopRecipes *data, BookCursor cursor, int depth)
{
    int index = recipeIndex(cursor);
    if (!(cursor & RECIPE_BROWSE) || recipeDepth(cursor) != depth ||
        index < 0 || index >= bookEntryCount(data)) return 0;
    if (recipeBrowsing(cursor)) {
        if (cursor & RECIPE_PROCESS) return 0;
        if (recipeFinding(cursor))
            return depth && finderItem(cursor) > 0 && finderItem(cursor) < data->itemCount &&
                   finderFilter(cursor) < data->itemCount && finderPage(data,cursor).selected >= 0;
        return depth == 0 && recipeParent(cursor) < 0;
    }
    int card = index < data->recipeCount;
    RecipeList list;
    if (card) {
        list = recipeList(&data->recipes[index]);
        if (recipeRow(cursor) >= list.size) return 0;
    }
    if (!(cursor & RECIPE_PROCESS)) return card && recipeParent(cursor) < bookEntryCount(data);
    ProcessView view = processView(data,cursor,card ? &list : NULL,-1);
    return view.step && view.focus <= processRows(data,view.step);
}

// Workshop 93 inserts a single recipe at index 11 and an item at 186.
// Native cards follow the mod cards. Processes follow the whole catalogue.
// A Find page uses the parent field for an item filter, never a card number.
static BookCursor previousCraftPage(BookCursor old)
{
    if (recipeIndex(old) < 0 || recipeIndex(old) >= BOOK_ENTRIES ||
        recipeParent(old) >= BOOK_ENTRIES || (recipeFinding(old) && finderItem(old) >= BOOK_ENTRIES)) return 0;
    if (recipeIndex(old) >= 11) old += UINT64_C(1) << 32;
    if (recipeFinding(old)) {
        int item = finderItem(old), filter = finderFilter(old);
        return finderCursor(old,item + (item >= 186),filter + (filter >= 186),recipeDepth(old));
    }
    if (recipeParent(old) >= 11) old += UINT64_C(1) << 46;
    return old;
}

// Always tag the wide format. A stored v92/v93 cursor packs two 12-bit
// indices in the upper word and the high byte of a Find item at bit 56.
enum { CRAFT_LAYOUT = ZEROM_BUILD_NUMBER | 0x8000u };
static BookCursor widenCraftPage(BookCursor old)
{
    const unsigned active = (old >> 32) & 4095;
    const unsigned parent = (old >> 44) & 4095;
    BookCursor wide = (uint32_t)old | ((BookCursor)active << 32) | ((BookCursor)parent << 46);
    if (recipeFinding(old)) {
        if (old >> 62) return 0;
        wide = (wide & ~(UINT64_C(63) << 24)) | ((old >> 56) << 24);
    }
    return wide;
}

static void adoptCraftPreference(CraftBookmark *mark, const CraftBookmark *stored)
{
    if (stored->choice < CRAFT_VANILLA || stored->choice > CRAFT_ITEMS) return;
    unsigned version = stored->version & 0xffff, count = stored->version >> 16;
    if (version == CRAFT_LAYOUT) {
        *mark = *stored;
        return;
    }
    int addWand = ZEROM_BUILD_NUMBER == 93 && version == 92;
    if (version != ZEROM_BUILD_NUMBER && !addWand) return;
    mark->choice = stored->choice;
    if (count < (addWand ? 119u : 1u) || count >= 4000) return;
    mark->version = CRAFT_LAYOUT | ((count + addWand) << 16);
    mark->cursor = widenCraftPage(stored->cursor);
    if (addWand) mark->cursor = previousCraftPage(mark->cursor);
    for (int i = 0; i < recipeDepth(mark->cursor); ++i) {
        BookCursor back = widenCraftPage(stored->trail.back[i]);
        mark->trail.back[i] = addWand ? previousCraftPage(back) : back;
    }
}

// Only validated pages can become a preview or a navigation target.
static uint32_t bookmarkVersion(const WorkshopRecipes *data) { return CRAFT_LAYOUT | (uint32_t)data->recipeCount << 16; }
static int validCraftBookmark(const CraftBookmark *mark, const WorkshopRecipes *data)
{
    if (!recipeReady(data) || mark->version != bookmarkVersion(data)) return 0;
    int depth = recipeDepth(mark->cursor);
    for (int i = 0; i < depth; ++i)
        if (!validCraftPage(data,mark->trail.back[i],i)) return 0;
    return validCraftPage(data,mark->cursor,depth);
}

static BookCursor restoreCraftPage(const CraftBookmark *mark, BookCursor origin, RecipeTrail *trail)
{
    for (int i = 0; i < recipeDepth(mark->cursor); ++i)
        trail->back[i] = craftPage(mark->trail.back[i],origin);
    return craftPage(mark->cursor,origin);
}

static int craftPageItem(const WorkshopRecipes *data, BookCursor cursor)
{
    if (recipeFinding(cursor)) return finderItem(cursor);
    int index = recipeOrigin(data,cursor);
    if (index < 0 || index >= bookEntryCount(data)) return 0;
    const WorkshopProcess *p = bookEntryProcess(data,index);
    return p ? p->product : data->recipes[index].output;
}
