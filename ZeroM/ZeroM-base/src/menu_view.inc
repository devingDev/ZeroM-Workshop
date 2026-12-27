// Compact Select+L and direct panels. Share the journal's indexed scratch
// page, not a second framebuffer. Dynamic mod labels can change each tick.
enum PanelKind { PANEL_HOME, PANEL_MODS, PANEL_CONTROLS, PANEL_MOD, PANEL_PIPES, PANEL_LEGACY, PANEL_BOARD, PANEL_RADAR, PANEL_LEVELS, PANEL_WORK, PANEL_TANK };
typedef struct PanelView {
    const Menu *menu;
    const WorkshopBook *book;
    const char *title;
    enum PanelKind kind;
    int version, mods;
    bool circle, direct, rainbow;
    unsigned beat;          // counts up while the page is open, for things that move
} PanelView;

static int panelWidth(const char *s)
{
    int w = 0;
    for (int i = 0; s && i < MAX_NAME_LENGTH && s[i]; ++i) w += s[i] == ' ' ? 4 : 6;
    return w;
}

// Mod-provided labels are bounded independently of the panel size.
static void panelText(int x, int y, int w, int color, const char *s)
{
    int shortened = panelWidth(s) > w;
    int end = x + w - (shortened ? 18 : 0);
    for (int i = 0; s && i < MAX_NAME_LENGTH && s[i] && x + 6 <= end; ++i) {
        if (s[i] == ' ') x += 4;
        else {
            bookGlyph(x, y, color, (unsigned char)s[i]);
            x += 6;
        }
    }
    if (shortened) bookText(x, y, WB_DIM, "...");
}

#include "craft_choice_view.inc"
#include "../../common/include/panel_pictures.h"
#include "panel_art.h"
#include "panel_moves.h"
typedef char everyPictureHasArt[PICTURE_EXTRAS + PANEL_EXTRAS_ART == PICTURE_PLACES && PICTURE_PLACES + PANEL_PLACES_ART == PICTURE_OWN_END &&
                                (int)PANEL_EXTRAS_ART == (int)BOARD_COUNT &&
                                (int)PANEL_SOUNDS_ART == (int)LEVEL_ROWS && PICTURE_SOUNDS + PANEL_SOUNDS_ART == PICTURE_SOUNDS_END ? 1 : -1];
static uint32_t panelDim(uint32_t c) { return 0xff000000u | ((c >> 2 & 0x3f3f3f) + (c >> 4 & 0x0f0f0f) + 0x101010); }
static void panelPicture(int x, int y, unsigned code, int lacking)
{
    int own = (int)(code >> 5);
    int sound = own >= PICTURE_SOUNDS && own < PICTURE_SOUNDS_END;
    if (sound || (own >= PICTURE_EXTRAS && own < PICTURE_OWN_END)) {
        const uint8_t *symbol = panelArt[sound ? own - PICTURE_SOUNDS + PICTURE_OWN_END - PICTURE_EXTRAS : own - PICTURE_EXTRAS];
        for (int i = 0; i < 256; ++i) {
            int ink = symbol[i >> 1] >> (i & 1 ? 4 : 0) & 15;
            if (ink) bookPixels[y + (i >> 4)][x + (i & 15)] = (uint8_t)bookInk(lacking ? panelDim(panelInks[ink - 1]) : panelInks[ink - 1]);
        }
        return;
    }
    const uint8_t *art = pageArt(code);
    const uint32_t *sprite = art ? NULL : workshopSprite((int)(code >> 5));
    if (!art && !sprite) { bookFrame(x + 2, y + 2, 12, 12, WB_LINE); return; }
    for (int i = 0; i < 256; ++i) {
        uint32_t c = art ? (art[4 * i + 3] < 128 ? 0 : 0xff000000u | art[4 * i] | art[4 * i + 1] << 8 | art[4 * i + 2] << 16)
                         : __atomic_load_n(sprite + i, __ATOMIC_RELAXED);
        if (!c) continue;
        if (lacking) c = panelDim(c);
        bookPixels[y + (i >> 4)][x + (i & 15)] = (uint8_t)bookInk(c);
    }
}
// Draws one side of a row, or only measures it. Stops at the end or at the tab.
static int panelRich(int x, int y, int color, int plain, const char *s, int draw)
{
    int start = x, ink = color;
    for (int i = 0; s && i < MAX_NAME_LENGTH && s[i] && s[i] != '\t'; ++i) {
        if (s[i] == PAGE_FAINT) ink = WB_DIM;
        else if (s[i] == PAGE_PICTURE || s[i] == PAGE_LACKING) {
            if (!s[i + 1] || !s[i + 2] || !s[i + 3]) break;
            if (x > start) x += 5;
            if (draw) panelPicture(x, y, pagePictureCode(s + i), s[i] == PAGE_LACKING);
            ink = s[i] == PAGE_LACKING ? WB_ROSE : plain;
            x += 18;
            i += 3;
        } else {
            if (s[i] != ' ' && draw) bookGlyph(x, y + 4, ink, (unsigned char)s[i]);
            x += s[i] == ' ' ? 4 : 6;
        }
    }
    return x - start;
}
static const char *panelSecond(const char *s)          // what stands on the right
{
    for (int i = 0; s && i < MAX_NAME_LENGTH && s[i]; ++i) if (s[i] == '\t') return s + i + 1;
    return NULL;
}
static int panelPictured(const Tab *tab)
{
    for (int i = 0; tab->entries && i < tab->entry_count && i < MAX_ENTRIES_PER_TAB; ++i)
        for (const char *s = tab->entries[i].name; s && *s; ++s)
            if (*s == PAGE_PICTURE || *s == PAGE_LACKING) return 1;
    return 0;
}
static int panelRichWidth(const char *s)
{
    const char *second = panelSecond(s);
    return panelRich(0, 0, 0, 0, s, 0) + (second ? 8 + panelRich(0, 0, 0, 0, second, 0) : 0);
}

static int actionCount(const Tab *tab)
{
    if (!tab || !tab->entries) return 0;
    int end = tab->entry_count;
    while (end > 0 && !tab->entries[end - 1].func) --end;
    return end ? end : tab->entry_count;
}

static void panelHeader(const PanelView *view, int w, int selected, int actions)
{
    bookFill(1, 1, w - 2, 20, WB_INK);
    bookFrame(8, 5, 13, 12, WB_TEAL);
    bookGlyph(12, 6, WB_TEAL, 'Z');
    char text[32];
    if (view->kind <= PANEL_CONTROLS) {
        sceClibSnprintf(text, sizeof text, "ZeroM v%d", view->version);
        bookText(28, 6, WB_WHITE, text);
        bookText(96, 6, WB_DIM, "by Bizzy");
        sceClibSnprintf(text, sizeof text, "%d mods", view->mods);
    } else {
        panelText(28, 6, w - 102, WB_WHITE, view->title);
        if (view->kind == PANEL_BOARD) sceClibSnprintf(text, sizeof text, "%d on", selected);
        else if (view->kind == PANEL_PIPES || view->kind == PANEL_LEVELS || view->kind == PANEL_WORK || view->kind == PANEL_TANK) text[0] = 0;
        else sceClibSnprintf(text, sizeof text, "%d / %d", actions ? selected + 1 : 0, actions);
    }
    int width = bookWidth(text);
    if (width <= 60) bookText(w - 10 - width, 6, WB_ICE, text);
}

static void panelTabs(const Menu *menu, int w)
{
    int count = menu->tab_count > 3 ? 3 : menu->tab_count;
    int first = menu->current_shown_tab > 0 ? menu->current_shown_tab - 1 : 0;
    if (first + count > menu->tab_count) first = menu->tab_count - count;
    for (int i = 0; i < count; ++i) {
        int active = first + i == menu->current_shown_tab;
        int x = 1 + i * (w - 2) / count;
        int size = 1 + (i + 1) * (w - 2) / count - x;
        const char *label = menu->tabs[first + i].name;
        bookFill(x, 21, size, 17, active ? WB_EMERALD : WB_PAPER);
        bookFill(x, 37, size, active ? 2 : 1, active ? WB_TEAL : WB_LINE);
        int width = panelWidth(label);
        panelText(x + (width < size - 8 ? (size - width) / 2 : 4), 24, size - 8,
                  active ? WB_WHITE : WB_MIST, label);
    }
}

static void panelFooter(const PanelView *view, int w, int y, const char *action)
{
    int tabs = view->menu->tab_count > 1;
    int close = view->direct || view->kind <= PANEL_CONTROLS;
    bookFill(1, y, w - 2, 18, WB_INK);
    bookFill(1, y, w - 2, 1, WB_LINE);
    bookSymbol(10, y + 6, WB_MIST, BG_DPAD);
    bookText(23, y + 5, WB_MIST, view->kind == PANEL_PIPES ? "Side" : view->kind == PANEL_LEVELS ? "Volume" : "Move");
    if (tabs) {
        bookFrame(61, y + 4, 23, 12, WB_STEEL);
        bookText(64, y + 5, WB_WHITE, "L/R");
        bookText(89, y + 5, WB_MIST, "Tabs");
    }
    if (action) {
        int x = tabs ? w / 2 : w / 2 - 23;
        bookSymbol(x, y + 6, view->circle ? WB_ROSE : WB_BLUE, view->circle ? BG_CIRCLE : BG_CROSS);
        bookText(x + 13, y + 5, WB_WHITE, action);
    }
    bookSymbol(w - 52, y + 6, view->circle ? WB_BLUE : WB_ROSE, view->circle ? BG_CROSS : BG_CIRCLE);
    bookText(w - 39, y + 5, WB_MIST, close ? "Close" : "Back");
}

static void panelFocus(int w, int y, int h)
{
    bookFill(5, y, w - 10, h, WB_LIP);
    bookFill(5, y, 2, h, WB_GOLD);
}

static void panelHint(int w, int y, int color, const char *s)
{
    bookFill(1, y, w - 2, 17, WB_PAPER);
    panelText(10, y + 3, w - 20, color, s);
}

static void panelHome(const PanelView *view, const Tab *tab, int selected, int w)
{
    const char *hint = "Browse installed mods and developer tools.";
    for (int i = 0; i < tab->entry_count; ++i) {
        int y = 43 + i * 18;
        const char *name = tab->entries[i].name;
        int journal = !sceClibStrcmp(name, "Workshop Journal");
        int recipes = !sceClibStrcmp(name, "Quick Craft");
        int extras = !sceClibStrcmp(name, "Extras"), sounds = !sceClibStrcmp(name, "Sound volumes");
        int cooking = !sceClibStrcmp(name, "Cookbook");
        if (i == selected) panelFocus(w, y, 17);
        if (journal) {
            bookMark(12, y + 3);
            if (i == selected) hint = "Follow the survival route and side projects.";
        } else if (recipes) {
            for (int k = 0; k < 9; ++k)
                bookFill(14 + k % 3 * 4, y + 3 + k / 3 * 4, 3, 3, k == 4 ? WB_GOLD : WB_TEAL);
            if (i == selected) hint = "Green checks mean ready. Bolts show steps.";
        } else if (extras) {
            // Sun and moon.
            bookFill(15, y + 6, 6, 5, WB_GOLD);
            bookFill(17, y + 3, 2, 2, WB_AMBER);
            bookFill(17, y + 12, 2, 2, WB_AMBER);
            bookFill(12, y + 8, 2, 1, WB_AMBER);
            bookFill(22, y + 8, 2, 1, WB_AMBER);
            bookFill(26, y + 5, 2, 7, WB_ICE);
            bookFill(28, y + 10, 3, 2, WB_ICE);
            if (i == selected) hint = "Time, sprint, jumping, trees and notices.";
        } else if (sounds) {
            for (int k = 0; k < 4; ++k) bookFill(13 + k * 5, y + 11 - k * 3, 3, 4 + k * 3, k == 3 ? WB_GOLD : WB_TEAL);
            if (i == selected) hint = "Villagers, monsters, machines and more.";
        } else if (cooking) {
            panelPicture(14, y, 1236u << 5, 0);
            if (i == selected) hint = "Every dish, its parts and what you lack.";
        } else {
            for (int k = 0; k < 4; ++k)
                bookFill(15 + k % 2 * 7, y + 3 + k / 2 * 6, 5, 5, k ? WB_ICE : WB_TEAL);
        }
        bookText(37, y + 3, i == selected ? WB_GOLD : WB_WHITE, name);
        if (recipes) {
            bookText(w - 74, y + 3, WB_MIST, "Select +");
            bookSymbol(w - 25, y + 4, WB_TEAL, BG_TRIANGLE);
        } else {
            const char *key = journal ? "Select + R" : extras ? "Gameplay" : sounds ? "9 bars" : cooking ? "In a world" : "All mods";
            bookText(w - 14 - bookWidth(key), y + 3, WB_MIST, key);
        }
    }
    if (view->book && view->book->count > 0 && !sceClibStrcmp(tab->entries[selected].name, "Workshop Journal")) {
        WorkshopMarks marks = workshopRead(view->book);
        const WorkshopQuest *q = &view->book->quests[bookNext(view->book, marks, -1)];
        char next[80];
        if (!bookDone(q, marks)) {
            sceClibSnprintf(next, sizeof next, "Next   %s", q->title);
            panelHint(w, 46 + tab->entry_count * 18, WB_ICE, next);
        } else panelHint(w, 46 + tab->entry_count * 18, WB_GREEN, "All goals and projects complete!");
    } else panelHint(w, 46 + tab->entry_count * 18, WB_ICE, hint);
}

static void panelControls(const PanelView *view, int w)
{
    panelFocus(w, 43, 17);
    bookText(13, 46, WB_GOLD, "Rainbow HUD text");
    bookText(w - 33, 46, view->rainbow ? WB_GREEN : WB_MIST, view->rainbow ? "ON" : "OFF");
    bookText(13, 66, WB_ICE, "Select + L");
    bookText(97, 66, WB_MIST, "Show or hide ZeroM");
    bookText(13, 80, WB_ICE, "L / R");
    bookText(97, 80, WB_MIST, "Switch tabs");
    if (view->book) {
        bookText(13, 94, WB_ICE, "Select + R");
        bookText(97, 94, WB_MIST, "Open the Workshop Journal");
        bookText(13, 108, WB_ICE, "Select +");
        bookSymbol(63, 109, WB_TEAL, BG_TRIANGLE);
        bookText(97, 108, WB_MIST, "Browse Quick Craft");
        bookSymbol(13, 123, WB_LILAC, BG_SQUARE);
        bookText(97, 122, WB_MIST, "Choose crafting in play");
        bookText(13, 136, WB_ICE, "Select + Down");
        bookText(97, 136, WB_MIST, "Mark where monsters can spawn");
    }
}

// Preserve the text-only Extras entries for the old loader and dev console.
static const char *const extrasHints[] = {
    "Keep playing offline at the sign-in notice.",
    "Skip the autosave explanation on startup.",
    "Move the sun to noon in this world.",
    "Set midnight and turn off Always Day.",
    "Push forward fully to run. Ease off to walk.",
    "Hop up ledges one block high as you walk.",
    "Chop the base with an axe. Sneak for one log.",
    "Keep gear and XP when you die.",
    "Hold the sun at noon in the Overworld.",
    "Press R in your bag or a chest to sort it.",
    "Hold D-pad Down while mining ore for the vein.",
    "Pull in dropped items within 5 blocks.",
    "Show hunger and saturation for your food.",
    "Shows the land around you at the top right.",
    "Leave out buried land for a higher frame rate.",
    "A MekaSuit helmet with power sees in the dark.",
    "Powered legs and boots run and step up faster.",
    "Press L on a ripe crop. One seed goes back in.",
    "The next stack from your bag fills your hand.",
    "Place, time and biome under the minimap.",
    "Dark spots glow red. Select + Down flips this.",
    "Some nights you wake up in another place.",
    "L with a pickaxe puts up a torch from your bag.",
    "Hold D-pad left or right, aim with the stick.",
    "L tops up an open chest. In your bag: storage.",
    "Select + Up eats the best food you carry.",
    "Turns slower with a drawn bow or a mob in view.",
    "Tells you before a good tool or armour breaks.",
    "One bar each for villagers, monsters and more."
};

#include "panel_pages.inc"
static int panelExtrasSwitch(const char *name, int top, int w, int color)
{
    char label[64];
    int on = panelSwitch(name, label);
    if (on < 0) return 0;
    panelText(23, top + 1, w - 73, color, label);
    panelPill(w - 12, top + 1, on);
    return 1;
}

static void panelList(const PanelView *view, const Tab *tab, int y, int w, int rows, int selected, int extras, int tall)
{
    int high = tall ? 20 : 14;
    int total = tab->entry_count;
    if (!total || !tab->entries) {
        bookText(13, y + 3, WB_MIST, view->kind == PANEL_MODS ? "No mods loaded" : "No entries");
        return;
    }
    int fixed = total - actionCount(tab);
    if (fixed >= rows) fixed = 0;
    int scrolling = rows - fixed;
    int start = selected - scrolling / 2;
    if (start > total - rows) start = total - rows;
    if (start < 0) start = 0;
    if (total > rows) {
        int span = (scrolling * scrolling * high) / (total - fixed);
        if (span < 4) span = 4;
        int top = y + start * (scrolling * high - span) / (total - rows);
        bookFill(w - 4, y, 2, scrolling * high, WB_LIP);
        bookFill(w - 4, top, 2, span, WB_TEAL);
    }
    for (int j = 0; j < rows; ++j) {
        int i = j < scrolling ? start + j : total - rows + j;
        const Entry *e = &tab->entries[i];
        int top = y + j * high;
        if (i == selected && e->func) panelFocus(w, top, high - 1);
        const char *name = e->name ? e->name : "";
        int color = !e->func ? WB_DIM : i == selected ? WB_GOLD : WB_WHITE;
        if (tall) {
            const char *second = panelSecond(name);
            panelRich(12, top + 1, color, color, name, 1);
            if (second) panelRich(w - 10 - panelRich(0, 0, 0, 0, second, 0), top + 1, WB_ICE, WB_ICE, second, 1);
            continue;
        }
        if (e->func) bookGlyph(12, top + 1, i == selected ? WB_GOLD : WB_STEEL, '>');
        const char *badge = NULL;
        // A tab splits the label from a detail on the right.
        char label[64];
        int split = 0;
        while (split < (int)sizeof label && name[split] && name[split] != '\t') ++split;
        if (split < (int)sizeof label && name[split]) {
            sceClibMemcpy(label, name, split);
            label[split] = 0;
            badge = name + split + 1;
            name = label;
        }
        if (extras && panelExtrasSwitch(name, top, w, color)) continue;
        if (view->kind == PANEL_MODS && !sceClibStrcmp(name, "Extras")) badge = "Gameplay";
        if (view->kind == PANEL_MODS && view->book && !sceClibStrcmp(name, "Mekanism")) badge = "Journal";
        int right = w - 12;
        if (badge) {
            right -= bookWidth(badge);
            bookText(right, top + 1, WB_ICE, badge);
            right -= 6;
        }
        panelText(23, top + 1, right - 23, color, name);
    }
}

// Everything a mod's page shows, as one number. The same number means the finished page can be sent to the
// screen again: working it out anew for every frame cost 7 to 10 frames a second. 0 = always draw.
static uint32_t panelMix(uint32_t key, uint32_t value) { return (key ^ value) * 16777619u; }
static uint32_t panelMixText(uint32_t key, const char *s)
{
    for (int i = 0; s && i < MAX_NAME_LENGTH && s[i]; ++i) key = panelMix(key, (uint8_t)s[i]);
    return panelMix(key, s ? 256 : 257);
}
static uint32_t panelKey(const PanelView *view, const Tab *tab, int selected, int w, int h)
{
    if (view->kind != PANEL_MOD && view->kind != PANEL_PIPES && view->kind != PANEL_BOARD && view->kind != PANEL_RADAR && view->kind != PANEL_LEVELS && view->kind != PANEL_WORK && view->kind != PANEL_TANK) return 0;
    uint32_t key = panelMix(2166136261u, (uint32_t)view->kind | (uint32_t)view->circle << 4 | (uint32_t)view->direct << 5);
    key = panelMix(panelMix(panelMix(key, (uint32_t)w << 16 | (uint32_t)h), (uint32_t)selected), workshopAtlasRevision());
    key = panelMix(panelMix(key, (uint32_t)view->version), (uint32_t)view->mods);
    if (view->kind == PANEL_PIPES) key = panelMix(key, view->beat);              // its dots move
    key = panelMixText(key, view->title);
    for (int i = 0; i < view->menu->tab_count; ++i) key = panelMixText(key, view->menu->tabs[i].name);
    key = panelMix(panelMix(key, (uint32_t)view->menu->current_shown_tab), (uint32_t)tab->entry_count);
    for (int i = 0; tab->entries && i < tab->entry_count && i < MAX_ENTRIES_PER_TAB; ++i)
        key = panelMix(panelMixText(key, tab->entries[i].name), tab->entries[i].func != NULL);
    return key ? key : 1;
}
static int panelRender(const PanelView *view, uint32_t *base, int pitch, int width, int height)
{
    const Menu *active = view->menu;
    if (!base || pitch < width || !active || !active->tabs || active->current_shown_tab < 0 ||
        active->current_shown_tab >= active->tab_count) return 0;
    const Tab *tab = &active->tabs[active->current_shown_tab];
    int actions = actionCount(tab), selected = tab->current_selected_entry;
    if (selected < 0 || selected >= actions) selected = 0;
    int extras = view->kind == PANEL_MOD && tab->name && !sceClibStrcmp(tab->name, "Extras") &&
                 actions == tab->entry_count && actions >= 4 &&
                 actions <= (int)(sizeof extrasHints / sizeof extrasHints[0]);
    // The single-tab Extras menu shows nine rows and scrolls to the rest.
    PanelView own = *view;
    int alone = view->kind == PANEL_MOD && active->tab_count == 1;
    if (alone && boardPage(tab)) own.kind = PANEL_BOARD;
    else if (alone && radarPage(tab)) own.kind = PANEL_RADAR;
    else if (alone && levelsPage(tab)) own.kind = PANEL_LEVELS;
    else if (alone && workPage(tab)) own.kind = PANEL_WORK;
    else if (alone && tankPage(tab)) own.kind = PANEL_TANK;
    else if (view->kind == PANEL_PIPES && !planPage(tab)) own.kind = PANEL_MOD;      // rows of an older Pipez
    view = &own;
    int tall = (view->kind == PANEL_MOD || view->kind == PANEL_RADAR) && !extras && active->tab_count == 1 && panelPictured(tab);
    int limit = tall ? 7 : extras && active->tab_count == 1 ? 9 : 8;
    int rows = tab->entry_count < 1 ? 1 : tab->entry_count > limit ? limit : tab->entry_count;
    int body = active->tab_count > 1 ? 43 : 25;
    int bottom = body + rows * (tall ? 20 : 14) + 3;
    if (extras) bottom += 17;
    int w = 282;
    if (view->kind == PANEL_HOME) bottom = 63 + tab->entry_count * 18;
    else if (view->kind == PANEL_CONTROLS) bottom = view->book ? 152 : 95;
    else if (view->kind == PANEL_PIPES) {
        w = 324;
        bottom = 141;
    } else if (view->kind == PANEL_BOARD) {
        w = 336;
        bottom = BOARD_BAND + 30;
    }
    else if (view->kind == PANEL_WORK) bottom = WORK_BOTTOM;
    else if (view->kind == PANEL_TANK) bottom = TANK_BOTTOM;
    else if (view->kind == PANEL_LEVELS) bottom = LEVEL_TOP + LEVEL_ROWS * LEVEL_STEP + 2;
    else if (view->kind == PANEL_RADAR) {
        w = 336;
        if (bottom < 141) bottom = 141;
    } else if (view->kind != PANEL_MODS) {
        for (int i = 0; tab->entries && i < tab->entry_count && i < MAX_ENTRIES_PER_TAB; ++i)
            if (tall ? panelRichWidth(tab->entries[i].name) > 260 : panelWidth(tab->entries[i].name) > 246) { w = 336; break; }
    }
    int h = (bottom + 21) / 3 * 3;
    int large = width >= 960 && height >= 544;
    int scaleW = large ? 8 * w / 3 : 2 * w;
    int scaleH = large ? 8 * h / 3 : 2 * h;
    if (w > WB_W || h > WB_H || width < scaleW || height < scaleH) return 0;
    int margin = large ? 16 : 12;
    int x = width >= scaleW + margin ? margin : 0;
    int y = height >= scaleH + margin ? margin : 0;
    uint32_t key = panelKey(view, tab, selected, w, h);
    if (key && key == bookPanelKey) {
        bookBlit(base + pitch * y + x, pitch, w, h, large);
        return 1;
    }
    bookCache = NULL;
    bookNoticeCache = NULL;
    bookHudValue = -1;
    bookResetColors();  // every page: Home can be the first thing drawn after a start
    bookFill(0, 0, w, h, WB_NAVY);
    panelHeader(view, w, view->kind == PANEL_BOARD ? boardOn(tab) : selected, actions);
    if (active->tab_count > 1) panelTabs(active, w);
    const char *action = NULL;
    if (view->kind == PANEL_HOME) {
        panelHome(view, tab, selected, w);
        action = "Open";
    } else if (view->kind == PANEL_CONTROLS) {
        panelControls(view, w);
        action = "Toggle";
    } else if (view->kind == PANEL_PIPES) {
        if (panelPlan(tab, selected, w, view->beat)) action = "Switch";
    } else if (view->kind == PANEL_BOARD) {
        panelBoard(tab, selected, w);
        action = selected == 2 || selected == 3 ? "Set" : selected == BOARD_COUNT - 1 ? "Open" : "Switch";
    } else if (view->kind == PANEL_LEVELS) {
        action = panelLevels(tab, selected, w) ? "Mute" : "Unmute";
    } else if (view->kind == PANEL_WORK) {
        action = panelWork(tab, selected, w);
    } else if (view->kind == PANEL_TANK) {
        action = panelTank(tab, selected, w);
    } else {
        if (view->kind == PANEL_RADAR) panelRadar(tab, selected, bottom);
        panelList(view, tab, body, view->kind == PANEL_RADAR ? RADAR_LIST : w, rows, selected, extras, tall);
        if (extras) {
            panelHint(w, bottom - 17, WB_ICE, extrasHints[selected]);
            action = selected == 2 || selected == 3 ? "Set" : "Toggle";
        } else if (actions && tab->entries[selected].func)
            action = view->kind == PANEL_MODS ? "Open" : view->kind == PANEL_LEGACY ? "Hint" : "Select";
    }
    panelFooter(view, w, h - 19, action);
    bookFrame(0, 0, w, h, WB_LINE);
    bookFill(2, 0, w - 4, 1, WB_TEAL);
    if (key) bookIndexRows();
    bookPanelKey = key;
    bookBlit(base + pitch * y + x, pitch, w, h, large);
    return 1;
}
