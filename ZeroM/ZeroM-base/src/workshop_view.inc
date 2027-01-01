// Workshop map and field guide. Cache a 360 x 204 indexed page in CPU RAM
// and expand one line at a time. No framebuffer reads or heap allocations.
#include "workshop_cursor.h"
#include "../include/font.h"
#if defined(__ARM_NEON) && !defined(WORKSHOP_PORTABLE_BLIT)
#include <arm_neon.h>
#define WORKSHOP_VECTOR_ROWS
#endif

#ifndef BOOK_ASSERT
#define BOOK_ASSERT(condition) ((void)0)
#endif
enum {
    WB_W = BOOK_MAP_WIDTH, WB_H = 204,
    WB_INK = 0, WB_NAVY, WB_PAPER, WB_LIP, WB_GRID, WB_LINE, WB_STEEL,
    WB_DIM, WB_MIST, WB_WHITE, WB_GREEN, WB_TEAL, WB_EMERALD, WB_ICE,
    WB_GOLD, WB_AMBER, WB_BROWN, WB_BLUE, WB_LILAC, WB_ROSE, WB_ORANGE,
    WB_PALETTE
};
#define BOOK_RGB(rgb) (0xff000000u | (((rgb) & 255) << 16) | ((rgb) & 0xff00) | (((rgb) >> 16) & 255))
static uint32_t bookColors[256] = {
    BOOK_RGB(0x09121f), BOOK_RGB(0x101d2d), BOOK_RGB(0x1d3044), BOOK_RGB(0x293f55),
    BOOK_RGB(0x1c3146), BOOK_RGB(0x365169), BOOK_RGB(0x526e88),
    BOOK_RGB(0x89a5be), BOOK_RGB(0xc0d4e4), BOOK_RGB(0xf4f8fe),
    BOOK_RGB(0x7cf0b5), BOOK_RGB(0x47d8ce), BOOK_RGB(0x205651), BOOK_RGB(0x9aecff),
    BOOK_RGB(0xffdf88), BOOK_RGB(0xffb74a), BOOK_RGB(0x704628), BOOK_RGB(0x74b6ff),
    BOOK_RGB(0xc2a2ff), BOOK_RGB(0xff8b88), BOOK_RGB(0xfe9264)
};
#undef BOOK_RGB
static int bookColorCount;
// Slots contain indices into bookColors. Index 0 is reserved for the UI,
// so a cleared table denotes an empty palette. At most 235 of 512 slots
// are occupied. Repeated pixels no longer walk the active palette.
static uint8_t bookColorIndex[512];
static uint8_t bookPixels[WB_H][WB_W];
static uint32_t bookRow[960] __attribute__((aligned(64)));

static void bookFill(int x, int y, int w, int h, int color)
{
    if (w <= 0 || h <= 0) return;
    BOOK_ASSERT(x >= 0 && y >= 0 && x + w <= WB_W && y + h <= WB_H);
    if (x < 0 || y < 0 || x + w > WB_W || y + h > WB_H) return;
    if (w == 1 && h == 1) {
        bookPixels[y][x] = (uint8_t)color;
        return;
    }
    for (int i = y; i < y + h; ++i) sceClibMemset(bookPixels[i] + x, color, w);
}

static void bookFrame(int x, int y, int w, int h, int color)
{
    bookFill(x + 1, y, w - 2, 1, color);
    bookFill(x + 1, y + h - 1, w - 2, 1, color);
    bookFill(x, y + 1, 1, h - 2, color);
    bookFill(x + w - 1, y + 1, 1, h - 2, color);
}

static void bookGlyph(int x, int y, int color, unsigned char ch)
{
    BOOK_ASSERT(x >= 0 && y >= 0 && x + 6 <= WB_W && y + 10 <= WB_H);
    if (x < 0 || y < 0 || x + 6 > WB_W || y + 10 > WB_H) return;
    for (int j = 0; j < 10; ++j) {
        unsigned bits = font[ch * 10 + j];
        for (int i = 0; i < 6; ++i)
            if (bits & (128u >> i)) bookPixels[y + j][x + i] = color;
    }
}

static int bookWidth(const char *s)
{
    int width = 0;
    while (*s) width += *s++ == ' ' ? 4 : 6;
    return width;
}

static void bookText(int x, int y, int color, const char *s)
{
    while (*s) {
        if (*s == ' ') x += 4;
        else {
            bookGlyph(x, y, color, *s);
            x += 6;
        }
        ++s;
    }
}

static void bookCenter(int x, int y, int color, const char *s)
{
    bookText(x - bookWidth(s) / 2, y, color, s);
}

static void bookParagraph(int x, int y, int w, int rows, int color, const char *s)
{
    int left = x;
    while (*s && rows > 0) {
        const char *end = s;
        while (*end && *end != ' ') ++end;
        int width = (int)(end - s) * 6;
        BOOK_ASSERT(width <= w);
        if (x > left && x + width > left + w) {
            if (--rows == 0) break;
            x = left;
            y += 11;
        }
        while (s < end) {
            bookGlyph(x, y, color, *s++);
            x += 6;
        }
        if (*s) { ++s; x += 4; }
    }
    BOOK_ASSERT(!*s);
}

static uint8_t bookNear[4096];

static void bookResetColors(void)
{
    bookColorCount = WB_PALETTE;
    sceClibMemset(bookNear,0,sizeof bookNear);
    sceClibMemset(bookColorIndex,0,sizeof bookColorIndex);
}

// Preserve the original item art. Only the visible icons enter the palette.
static int bookInk(uint32_t color)
{
    unsigned slot = (color * 2654435761u) >> 23;
    for (;;) {
        int ink = bookColorIndex[slot];
#ifdef WORKSHOP_PALETTE_TEST
        ++bookColorProbes;
#endif
        if (!ink) break;
        if (bookColors[ink] == color) return ink;
        slot = (slot+1) & 511;
    }
    if (bookColorCount < 256) {
        bookColors[bookColorCount] = color;
        bookColorIndex[slot] = (uint8_t)bookColorCount;
        return bookColorCount++;
    }
    // Highly detailed texture packs may need more colours than the page.
    // Preserve the silhouette and find a nearby shade in the current palette.
    int best = 0, distance = 3 * 256 * 256;
    for (int i = 0; i < 256; ++i) {
        int dr = (int)(bookColors[i] & 255) - (int)(color & 255);
        int dg = (int)((bookColors[i] >> 8) & 255) - (int)((color >> 8) & 255);
        int db = (int)((bookColors[i] >> 16) & 255) - (int)((color >> 16) & 255);
        int cost = dr * dr + dg * dg + db * db;
        if (cost < distance) { best = i; distance = cost; }
    }
    return best;
}

static void bookIcon(int x, int y, int scale, const uint8_t *rgba)
{
    if (!rgba) return;
    for (int py = 0; py < 16; ++py)
        for (int px = 0; px < 16; ++px, rgba += 4) {
            if (rgba[3] < 128) continue;
            uint32_t color = 0xff000000u | rgba[0] | (rgba[1] << 8) | (rgba[2] << 16);
            bookFill(x + px * scale, y + py * scale, scale, scale, bookInk(color));
        }
}

// A page of game pictures has far more shades than the palette has room for.
// Shades that differ in the last bit only share one ink.
static int bookNearInk(uint16_t c)
{
    unsigned key = (c >> 1 & 15) | (c >> 2 & 0xf0) | (c >> 3 & 0xf00);
    if (!bookNear[key]) {
        unsigned r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;
        bookNear[key] = (uint8_t)bookInk(0xff000000u | (r << 3 | r >> 2) | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2) << 16);
    }
    return bookNear[key];
}
static int bookPicture(int x, int y, const WorkshopPicture *art)
{
    if (!art->ink[1]) return 0;
    BOOK_ASSERT(x >= 0 && y >= 0 && x + 16 <= WB_W && y + 16 <= WB_H);
    for (int i = 0; i < 256; ++i) {
        int ink = art->pixels[i >> 1] >> (i & 1 ? 4 : 0) & 15;
        if (ink) bookPixels[y + (i >> 4)][x + (i & 15)] = (uint8_t)bookNearInk(art->ink[ink]);
    }
    return 1;
}

// X, Circle and Square follow the console's button assignment.
enum BookGlyph {
    BG_CHECK, BG_LOCK, BG_STAR, BG_CROSS, BG_CIRCLE, BG_SQUARE, BG_DPAD,
    BG_BOLT, BG_FLIGHT, BG_TRIANGLE, BG_HORIZONTAL, BG_VERTICAL, BG_WIRELESS
};
static void bookSymbol(int x, int y, int color, enum BookGlyph glyph)
{
    BOOK_ASSERT(x >= 0 && y >= 0 && x + 8 <= WB_W && y + 9 <= WB_H);
    static const uint8_t art[][9] = {
        {0,0,1,3,134,204,120,48,0}, {60,66,66,66,255,231,231,255,0},
        {0,24,24,255,126,60,102,66,0}, {0,195,102,60,24,60,102,195,0},
        {0,60,102,195,195,195,102,60,0}, {0,255,195,195,195,195,195,255,0},
        {24,24,24,231,231,24,24,24,0}, {14,28,56,126,28,24,48,32,0},
        {0,24,60,126,231,24,60,102,0}, {0,24,24,36,36,66,66,255,0},
        {0,0,36,102,255,102,36,0,0}, {24,60,126,24,24,126,60,24,0},
        {0,60,195,0,60,66,0,24,24}
    };
    for (int j = 0; j < 9; ++j)
        for (int i = 0; i < 8; ++i)
            if (art[glyph][j] & (128 >> i)) bookPixels[y + j][x + i] = color;
}

static void bookMark(int x, int y)
{
    bookFill(x, y + 2, 17, 10, WB_EMERALD);
    for (int i = 0; i < 2; ++i) {
        int page = x + 1 + i * 8;
        bookFill(page, y, 7, 10, WB_WHITE);
        bookFill(page + 1, y + 2, 5, 1, WB_STEEL);
        bookFill(page + 1, y + 4, 5, 1, WB_STEEL);
        bookFill(page + 1, y + 6, 3, 1, WB_STEEL);
    }
    bookFill(x + 12, y + 7, 2, 6, WB_AMBER);
}

static const uint8_t *pageArt(unsigned code);
static const uint8_t *bookNetworkIcon(const WorkshopBook *book, WorkshopMarks marks)
{
    return book->networkIcon ? book->networkIcon(marks) : NULL;
}

static const uint8_t *bookQuestIcon(const WorkshopBook *book, const WorkshopQuest *q)
{
    if (q->icon) return q->icon;
    const uint8_t *own = q->picture ? pageArt(q->picture) : NULL;
    if (own) return own;
    if (q->chapter >= WORKSHOP_CHAPTERS) return book->tipIcon ? book->tipIcon((int)(q - book->tips)) : NULL;
    return bookNetworkIcon(book, q->marks);
}

static void bookHeader(const WorkshopBook *book, WorkshopMarks marks, int chapter)
{
    int main = 0, cleared = 0, projects = 0, extras = 0;
    uint32_t incomplete = 0;
    for (int i = 0; i < book->count; ++i) {
        const WorkshopQuest *q = &book->quests[i];
        int done = bookDone(q, marks);
        if (q->project) {
            ++projects;
            extras += done;
        } else {
            ++main;
            cleared += done;
            if (!done) incomplete |= 1u << q->chapter;
        }
    }
    bookFill(0, 0, WB_W, 22, WB_INK);
    bookMark(9, 5);
    bookText(32, 6, WB_WHITE, "WORKSHOP");
    bookText(85, 6, WB_TEAL, "JOURNAL");
    char count[16];
    sceClibSnprintf(count, sizeof count, "%d/%d", cleared, main);
    bookText(274 - bookWidth(count), 6, WB_WHITE, count);
    int step = main ? 96 / main : 0;
    for (int i = 0; i < main; ++i) {
        int x = 148 + i * step;
        bookFill(x, 8, step - 1, 6, i < cleared ? WB_TEAL : WB_LINE);
        if (i < cleared) bookFill(x, 8, step - 1, 1, WB_GREEN);
    }
    bookFill(288, 5, 1, 12, WB_LINE);
    bookSymbol(305, 7, WB_GOLD, BG_STAR);
    sceClibSnprintf(count, sizeof count, "%d/%d", extras, projects);
    bookText(319, 6, WB_GOLD, count);

    bookFill(0, 22, WB_W, 18, WB_PAPER);
    bookFill(0, 39, WB_W, 1, WB_LINE);
    // Every chapter is a picture, the open one also has its name.
    int tabs = bookTabs(book), name = bookWidth(book->chapters[chapter]) + 5, x = 0;
    int space = WB_W - tabs * 16 - name;
    BOOK_ASSERT(space >= tabs * 8);
    for (int i = 0; i < tabs; ++i) {
        int done = i < WORKSHOP_CHAPTERS && !(incomplete & (1u << i)), open = i == chapter;
        int margin = space / (tabs - i), width = 16 + margin + (open ? name : 0), left = x + margin / 2;
        space -= margin;
        if (open) {
            bookFill(x, 22, width, 16, WB_EMERALD);
            bookFill(x, 38, width, 2, WB_TEAL);
        } else if (i && i != chapter + 1) bookFill(x, 26, 1, 9, WB_LINE);
        const uint8_t *art = bookQuestIcon(book, bookAt(book, bookLayout(book, i).first));
        if (art) bookIcon(left, 22, 1, art);
        if (open) bookText(left + 21, 25, WB_WHITE, book->chapters[i]);
        if (done) bookFill(left, 38, 16 + (open ? name : 0), 1, WB_GREEN);
        x += width;
    }
}

enum { BOOK_RECIPE_X = 172 };
static void bookFooter(BookCursor cursor, int direct, int recipes, int slots)
{
    int circle = cursor & BOOK_CIRCLE_OK;
    int guide = cursor & BOOK_DETAIL;
    int fromList = guide && recipeIndex(cursor) < 0 && recipeParent(cursor) >= 0;
    bookFill(0, 185, WB_W, 19, WB_INK);
    bookFill(0, 185, WB_W, 1, WB_LINE);
    bookSymbol(7, 191, WB_MIST, BG_DPAD);
    if (!recipes) bookText(20, 190, WB_MIST, "Move");
    int shoulder = recipes ? 21 : 60, open = recipes ? 76 : 149, next = recipes ? 124 : 212;
    bookFrame(shoulder, 189, 23, 12, WB_STEEL);
    bookText(shoulder + 3, 190, WB_WHITE, "L/R");
    bookText(shoulder + 28, 190, WB_MIST, recipes ? "Tab" : "Chapter");
    bookSymbol(open, 191, circle ? WB_ROSE : WB_BLUE, circle ? BG_CIRCLE : BG_CROSS);
    bookText(open + 13, 190, WB_WHITE, guide ? "Map" : "Guide");
    bookSymbol(next, 191, WB_LILAC, BG_SQUARE);
    bookText(next + 13, 190, slots ? WB_WHITE : WB_MIST, slots ? "Slots" : recipes ? "Next" : "Next goal");
    if (recipes) {
        bookSymbol(BOOK_RECIPE_X, 191, WB_TEAL, BG_TRIANGLE);
        bookText(185, 190, WB_WHITE, fromList ? "Recipe" : "Recipes");
        bookFrame(233, 189, 35, 12, WB_STEEL);
        bookText(236, 190, WB_WHITE, "Start");
        bookText(272, 190, WB_MIST, "Ideas");
    }
    bookSymbol(309, 191, circle ? WB_BLUE : WB_ROSE, circle ? BG_CROSS : BG_CIRCLE);
    bookText(321, 190, WB_MIST, fromList ? "List" : cursor & IDEA_LINK ? "Ideas" : guide || !direct ? "Back" : "Close");
}

static const char *bookMissing(const WorkshopBook *book, const WorkshopQuest *q, WorkshopMarks marks)
{
    WorkshopMarks missing = q->prerequisite & ~marks;
    if (missing)
        for (int i = 0; i < book->count; ++i)
            if (missing & book->quests[i].marks) return book->quests[i].label;
    return NULL;
}

static void bookHeading(const WorkshopBook *book, const WorkshopQuest *q, int y, WorkshopMarks marks)
{
    int done = bookDone(q, marks), tip = q->chapter >= WORKSHOP_CHAPTERS;
    const char *missing = done ? NULL : bookMissing(book, q, marks);
    char state[32];
    if (missing) sceClibSnprintf(state, sizeof state, "After %s", missing);
    else if (done) sceClibSnprintf(state, sizeof state, q->project ? "Project done" : "Complete");
    else if (q->illustration == BOOK_SUIT || q->illustration == BOOK_TOOLS) {
        int total = 0, found = 0;
        for (WorkshopMarks bits = q->marks; bits; bits &= bits - 1) {
            ++total;
            found += !!(bits & -bits & marks);
        }
        sceClibSnprintf(state, sizeof state, "%d/%d crafted", found, total);
    } else sceClibSnprintf(state, sizeof state, tip ? q->chapter != WORKSHOP_TIPS ? book->chapters[q->chapter] : q->project || q->picture ? "Tip" : "Switch in Extras" : q->project ? "Project" : "Try now");

    bookFill(9, y + 1, 2, 8, q->project ? WB_GOLD : WB_TEAL);
    bookText(16, y, WB_WHITE, q->title);
    int left = 349 - bookWidth(state);
    int color = done ? WB_GREEN : missing ? WB_MIST : q->project ? WB_GOLD : WB_TEAL;
    BOOK_ASSERT(left - 16 > 16 + bookWidth(q->title));
    if (done || (q->project && !tip && !missing))
        bookSymbol(left - 12, y + 1, color, done ? BG_CHECK : BG_STAR);
    bookText(left, y, color, state);
}

static void bookNode(const WorkshopBook *book, int index, int x, int y, int selected, WorkshopMarks marks)
{
    const WorkshopQuest *q = bookAt(book, index);
    int done = bookDone(q, marks);
    int locked = !done && (q->prerequisite & ~marks);
    int accent = done ? WB_GREEN : locked ? WB_STEEL : q->project ? WB_GOLD : WB_TEAL;
    int focus = selected == index;
    int edge = focus ? WB_AMBER : accent;
    bookFill(x - 12, y - 12, 25, 26, WB_INK);
    bookFrame(x - 12, y - 12, 25, 25, edge);
    bookFill(x - 11, y - 11, 23, 23, focus ? WB_BROWN : done ? WB_EMERALD : locked ? WB_NAVY : WB_LIP);
    bookFill(x - 10, y - 11, 21, 1, focus ? WB_GOLD : done ? WB_TEAL : locked ? WB_LINE : WB_STEEL);
    bookIcon(x - 8, y - 8, 1, bookQuestIcon(book, q));
    if (focus) {
        for (int i = -1; i <= 1; i += 2)
            for (int j = -1; j <= 1; j += 2) {
                int a = x + i * 14, b = y + j * 14;
                bookFill(i < 0 ? a : a - 4, b, 5, 1, WB_GOLD);
                bookFill(a, j < 0 ? b : b - 4, 1, 5, WB_GOLD);
            }
    }
    if (done) {
        bookFill(x + 5, y + 5, 10, 10, WB_INK);
        bookSymbol(x + 6, y + 6, WB_GREEN, BG_CHECK);
    }
    int label = focus ? WB_GOLD : done ? WB_GREEN : locked ? WB_DIM : WB_WHITE;
    bookCenter(x, y + 15, label, q->label);
}

static void bookLink(int x1, int x2, int y, int color)
{
    bookFill(x1, y, x2 - x1, 1, color);
    int mid = (x1 + x2) / 2;
    for (int d = 0; d < 4; ++d) {
        bookFill(mid - d, y - d, 2, 1, color);
        bookFill(mid - d, y + d, 2, 1, color);
    }
}

#include "workshop_glyphs.inc"
static const uint8_t *recipeArt(const WorkshopRecipes *data, int index);
// Our own art first, then the few cells kept from the sheets, then the game's
// picture. The cells know no kinds, so they only serve our own items.
static int itemPicture(const WorkshopRecipes *data, int item, int x, int y)
{
    const uint8_t *art = recipeArt(data,item);
    if (art) { bookIcon(x,y,1,art); return 1; }
    if (item < data->ownItems && recipeStamp(x,y,data->items[item].id)) return 1;
    return data->pictures && item ? bookPicture(x,y,&data->pictures[item]) : 0;
}
static const uint8_t *recipeArt(const WorkshopRecipes *data, int index)
{
    const WorkshopRecipeItem *item = &data->items[index];
    const uint8_t *art = data->icon ? data->icon(item->id, workshopAux(item)) : NULL;
    return art || !item->id ? art : pageArt((unsigned)item->id << 5 | (unsigned)workshopAux(item));
}

#include "workshop_steps.inc"
#include "workshop_ideas.inc"

static void bookMap(const WorkshopBook *book, const WorkshopRecipes *recipes, int selected, WorkshopMarks marks)
{
    const WorkshopQuest *q = bookAt(book, selected);
    int tips = q->chapter >= WORKSHOP_CHAPTERS;
    BookChapter layout = bookLayout(book, q->chapter);
    int y = layout.projects ? 58 : 78;
    bookFill(0, 40, WB_W, 85, WB_NAVY);
    for (int j = 45; j < 125; j += 10)
        for (int i = 5; i < WB_W; i += 10) bookPixels[j][i] = WB_LIP;
    for (int i = 1; i < layout.mainCount && !tips; ++i) {  // tips have no order
        int x = bookNodeX(layout, layout.first + i);
        int color = bookDone(&book->quests[layout.first + i - 1], marks) ? WB_TEAL : WB_LINE;
        bookLink(bookNodeX(layout, layout.first + i - 1), x, y, color);
    }
    for (int i = layout.first; i < layout.first + layout.mainCount; ++i)
        bookNode(book, i, bookNodeX(layout, i), y, selected, marks);

    if (layout.projects) {
        int start = layout.first + layout.mainCount;
        bookFill(0, 85, WB_W, 40, WB_INK);
        if (!tips) bookSymbol(17, 93, WB_GOLD, BG_STAR);
        bookSymbol(tips ? 26 : 35, 93, WB_MIST, BG_VERTICAL);
        bookCenter(30, 106, WB_GOLD, q->chapter == WORKSHOP_FOOD ? "Meals" : q->chapter == WORKSHOP_TOOLS ? "Metals" : q->chapter == WORKSHOP_BEYOND ? "Finds" : tips ? "More" : layout.projects == 1 ? "Project" : "Projects");
        bookFill(BOOK_PROJECT_MARGIN, 92, 1, 25, WB_LINE);
        for (int i = start; i < start + layout.projects; ++i)
            bookNode(book, i, bookNodeX(layout, i), 100, selected, marks);
    } else {
        bookCenter(180, 109, WB_MIST, "Read ahead with Left or Right. You can open any page.");
    }
    bookFill(0, 125, WB_W, 60, WB_PAPER);
    bookFill(0, 125, WB_W, 1, WB_LINE);
    bookHeading(book, q, 131, marks);
    const char *summary = q->summary;
    if (q->illustration == BOOK_FLIGHT && bookDone(q, marks)) {
        const WorkshopQuest *next = &book->quests[bookNext(book, marks, -1)];
        if (bookDone(next, marks))
            summary = "All goals and projects complete! Try building a rooftop charging pad above a fully automatic 5x ore line.";
        else if (next->project)
            summary = "You earned your wings! The main route is complete. Press Square to find your next side project.";
        else
            summary = "First flight! Take a lap over the oven that started it all. Square finds any goals you skipped.";
    }
    bookParagraph(10, 144, 340, bookNeeds(recipes, book, selected, marks, 167) ? 2 : 3, WB_MIST, summary);
}

static const uint8_t recipeColors[RECIPE_KINDS] = {
    WB_ICE, WB_GOLD, WB_GREEN, WB_LILAC, WB_ROSE, WB_TEAL, WB_ORANGE, WB_WHITE, WB_AMBER
};

// The guide and the full card use the same grid, art and key colours.
// A short legend leaves room for nine native 16 x 16 icons.
static int bookRecipe(const WorkshopRecipes *data, const WorkshopQuest *q)
{
    static const char *const casing[] = {"Steel", "Glass", "Osmium"};
    static const char *const chamber[] = {"Redstone", "Circuit", "Iron", "Casing"};
    static const char *const module[] = {"Alloy", "Star", "Decay", "Elite", "Sub."};
    if (!data) return 0;
    const WorkshopRecipe *card = &data->recipes[recipeSuggestion(data, q->marks, 0)];
    if (!(card->marks & q->marks)) return 0;
    const char *const *legend = q->illustration == BOOK_CASING ? casing :
                                q->illustration == BOOK_CHAMBER ? chamber : module;
    RecipeList list = recipeList(card);
    int count = legend == chamber ? 4 : legend == module ? 5 : 3;
    BOOK_ASSERT(list.size == count);
    if (list.size != count) return 0;
    for (int i = 0; i < count; ++i) {
        int item = list.item[i];
        if (!item || item >= data->itemCount) return 0;
        const uint8_t *art = recipeArt(data, item);
        bookText(64, 100 - count * 6 + i * 12, recipeColors[i], legend[i]);
        for (int j = 0; j < 9; ++j) {
            if (card->cells[j] != item) continue;
            int x = 5 + (j % 3) * 19, y = 72 + (j / 3) * 19;
            bookFill(x, y, 18, 18, WB_INK);
            bookFrame(x, y, 18, 18, recipeColors[i]);
            if (art) bookIcon(x + 1, y + 1, 1, art);
            else if (!recipeStamp(x + 1, y + 1, data->items[item].id))
                bookGlyph(x + 6, y + 4, recipeColors[i], 'A' + i);
        }
    }
    return 1;
}

#include "oven_scene.inc"
#include "core_scene.inc"
#include "pool_scene.inc"
// The finished build as it looks in the world.
static void bookScene(const uint8_t *cells, const uint32_t *ink, int w, int h)
{
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (cells[y * w + x]) bookPixels[STEP_TOP + 1 + (STEP_H - 2 - h) / 2 + y][2 + (STEP_W - w) / 2 + x] = (uint8_t)bookInk(ink[cells[y * w + x]]);
}

static void bookWiring(void)
{
    // Overhead view. Each neighbour touches one face of the controller.
    static const uint16_t art[] = {1049 << 5 | 3, 254 << 5 | 8, 1049 << 5 | 4, 54 << 5};
    bookCenter(59, 68, WB_ICE, "TOP VIEW");
    bookFill(30, 92, 58, 3, WB_TEAL);
    bookFill(58, 94, 3, 24, WB_TEAL);
    for (int i = 0; i < 4; ++i) stepPicture(i == 3 ? 51 : 17 + i * 34, i == 3 ? 114 : 85, art[i], 1);
}

#include "workshop_diagrams.inc"

static void bookPipes(void)
{
    bookCenter(59, 66, WB_ICE, "CONFIGURATOR");
    bookFill(29, 87, 60, 5, WB_STEEL);
    bookFill(29, 88, 60, 1, WB_ICE);
    bookFill(53, 84, 12, 11, WB_LIP);
    bookFrame(53, 84, 12, 11, WB_TEAL);
    for (int i = 0; i < 4; ++i) {
        bookFill(60 - i, 89 - i, 2, 1, WB_WHITE);
        bookFill(60 - i, 89 + i, 2, 1, WB_WHITE);
    }
    for (int i = 0; i < 2; ++i) {
        int x = 13 + 70 * i;
        bookChest(x, 80);
        bookCenter(x + 11, 102, WB_MIST, i ? "PUSH" : "PULL");
    }
    bookCenter(59, 119, WB_GOLD, "3 iron + redstone");
}

static void bookFootprint(void)
{
    bookCenter(59, 63, WB_ICE, "7x7 TOP VIEW");
    for (int row = 0; row < 7; ++row)
        for (int col = 0; col < 7; ++col) {
            int edge = !row || row == 6 || !col || col == 6;
            bookFill(32 + col * 8, 73 + row * 8, 7, 7, edge ? WB_STEEL : WB_LIP);
        }
    bookFill(55, 96, 9, 9, WB_GOLD);
    bookGlyph(57, 95, WB_INK, 'B');
    bookCenter(59, 129, WB_GOLD, "B = Builder");
}

static void bookCrystals(const uint8_t *icon)
{
    bookCenter(59, 65, WB_WHITE, "5 CRYSTALS");
    for (int i = 0; i < 5; ++i) {
        int x = 13 + i * 19;
        bookIcon(x, 76, 1, icon);
        bookFill(x, 93, 16, 1, i < 2 ? WB_GREEN : i < 4 ? WB_ICE : WB_GOLD);
    }
    bookCenter(59, 98, WB_GREEN, "2 for reactor");
    bookCenter(59, 110, WB_ICE, "2 for helmet");
    bookCenter(59, 122, WB_GOLD, "1 spare");
}

static void bookReactor(void)
{
    static const char *const floor[] = {"CCCCCCCCC", "CCCCWCCRC", "CCCCWCCCC", "CCCCCCCCC"};
    for (int i = 0; i < 4; ++i) {
        int x = 22 + (i % 2) * 51;
        int y = 65 + (i / 2) * 36;
        bookGlyph(x - 10, y + 10, WB_DIM, '1' + i);
        for (int j = 0; j < 9; ++j) {
            char cell = floor[i][j];
            int tx = x + (j % 3) * 10, ty = y + (j / 3) * 10;
            int color = cell == 'C' ? WB_MIST : cell == 'W' ? WB_ICE : cell == 'P' ? WB_GOLD : WB_GREEN;
            bookFill(tx, ty, 9, 9, cell == 'C' ? WB_LIP : WB_EMERALD);
            if (cell != 'C') bookGlyph(tx + 2, ty - 1, color, cell);
        }
    }
}

static void bookEquipment(const WorkshopQuest *q, WorkshopMarks marks)
{
    int first = q->illustration == BOOK_SUIT ? 0 : 4, n = first ? 2 : 4;
    for (int i = 0; i < n; ++i) {
        int x = 20 + i % 2 * 42, y = (n > 2 ? 66 : 84) + i / 2 * 36;
        int done = marks & (1u << (15 + first + i));
        bookFill(x, y, 34, 34, WB_INK);
        bookFrame(x, y, 34, 34, done ? WB_EMERALD : WB_LINE);
        stepPicture(x + 1, y + 1, (unsigned)(1144 + first + i) << 5, 2);
        if (done) bookSymbol(x + 25, y + 24, WB_GREEN, BG_CHECK);
    }
}

// The full 640 kFE lasts 320 seconds. Show the same charge thresholds in
// the guide as the HUD, so players learn the warning colors before takeoff.
static void bookGauge(int x, int y, int energy, int flying)
{
    int color = energy <= 20 ? WB_ROSE : energy <= 60 ? WB_AMBER : WB_TEAL;
    char charge[16];
    sceClibSnprintf(charge, sizeof charge, "%d kFE", energy);
    bookFill(x, y, 88, 15, WB_INK);
    bookSymbol(x + 4, y + 3, color, flying ? BG_FLIGHT : BG_BOLT);
    bookFill(x + 16, y + 5, 25, 5, WB_LINE);
    bookFill(x + 16, y + 5, (energy * 25 + 639) / 640, 5, color);
    bookText(x + 45, y + 2, energy <= 60 ? color : WB_WHITE, charge);
}

static void bookGuide(const WorkshopBook *book, const WorkshopRecipes *recipes, int selected, WorkshopMarks marks)
{
    const WorkshopQuest *q = bookAt(book, selected);
    bookFill(0, 40, WB_W, 102, WB_NAVY);
    bookHeading(book, q, 46, marks);
    bookFill(9, 60, 342, 1, WB_LINE);
    bookSteps(q->instructions, q->illustration != BOOK_ICON);
    switch (q->illustration) {
    case BOOK_ICON:
        break;
    case BOOK_CORE:
        bookScene(coreScene[0], coreSceneInk, CORE_SCENE_W, CORE_SCENE_H);
        break;
    case BOOK_POOL:
        bookScene(poolScene[0], poolSceneInk, POOL_SCENE_W, POOL_SCENE_H);
        break;
    case BOOK_OVEN:
        bookScene(ovenScene[0], ovenSceneInk, OVEN_SCENE_W, OVEN_SCENE_H);
        break;
    case BOOK_CASING: case BOOK_CHAMBER: case BOOK_MODULE:
        if (!bookRecipe(recipes, q)) bookIcon(35, 76, 3, bookQuestIcon(book, q));
        break;
    case BOOK_WIRING:
        bookWiring();
        break;
    case BOOK_PIPES:
        bookPipes();
        break;
    case BOOK_CONTROLLER: case BOOK_CABLE: case BOOK_GRID: case BOOK_IMPORT: case BOOK_EXPORT:
        bookStorageLine(book, q->illustration);
        break;
    case BOOK_CRAFT:
        bookGridCraft(book);
        break;
    case BOOK_DRIVE: case BOOK_FILTER:
        bookNineSlots(book, q->illustration == BOOK_FILTER);
        break;
    case BOOK_DISK:
        bookDisks();
        break;
    case BOOK_REMOTE:
        bookRemote(book);
        break;
    case BOOK_CHANNELS:
        bookChannels(book, q->marks);
        break;
    case BOOK_UPGRADES:
        bookUpgrades(q->marks);
        break;
    case BOOK_BUILDER:
        bookFootprint();
        break;
    case BOOK_CRYSTALS:
        bookCrystals(q->icon);
        break;
    case BOOK_REACTOR:
        bookReactor();
        break;
    case BOOK_SUIT: case BOOK_TOOLS:
        bookEquipment(q, marks);
        break;
    case BOOK_FLIGHT:
        bookGauge(15, 71, 640, 1);
        bookGauge(15, 92, 60, 1);
        bookGauge(15, 113, 20, 1);
        break;
    }
    bookFill(0, 142, WB_W, 43, WB_PAPER);
    bookFill(0, 142, WB_W, 1, WB_LINE);
    bookSymbol(11, 159, WB_GOLD, BG_BOLT);
    bookText(22, 158, WB_GOLD, "TIP");
    bookParagraph(47, 152, 305, 2, WB_MIST, q->tip);
}

static uint32_t bookOrder;     // the order for the card on this page, or 0
static uint32_t bookFree, bookTaken;   // Creative, and what Square just took there
#include "workshop_recipe_view.inc"

static const WorkshopBook *bookCache;
static const WorkshopBook *bookNoticeCache;
static const WorkshopRecipes *bookCachedRecipes;
static int bookHudValue = -1;
static uint32_t bookPanelKey;          // the open panel that bookPixels holds, 0 once anything else has drawn there
static WorkshopMarks bookCachedMarks;
static BookCursor bookCachedCursor;
static int bookCachedDirect;
static unsigned bookCachedAtlas;
static BenchWord bookCachedReply;

// Each bit covers 12 source pixels (24 or 32 displayed pixels), so both
// horizontal scales begin every group at the same point in their pattern.
enum { WB_GROUP_WIDTH = 12, WB_GROUPS = WB_W / WB_GROUP_WIDTH };
static uint32_t bookChanged[WB_H];

static void bookIndexRows(void)
{
    // The scratch row may still contain a HUD element or another page.
    bookChanged[0] = (1u << WB_GROUPS) - 1;
    for (int y = 1; y < WB_H; ++y) {
        uint32_t changed = 0;
        for (int group = 0; group < WB_GROUPS; ++group) {
            int x = group * WB_GROUP_WIDTH;
            if (memcmp(bookPixels[y] + x, bookPixels[y - 1] + x, WB_GROUP_WIDTH))
                changed |= 1u << group;
        }
        bookChanged[y] = changed;
    }
}

static void bookPaint(const WorkshopBook *book, const WorkshopRecipes *recipes,
                      WorkshopMarks marks, BookCursor cursor, int direct)
{
    unsigned atlas = workshopAtlasRevision();
    BenchWord reply = recipes && recipes->bench && recipeIndex(cursor) >= 0 && recipeIndex(cursor) < recipes->recipeCount
        ? __atomic_load_n(&recipes->bench->reply,__ATOMIC_ACQUIRE) : 0;
    uint32_t order = reply ? __atomic_load_n(&recipes->bench->order,__ATOMIC_ACQUIRE) : 0;
    if (!orderKind(order,recipeIndex(cursor))) order = 0;
    uint32_t free = recipes && recipes->bench ? __atomic_load_n(&recipes->bench->creative,__ATOMIC_ACQUIRE) : 0;
    uint32_t taken = free ? __atomic_load_n(&recipes->bench->taken,__ATOMIC_ACQUIRE) : 0;
    if (reply == bookCachedReply && order == bookOrder && free == bookFree && taken == bookTaken && atlas == bookCachedAtlas &&
        book == bookCache && recipes == bookCachedRecipes && marks == bookCachedMarks &&
        cursor == bookCachedCursor && direct == bookCachedDirect)
        return;
    int selected = bookPage(book, marks, cursor);
    bookOrder = order;
    bookFree = free;
    bookTaken = taken;
    bookResetColors();
    int available = recipeReady(recipes);
    if (available && ideaShown(cursor)) bookIdeas(book,recipes,marks,cursor);
    else if (!available || !recipePage(bookAt(book, selected), recipes, cursor, reply)) {
        bookHeader(book, marks, bookAt(book, selected)->chapter);
        if (cursor & BOOK_DETAIL) bookGuide(book, available ? recipes : NULL, selected, marks);
        else bookMap(book, available ? recipes : NULL, selected, marks);
        int slots = available && (cursor & BOOK_DETAIL) && guideExample(recipes,bookAt(book, selected)->marks) >= 0;
        bookFooter(cursor,direct,available,slots);
    }
    bookIndexRows();
    bookCache = book;
    bookPanelKey = 0;
    bookNoticeCache = NULL;
    bookCachedRecipes = recipes;
    bookHudValue = -1;
    bookCachedMarks = marks;
    bookCachedCursor = cursor;
    bookCachedDirect = direct;
    bookCachedAtlas = atlas;
    bookCachedReply = reply;
}

// Each logical row occupies two or three display rows. Read each 64-byte
// group once and write it to every repeat. Never read back the framebuffer.
// Checking both the start and pitch protects all destinations in the group.
static inline void bookCopyRows(uint32_t *dst, int pitch, int pixels, int repeats)
{
#ifdef WORKSHOP_VECTOR_ROWS
    if ((pixels == 720 || pixels == 960) && !(pitch & 15) && !((uintptr_t)dst & 63u)) {
        // A 720-wide in-world panel has 45 aligned cache lines per row.
        // Stream each one to both scanlines before advancing the source.
        // The wider menu, small overlays and padded rows keep the generic path.
#if defined(__arm__)
        if (pixels == 720 && repeats == 2) {
            const uint32_t *src = bookRow;
            uint32_t *a = dst, *b = dst + pitch;
            unsigned lines = 720 / 16;
            __asm__ volatile(
                "1: vldmia %[src]!, {d0-d7}\n\t"
                "vstmia %[a]!, {d0-d7}\n\t"
                "vstmia %[b]!, {d0-d7}\n\t"
                "subs %[n], %[n], #1\n\t"
                "bne 1b"
                : [src] "+&r"(src), [a] "+&r"(a), [b] "+&r"(b), [n] "+&r"(lines)
                : : "d0","d1","d2","d3","d4","d5","d6","d7","cc","memory");
            return;
        }
#endif
        for (int i = 0; i < pixels; i += 16) {
            uint32x4_t a = vld1q_u32(bookRow + i);
            uint32x4_t b = vld1q_u32(bookRow + i + 4);
            uint32x4_t c = vld1q_u32(bookRow + i + 8);
            uint32x4_t d = vld1q_u32(bookRow + i + 12);
            for (int j = 0; j < repeats; ++j) {
                uint32_t *row = dst + i + j * pitch;
                vst1q_u32(row, a);
                vst1q_u32(row + 4, b);
                vst1q_u32(row + 8, c);
                vst1q_u32(row + 12, d);
            }
        }
        return;
    }
#endif
    for (int j = 0; j < repeats; ++j)
        sceClibMemcpy(dst + j * pitch, bookRow, pixels * 4);
}

// 720 x 408 is the in-world framebuffer. At 960 x 544 use a 3,2,3 pattern
// horizontally and vertically. Both paths respect the framebuffer pitch.
static inline void bookExpandRow(uint32_t *out, const uint8_t *source, int width, int large)
{
    if (large) {
        for (int x = 0; x < width; x += 3) {
            out[0] = out[1] = out[2] = bookColors[source[x]];
            out[3] = out[4] = bookColors[source[x + 1]];
            out[5] = out[6] = out[7] = bookColors[source[x + 2]];
            out += 8;
        }
    } else {
        for (int x = 0; x < width; ++x) {
            out[0] = out[1] = bookColors[source[x]];
            out += 2;
        }
    }
}

static void bookBlitFrom(uint32_t *base, int pitch, int width, int height, int large, int top)
{
    BOOK_ASSERT(top >= 0 && top + height <= WB_H);
    int size = large ? width * 8 / 3 : 2 * width;
    // Pages that stay the same between frames know which parts of a row differ from the row above.
    int indexed = !top && (bookCache ? width == WB_W && height == WB_H : bookPanelKey != 0);
    uint32_t groups = (1u << (width + WB_GROUP_WIDTH - 1) / WB_GROUP_WIDTH) - 1;
    int groupSize = large ? WB_GROUP_WIDTH * 8 / 3 : WB_GROUP_WIDTH * 2;
    for (int y = 0; y < height; ++y) {
        if (indexed) {
            for (uint32_t bits = bookChanged[y] & groups; bits; bits &= bits - 1) {
                int group = __builtin_ctz(bits);
                bookExpandRow(bookRow + group * groupSize, bookPixels[y] + group * WB_GROUP_WIDTH,
                              WB_GROUP_WIDTH, large);
            }
        } else {
            bookExpandRow(bookRow, bookPixels[top + y], width, large);
        }
        // The game repaints every frame. Reuse only our scratch data and
        // still write every visible row, leaving pitch padding untouched.
        int repeats = large && y % 3 != 1 ? 3 : 2;
        bookCopyRows(base, pitch, size, repeats);
        base += pitch * repeats;
    }
}

static void bookBlit(uint32_t *base, int pitch, int width, int height, int large)
{
    bookBlitFrom(base, pitch, width, height, large, 0);
}

static int bookRender(const WorkshopBook *book, const WorkshopRecipes *recipes,
                      BookCursor cursor, int direct,
                      uint32_t *base, int pitch, int width, int height)
{
    if (!base || width < 720 || height < 408 || pitch < width ||
        !book || !book->quests || book->count <= 0 || book->count >= BOOK_PAGE_MASK) return 0;
    int large = width >= 960 && height >= 544;
    int x = (width - (large ? 960 : 720)) / 2;
    int y = (height - (large ? 544 : 408)) / 2;
    bookPaint(book, recipes, workshopRead(book), cursor, direct);
    bookBlit(base + pitch * y + x, pitch, WB_W, WB_H, large);
    return 1;
}

// The HUD occupies a second line below the block name. It borrows a corner
// of the indexed page only while the journal is closed.
static void bookFlightMeter(uint32_t *base, int pitch, int width, int height, int value)
{
    if (!base || width < 188 || pitch < width || height < 68 || value < 0) return;
    int energy = value & 1023;
    // Bits 11 and up hold the linked Ultimate Cube's kFE + 1. A
    // normal module keeps its compact gauge. No extra framebuffer reads.
    int reserve = (value >> 11) - 1;
    if (energy > 640 || reserve > 10240) return;
    int linked = reserve >= 0 && width >= 320;
    if (bookCache || value != bookHudValue) {
        bookGauge(0, 0, energy, value & 1024);
        if (reserve >= 0) {
            char s[16];
            sceClibSnprintf(s,sizeof s,"%d kFE",reserve);
            int color = !reserve ? WB_ROSE : reserve <= 60 ? WB_AMBER : WB_TEAL;
            bookFill(88,0,68,15,WB_NAVY);
            bookSymbol(92,3,color,BG_WIRELESS);
            bookText(104,2,reserve <= 60 ? color : WB_WHITE,s);
        }
        bookCache = NULL;
        bookPanelKey = 0;
        bookHudValue = value;
    }
    int cells = linked ? 156 : 88;
    bookBlit(base + 34 * pitch + width - (2*cells+8),pitch,cells,15,0);
}

// The server publishes the most recent completed page, not a popup backlog.
// Delay consumption until the world is visible again after a machine menu.
typedef struct BookNotice {
    uint64_t until;
    uint32_t pages;
} BookNotice;

static int bookNoticeActive(BookNotice *notice, uint32_t *source, uint64_t now)
{
    if (!source) return 0;
    if (__atomic_load_n(source, __ATOMIC_RELAXED)) {
        uint32_t pages = __atomic_exchange_n(source, 0, __ATOMIC_ACQUIRE) & ~WORKSHOP_RESET;
        notice->pages = pages;
        notice->until = now + (pages == WORKSHOP_WELCOME ? 6000000u : 3500000u);
    }
    return notice->pages && now < notice->until;
}

// Keep the alert below the 15-row flight gauge in the closed journal's
// indexed page. Flight changes no longer trigger another icon lookup, and
// normal frames during a notice do not walk the goal list or format text.
enum { WB_NOTICE_Y = 15, WB_NOTICE_W = 156, WB_NOTICE_H = 29 };
static int bookPaintNotice(const WorkshopBook *book, uint32_t number)
{
    enum { Y = WB_NOTICE_Y, W = WB_NOTICE_W, H = WB_NOTICE_H };
    static WorkshopMarks lastMarks;
    static uint32_t lastNumber;
    WorkshopMarks marks = workshopRead(book);
    if (bookNoticeCache == book && number == lastNumber && marks == lastMarks) return 1;
    int welcome = number == WORKSHOP_WELCOME;
    if (welcome ? marks != 0 : (!number || number > (uint32_t)book->count)) return 0;
    const WorkshopQuest *q = &book->quests[welcome ? 0 : number - 1];
    if (!welcome && !bookDone(q, marks)) return 0;
    int total = 0, done = 0, projects = 0;
    for (int i = 0; i < book->count; ++i) {
        const WorkshopQuest *goal = &book->quests[i];
        int complete = bookDone(goal, marks);
        if (goal->project) projects += complete;
        else { total++; done += complete; }
    }
    int all = !welcome && done + projects == book->count;
    int finale = !welcome && !q->project && done == total;
    int color = welcome ? WB_TEAL : q->project || finale ? WB_GOLD : WB_GREEN;
    int flight = !welcome && q->marks == Q_FLIGHT;
    const char *heading = welcome ? "Workshop ideas" : all ? "All goals complete" : finale ? "Workshop complete" :
                          flight ? "First flight!" : q->project ? "Project complete" : "Quest complete";
    const char *caption = welcome ? "Square then Triangle" :
                          flight ? "You earned your wings" :
                          q->marks == Q_OVEN ? "Load coal in centre" :
                          q->marks == Q_STEEL ? "1 power, 2 Infuser" :
                          bookWidth(q->title) <= W - 34 ? q->title : q->label;
    bookCache = NULL;
    bookPanelKey = 0;
    bookResetColors();
    bookFill(0, Y, W, H, WB_INK);
    bookFrame(0, Y, W, H, WB_LINE);
    bookFill(0, Y + 2, 2, H-4, color);
    bookFill(5, Y + 4, 21, 21, WB_PAPER);
    const uint8_t *wand = welcome ? pageArt(1018u << 5) : NULL;
    bookIcon(8, Y + 6, 1, wand ? wand : bookQuestIcon(book, q));
    bookText(30, Y + 4, color, heading);
    bookText(30, Y + 15, WB_WHITE, caption);
    if (!welcome) {
        char count[16];
        sceClibSnprintf(count, sizeof count, "%d/%d", q->project ? projects : done,
                        q->project ? book->count - total : total);
        int left = W - 4 - bookWidth(count);
        if (left > 33 + bookWidth(heading)) bookText(left, Y + 4, WB_MIST, count);
    }
    bookNoticeCache = book;
    lastNumber = number;
    lastMarks = marks;
    return 1;
}

static void bookNotice(const WorkshopBook *book, uint32_t number, int meter,
                       uint32_t *base, int pitch, int width, int height)
{
    if (!base || pitch < width || width < 600 || height < 200 || !book || !book->quests ||
        book->count < 1 || book->count > WORKSHOP_NOTICE_PAGES || !bookPaintNotice(book, number)) return;
    bookBlitFrom(base + (meter ? 70 : 35) * pitch + width - 2 * WB_NOTICE_W - 8,
                 pitch, WB_NOTICE_W, WB_NOTICE_H, 0, WB_NOTICE_Y);
}
