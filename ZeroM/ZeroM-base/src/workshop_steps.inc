// Guides as picture steps, like building instructions: up to three panels side by side, each with a line of
// pictures and a few words below. Also the pictures that the mods offer, shared by the journal and the pages.
//
// A guide text is "pictures \n words \f pictures \n words". In the picture line:
//   an item     its mark and three characters (page_pictures.h), digits behind it are a count
//   [           the next item sits in a machine slot, [] is an empty slot
//   > + !       an arrow, a plus, a radio link
//   {Down}      a button. X, S, T and O are the four shapes
#include "../../common/include/page_pictures.h"

// The mods register theirs at the start, the display thread only reads.
static PagePicture pagePictures[8];
static int pagePictureCount;
static void addPagePictures(PagePicture from)
{
    for (int i = 0; i < pagePictureCount; ++i) if (pagePictures[i] == from) return;
    if (!from || pagePictureCount == 8) return;
    pagePictures[pagePictureCount] = from;
    __atomic_store_n(&pagePictureCount, pagePictureCount + 1, __ATOMIC_RELEASE);
}
static const uint8_t *pageArt(unsigned code)
{
    const uint8_t *art = NULL;
    for (int i = 0, n = __atomic_load_n(&pagePictureCount, __ATOMIC_ACQUIRE); i < n && !art; ++i)
        art = pagePictures[i]((int)(code >> 5), (int)(code & 31));
    return art;
}
static int stepPicture(int x, int y, unsigned code, int scale)
{
    const uint8_t *art = pageArt(code);
    if (art) { bookIcon(x, y, scale, art); return 1; }
    if (recipeStampScaled(x, y, (int)(code >> 5), scale)) return 1;
    bookFrame(x + 2, y + 2, 16 * scale - 4, 16 * scale - 4, WB_LINE);
    return 0;
}

enum { STEP_W = 115, STEP_TOP = 64, STEP_H = 75, STEP_BAND = 32, STEP_ROOM = STEP_W - 4, STEP_LINES = 3 };

// A count sits on the corner of its item, as in the bag.
static void stepCount(int right, int bottom, const char *digits, int n)
{
    int x = right - n * 6 + 1, y = bottom - 9;
    for (int i = 0; i < n; ++i, x += 6) {
        for (int d = 0; d < 4; ++d) bookGlyph(x + (d & 1 ? 1 : -1), y + (d & 2 ? 1 : -1), WB_INK, (unsigned char)digits[i]);
        bookGlyph(x, y, WB_WHITE, (unsigned char)digits[i]);
    }
}
static int stepKey(int x, int middle, const char *s, int n, int draw)
{
    static const char shape[] = "XSTO";
    static const uint8_t art[] = {BG_CROSS, BG_SQUARE, BG_TRIANGLE, BG_CIRCLE}, ink[] = {WB_BLUE, WB_LILAC, WB_TEAL, WB_ROSE};
    int which = -1;
    for (int i = 0; n == 1 && i < 4; ++i) if (*s == shape[i]) which = i;
    int w = which >= 0 ? 16 : n * 6 + 7;
    if (!draw) return w;
    bookFill(x, middle - 8, w, 16, WB_LIP);
    bookFrame(x, middle - 8, w, 16, WB_MIST);
    if (which >= 0) bookSymbol(x + 4, middle - 4, ink[which], (enum BookGlyph)art[which]);
    else for (int i = 0; i < n; ++i) bookGlyph(x + 4 + i * 6, middle - 4, WB_WHITE, (unsigned char)s[i]);
    return w;
}
// Draws a picture line, or only measures it. Stops at the end of the line.
static int stepRow(int x, int middle, const char *s, int scale, int draw)
{
    int start = x, size = 16 * scale, slot = 0;
    for (; *s && *s != '\n' && *s != '\f'; ++s) {
        if (*s == PAGE_PICTURE || *s == PAGE_LACKING) {
            if (!s[1] || !s[2] || !s[3]) break;
            int top = middle - size / 2;
            if (slot && draw) {
                bookFill(x, top - 1, size + 2, size + 2, WB_INK);
                bookFrame(x, top - 1, size + 2, size + 2, WB_STEEL);
            }
            if (draw) stepPicture(x + slot, top, pagePictureCode(s), scale);
            s += 3;
            int n = 0;
            while (s[1 + n] >= '0' && s[1 + n] <= '9') ++n;
            if (n && draw) stepCount(x + slot + size, top + size, s + 1, n);
            s += n;
            x += size + 2 * slot;
            slot = 0;
        } else if (*s == '[') {
            slot = 1;
            if (s[1] != ']') continue;
            if (draw) {
                bookFill(x, middle - size / 2 - 1, size + 2, size + 2, WB_INK);
                bookFrame(x, middle - size / 2 - 1, size + 2, size + 2, WB_STEEL);
            }
            x += size + 2;
            slot = 0;
            ++s;
        } else if (*s == '{') {
            int n = 0;
            while (s[1 + n] && s[1 + n] != '}') ++n;
            x += stepKey(x, middle, s + 1, n, draw);
            s += n;
            if (s[1]) ++s;
        } else if (*s == '>') {
            if (draw) for (int d = 0; d < 4; ++d) bookFill(x + 2 + d, middle - 4 + d, 1, 8 - 2 * d, WB_TEAL);
            x += 7;
        } else if (*s == '+') {
            if (draw) { bookFill(x + 1, middle - 1, 5, 1, WB_GOLD); bookFill(x + 3, middle - 3, 1, 5, WB_GOLD); }
            x += 7;
        } else if (*s == '!') {
            if (draw) bookSymbol(x + 1, middle - 4, WB_TEAL, BG_WIRELESS);
            x += 10;
        } else if (*s == ' ') x += 4;
    }
    return x - start;
}
// Centred words. Returns the lines they take.
static int stepWords(int centre, int y, int w, const char *s, int draw)
{
    int lines = 0;
    while (*s && *s != '\f') {
        int fit = 0, width = 0, n = 0, wide = 0;
        for (;; ++n) {
            char c = s[n];
            if (!c || c == '\f' || c == ' ') {
                if (wide <= w || !fit) { fit = n; width = wide; }
                if (wide > w || !c || c == '\f') break;
                wide += 4;
            } else wide += 6;
        }
        if (draw) {
            int x = centre - width / 2;
            for (int i = 0; i < fit; ++i) {
                if (s[i] == ' ') x += 4;
                else { bookGlyph(x, y + lines * 11, WB_WHITE, (unsigned char)s[i]); x += 6; }
            }
        }
        ++lines;
        s += fit;
        while (*s == ' ') ++s;
    }
    return lines;
}
static int stepScale(const char *s) { return stepRow(0, 0, s, 2, 0) <= STEP_ROOM ? 2 : 1; }

// The first panel belongs to the drawing of a guide that has one.
static void bookSteps(const char *s, int first)
{
    for (int i = 0; i < 3; ++i) {
        int left = 2 + i * (STEP_W + 5), centre = left + STEP_W / 2;
        bookFrame(left, STEP_TOP, STEP_W, STEP_H, WB_LINE);
        if (i < first || !*s) continue;
        int scale = stepScale(s), w = stepRow(0, 0, s, scale, 0);
        BOOK_ASSERT(w <= STEP_ROOM);
        stepRow(centre - w / 2, STEP_TOP + 3 + STEP_BAND / 2, s, scale, 1);
        while (*s && *s != '\n' && *s != '\f') ++s;
        if (*s == '\n') ++s;
        int lines = stepWords(centre, 0, STEP_ROOM, s, 0);
        BOOK_ASSERT(lines <= STEP_LINES);
        stepWords(centre, STEP_TOP + (lines > 2 ? 39 : 43), STEP_ROOM, s, 1);
        while (*s && *s != '\f') ++s;
        if (*s) ++s;
    }
    BOOK_ASSERT(!*s);
}

// What a goal takes, below its text on the map: the parts of its recipe or its machine, then the result.
static int bookNeeds(const WorkshopRecipes *data, const WorkshopBook *book, int page, WorkshopMarks marks, int y)
{
    if (!data) return 0;
    const WorkshopQuest *q = bookAt(book, page);
    uint16_t item[RECIPE_KINDS], output;
    int count[RECIPE_KINDS], n = 0, made;
    if (q->illustration == BOOK_FLIGHT) return 0;
    // The recipe or the machine that makes what the goal shows. A set shows its next missing piece.
    const uint8_t *goal = bookQuestIcon(book, q);
    int tip = q->chapter >= WORKSHOP_CHAPTERS, card = tip ? tipRecipe(data, q) : recipeSuggestion(data, q->marks, marks);
    if (card >= 0 && !tip && !(data->recipes[card].marks & q->marks)) card = -1;
    int set = q->marks & (q->marks - 1) ? 1 : 0;
    if (!tip && !set && (card < 0 || recipeArt(data, data->recipes[card].output) != goal))
        for (int i = data->recipeCount, end = bookEntryCount(data); i < end; ++i)
            if (recipeArt(data, data->processes[i - data->recipeCount].product) == goal) { card = i; break; }
    if (card < 0) return 0;
    if (card < data->recipeCount) {
        RecipeList list = recipeList(&data->recipes[card]);
        for (; n < list.size; ++n) { item[n] = list.item[n]; count[n] = list.count[n]; }
        output = data->recipes[card].output;
        made = data->recipes[card].amount;
    } else {
        const WorkshopProcess *p = &data->processes[card - data->recipeCount];
        for (int i = 0; i < 3; ++i) if (p->inputs[i].item) { item[n] = p->inputs[i].item; count[n++] = processCost(&p->inputs[i], 1); }
        output = p->product;
        made = p->yield;
    }
    int x = 10;
    for (int i = 0; i <= n; ++i) {
        const WorkshopRecipeItem *it = &data->items[i < n ? item[i] : output];
        int many = i < n ? count[i] : made;
        if (i == n) {
            for (int d = 0; d < 4; ++d) bookFill(x + 2 + d, y + 4 + d, 1, 8 - 2 * d, WB_TEAL);
            x += 14;
        }
        if (!it->id) stepPicture(x, y, (unsigned)(it->aux == 3 ? 1930 : it->aux == 2 ? 1931 : 1932) << 5, 1);
        else stepPicture(x, y, (unsigned)it->id << 5 | (unsigned)workshopAux(it), 1);
        x += 18;
        char text[12];
        sceClibSnprintf(text, sizeof text, it->id ? "%d" : "%d mB", many);
        if (many > 1) { bookText(x, y + 4, i < n ? WB_WHITE : WB_GREEN, text); x += bookWidth(text); }
        x += 8;
    }
    return 1;
}
