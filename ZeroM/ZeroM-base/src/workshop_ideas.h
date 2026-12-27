#pragma once

// A short, freely browsable selection from the existing journal. No new
// progression flags or save data. Quest marks and item pictures are stable
// across insertions in the book and recipe catalogue.
typedef struct WorkshopIdea {
    WorkshopMarks goal;
    uint16_t tip, craft;
    const char *title, *reward, *action;
} WorkshopIdea;

enum { IDEAS_ACROSS = 3, IDEA_HOME = 3, IDEA_WORKS = 6, IDEA_SPACE = 9, IDEA_FLIGHT = 12 };
static const char *const ideaThemes[] = {"First day", "At home", "Automation", "Beyond Earth", "Take flight"};
static const WorkshopIdea workshopIdeas[] = {
    {0, 1018 << 5, 1018 << 5, "Raise a wall", "Copy a whole row",
     "Make a Stone Wand with 3 cobblestone and 2 sticks. Aim at the middle of a row and tap L on top."},
    {Q_OVEN, 0, 0, "Fire an oven", "Forge your steel",
     "Dig 3 clay blocks in a river. Smelt the 12 clay balls. Add 12 cobblestone and 3 coal for a 3x3x3 oven."},
    {0, 1200 << 5, 1056 << 5, "Grow lunch", "16 crops to try",
     "Break tall grass. Plant seeds on wet farmland. Pick with L. Try a salad on the Cutting Board."},

    {Q_CONTROLLER, 0, 0, "Link chests", "Craft from home",
     "Put a Storage Controller against a chest. Quick Craft can use its contents from 8 blocks away."},
    {0, 1016 << 5, 1016 << 5, "Pack a bag", "27 extra slots",
     "Save leather and string for a Backpack. Hold it and use L to pack for a long trip underground."},
    {0, (254 << 5) | 15, (254 << 5) | 15, "A way home", "Skip the walk",
     "Set a Waystone at home and another by your mine. Press L to name them and travel between them."},

    {Q_ENRICH, 0, 0, "Double ore", "Two ingots per ore",
     "Feed one iron ore to the Enrichment Chamber. Smelt the two dust. Try gold and osmium next."},
    {Q_CLOCHE, 0, 0, "Grow fuel", "One lasting seed",
     "Put a Sink by a powered Cloche. Add wheat seeds. Send the wheat into a Crusher to make Bio Fuel."},
    {Q_BUILDER, 0, 0, "Dig a quarry", "Mine into storage",
     "Check the shaft first. Connect power and storage to a Builder, then insert a Quarry Card to start."},

    {0, 1386 << 5, 1386 << 5, "Moon landing", "Leap over craters",
     "Take a pick and one Rocket Fuel. Land on the Moon for Titanium. Keep 4 Moon Cheese for Mars."},
    {0, 1051 << 5, 1051 << 5, "Shrink an oven", "8 seconds a pass",
     "Bring home 4 Titanium. Combine with 4 Coke Oven Bricks and a furnace for a one-block steelworks."},
    {0, 1395 << 5, 1396 << 5, "Mars Warden", "Win a Star Core",
     "Fly to Mars. Bring 4 Ember to the blue light. Defeat the Warden for the Star Core that powers flight."},

    {Q_SUIT, 0, 0, "Suit up", "See in the dark",
     "Use one Decay Core for each piece of the MekaSuit. The helmet lights up caves. Wear all four to fly."},
    {Q_FLIGHT, 0, 0, "First flight", "Fly over your base",
     "Build the flight unit with a Star Core from Mars. Charge it on a cube. Wear the suit and jump twice."},
    {Q_WIRELESS, 0, 0, "Stay aloft", "Charge from home",
     "Use the flight unit on top of a powered Ultimate Energy Cube. Keep the link even on another planet."}
};
enum { IDEA_COUNT = sizeof workshopIdeas / sizeof *workshopIdeas,
       IDEA_THEMES = sizeof ideaThemes / sizeof *ideaThemes };

// Bits 10..16 are private to the picker and its linked guide. Recipe cursors
// still use the original ten-bit quest mask. A card remembers its exact
// picker in the ordinary navigation trail, just like a machine example.
enum { BOOK_IDEAS = 1u << 10, IDEA_SHIFT = 11, IDEA_LINK = 1u << 15, IDEA_DIRECT = 1u << 16 };
static int ideaShown(BookCursor cursor) { return recipeIndex(cursor) < 0 && (cursor & BOOK_IDEAS); }
static int ideaAt(BookCursor cursor)
{
    int which = (int)(cursor >> IDEA_SHIFT) & 15;
    return which < IDEA_COUNT ? which : 0;
}
static BookCursor ideaCursor(BookCursor cursor, int which)
{
    return (cursor & (RECIPE_RETURN | IDEA_DIRECT)) | BOOK_IDEAS | (BookCursor)which << IDEA_SHIFT;
}
static int ideaPage(const WorkshopBook *book, int which)
{
    const WorkshopIdea *idea = &workshopIdeas[which];
    if (idea->goal) {
        for (int i = 0; i < book->count; ++i)
            if (idea->goal == book->quests[i].marks) return i;
    } else {
        for (int i = 0; i < book->tipCount; ++i)
            if (idea->tip == book->tips[i].picture) return book->count + i;
    }
    return -1;
}

static int ideaRecipe(const WorkshopRecipes *data, WorkshopMarks marks, int which)
{
    const WorkshopIdea *idea = &workshopIdeas[which];
    if (idea->goal) {
        int i = recipeSuggestion(data,idea->goal,marks);
        return (data->recipes[i].marks & idea->goal) ? i : -1;
    }
    for (int i = 0; i < data->recipeCount; ++i) {
        const WorkshopRecipeItem *out = &data->items[data->recipes[i].output];
        if (out->id == (idea->craft >> 5) && workshopAux(out) == (idea->craft & 31)) return i;
    }
    return -1;
}

// Suggest a starting point, never lock a theme. Cross the space gap from
// the flight module page even on a world that skipped earlier tasks.
static int ideaStart(WorkshopMarks marks)
{
    if (marks & Q_FLIGHT) return IDEA_FLIGHT + 2;
    if (marks & Q_GRAVITY) return IDEA_FLIGHT + 1;
    if (marks & (Q_CORE | Q_SUIT)) return IDEA_FLIGHT;
    if (marks & Q_SUBSTRATE) return IDEA_SPACE;
    if (marks & Q_CIRCUIT) return IDEA_WORKS;
    if (marks & Q_STEEL) return IDEA_HOME;
    return 0;
}

static BookCursor ideaMove(const WorkshopBook *book, const WorkshopRecipes *data, WorkshopMarks marks,
                           BookCursor cursor, enum BookAction action, RecipeTrail *trail)
{
    int i = ideaAt(cursor), column = i % IDEAS_ACROSS;
    BookCursor base = cursor & RECIPE_RETURN;
    switch (action) {
    case BOOK_LEFT:  return ideaCursor(cursor,i - column + (column + IDEAS_ACROSS - 1) % IDEAS_ACROSS);
    case BOOK_RIGHT: return ideaCursor(cursor,i - column + (column + 1) % IDEAS_ACROSS);
    case BOOK_UP: case BOOK_L:   return ideaCursor(cursor,(i + IDEA_COUNT - IDEAS_ACROSS) % IDEA_COUNT);
    case BOOK_DOWN: case BOOK_R: return ideaCursor(cursor,(i + IDEAS_ACROSS) % IDEA_COUNT);
    case BOOK_FIND: case BOOK_BACK: return base;
    case BOOK_NEXT: return (base & BOOK_CIRCLE_OK) | BOOK_DETAIL | (unsigned)bookNext(book,marks,-1);
    case BOOK_OPEN: case BOOK_RECIPES: {
        int page = ideaPage(book,i);
        if (page < 0) return base;
        BookCursor guide = (base & BOOK_CIRCLE_OK) | BOOK_DETAIL | (unsigned)page;
        if (action == BOOK_OPEN)
            return guide | IDEA_LINK | (cursor & IDEA_DIRECT) | (BookCursor)i << IDEA_SHIFT;
        int index = ideaRecipe(data,marks,i);
        if (index < 0) return guide;
        trail->back[0] = cursor;
        return recipeCursor(guide,index,0,1,-1);
    }
    }
    return cursor;
}
