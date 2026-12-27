// Input and rendering consume the same immutable catalogue. A single value
// carries the selection between the input and display threads.
#pragma once
#include "../../common/include/workshop_book.h"

// 64 bits since Workshop 73: a card number needs eight of them.
typedef uint64_t BookCursor;

enum {
    BOOK_PAGE_MASK = 255, BOOK_AUTO = BOOK_PAGE_MASK, BOOK_DETAIL = 256,
    BOOK_CIRCLE_OK = 512
};
enum BookAction {
    BOOK_LEFT, BOOK_RIGHT, BOOK_UP, BOOK_DOWN, BOOK_L, BOOK_R,
    BOOK_OPEN, BOOK_NEXT, BOOK_BACK, BOOK_RECIPES, BOOK_FIND
};

static int bookDone(const WorkshopQuest *q, WorkshopMarks marks)
{
    return q->marks && (q->marks & marks) == q->marks;
}

static int bookTabs(const WorkshopBook *book) { return book->tipCount > 0 ? WORKSHOP_TABS : WORKSHOP_CHAPTERS; }
static int bookPages(const WorkshopBook *book) { return book->count + book->tipCount; }
static const WorkshopQuest *bookAt(const WorkshopBook *book, int page)
{
    return page < book->count ? &book->quests[page] : &book->tips[page - book->count];
}

static int bookNext(const WorkshopBook *book, WorkshopMarks marks, int chapter)
{
    if (chapter >= WORKSHOP_CHAPTERS) {
        for (int i = 0; i < book->tipCount; ++i) if (book->tips[i].chapter == chapter) return book->count + i;
        return book->count;
    }
    // The route is ordered. Finish it before suggesting a project.
    int fallback = -1, finale = 0;
    for (int i = 0; i < book->count; ++i) {
        const WorkshopQuest *q = &book->quests[i];
        if (chapter >= 0 && q->chapter != chapter) continue;
        if (!q->project) finale = i;
        if (!bookDone(q, marks)) {
            if (!q->project) return i;
            if (fallback < 0) fallback = i;
        }
    }
    if (fallback >= 0) return fallback;
    if (chapter >= 0)
        for (int i = 0; i < book->count; ++i)
            if (book->quests[i].chapter == chapter) return i;
    // On a fully completed world reopen the main story's ending.
    return finale;
}

static int bookPage(const WorkshopBook *book, WorkshopMarks marks, BookCursor cursor)
{
    int index = cursor & BOOK_PAGE_MASK;
    return index < bookPages(book) ? index : bookNext(book, marks, -1);
}

typedef struct BookChapter {
    int first, mainCount, projects;
} BookChapter;

static BookChapter bookLayout(const WorkshopBook *book, int chapter)
{
    BookChapter result = { -1, 0, 0 };
    for (int i = 0; i < bookPages(book); ++i) {
        const WorkshopQuest *q = bookAt(book, i);
        if (q->chapter != chapter) continue;
        if (result.first < 0) result.first = i;
        if (q->project) ++result.projects;
        else ++result.mainCount;
    }
    return result;
}

// Used by both the renderer and vertical navigation. Project positions leave
// space for a small row heading. Main goals occupy the entire width.
enum { BOOK_MAP_WIDTH = 360, BOOK_PROJECT_MARGIN = 60 };
static int bookNodeX(BookChapter layout, int index)
{
    int first = layout.first + layout.mainCount;
    if (index < first)
        return (2 * (index - layout.first) + 1) * BOOK_MAP_WIDTH / (2 * layout.mainCount);
    return BOOK_PROJECT_MARGIN + (2 * (index - first) + 1) *
           (BOOK_MAP_WIDTH - BOOK_PROJECT_MARGIN) / (2 * layout.projects);
}

static int nearestBookNode(BookChapter layout, int selected, int first, int size)
{
    int x = bookNodeX(layout, selected);
    int nearest = first, distance = BOOK_MAP_WIDTH;
    for (int i = first; i < first + size; ++i) {
        int diff = bookNodeX(layout, i) - x;
        if (diff < 0) diff = -diff;
        if (diff < distance) {
            nearest = i;
            distance = diff;
        }
    }
    return nearest;
}

static BookCursor bookMove(const WorkshopBook *book, WorkshopMarks marks, BookCursor cursor,
                         enum BookAction action)
{
    int selected = bookPage(book, marks, cursor);
    const WorkshopQuest *q = bookAt(book, selected);
    BookChapter layout = bookLayout(book, q->chapter);
    int project = layout.first + layout.mainCount;
    switch (action) {
    case BOOK_L: case BOOK_R: {
        int tabs = bookTabs(book);
        int chapter = (q->chapter + tabs + (action == BOOK_L ? -1 : 1)) % tabs;
        selected = bookNext(book, marks, chapter);
        break;
    }
    case BOOK_UP:
        if (q->project)
            selected = nearestBookNode(layout, selected, layout.first, layout.mainCount);
        break;
    case BOOK_DOWN:
        if (!q->project && layout.projects)
            selected = nearestBookNode(layout, selected, project, layout.projects);
        break;
    case BOOK_LEFT: case BOOK_RIGHT: {
        int step = action == BOOK_LEFT ? -1 : 1;
        if (q->project)
            selected = project + (selected - project + layout.projects + step) % layout.projects;
        else if (q->chapter >= WORKSHOP_CHAPTERS)
            selected = layout.first + (selected - layout.first + layout.mainCount + step) % layout.mainCount;
        else {
            // Follow the entire main route, including chapter boundaries.
            // Finishing Heat now leads straight into the Storage guide.
            do selected = (selected + book->count + step) % book->count;
            while (book->quests[selected].project);
        }
        break;
    }
    case BOOK_OPEN:
        cursor ^= BOOK_DETAIL;
        break;
    case BOOK_BACK:
        cursor &= ~BOOK_DETAIL;
        break;
    case BOOK_NEXT:
        selected = bookNext(book, marks, -1);
        break;
    case BOOK_RECIPES: case BOOK_FIND:
        break;
    }
    return (cursor & ~BOOK_PAGE_MASK) | (BookCursor)selected;
}

#include "workshop_recipe_cursor.h"
