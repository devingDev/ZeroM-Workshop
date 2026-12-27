// How the D-pad moves on the pages that are not lists: the board of Extras and the plan around a pipe.
#pragma once
enum { BOARD_LINES = 3, BOARD_ROW = 10, BOARD_COUNT = 29 };
// Rows of the Extras menu by place, in seven groups. The order of the menu itself stays, tools and tests use it.
static const signed char boardCells[BOARD_LINES][BOARD_ROW] = {
    {2, 3, 8, 21,   4, 5, 16,   7, 9, 24},              // time, moving, bag
    {6, 10, 17, 11,   22, 23, 25, 18, 27, 26},          // gathering, in the hand
    {13, 19, 20, 14, 12, 15,   28, 0, 1, -1},           // map and view, sound and notices
};
typedef struct BoardGroup { const char *name; signed char line, cell; } BoardGroup;
static const BoardGroup boardGroups[] = {
    {"Time", 0, 0}, {"Moving", 0, 4}, {"Bag", 0, 7}, {"Gathering", 1, 0}, {"In your hand", 1, 4}, {"Map and view", 2, 0}, {"Sound, notices", 2, 6}
};
enum { BOARD_GROUPS = sizeof boardGroups / sizeof boardGroups[0] };
static int boardPage(const Tab *tab)
{
    return tab->entries && tab->entry_count == BOARD_COUNT && tab->name && !sceClibStrcmp(tab->name, "Extras");
}
static int boardStep(int selected, int dx, int dy)
{
    int line = 0, cell = 0;
    for (int i = 0; i < BOARD_LINES * BOARD_ROW; ++i)
        if (boardCells[i / BOARD_ROW][i % BOARD_ROW] == selected) { line = i / BOARD_ROW; cell = i % BOARD_ROW; }
    if (dy) {
        if (line + dy < 0 || line + dy >= BOARD_LINES) return selected;
        line += dy;
        if (boardCells[line][cell] < 0) --cell;
    } else do {
        cell += dx;
        if (cell < 0 || cell >= BOARD_ROW) return selected;
    } while (boardCells[line][cell] < 0);
    return boardCells[line][cell];
}

// Volume bars: the rows, then one entry a row that turns it down, then one that turns it up.
enum { LEVEL_ROWS = 9 };
static int levelsPage(const Tab *tab)
{
    return tab->entries && tab->entry_count == 3 * LEVEL_ROWS && tab->name && !sceClibStrcmp(tab->name, "Sound volumes");
}

// Where a neighbour of the pipe stands on the plan. The first word of its row says it, seen from the player.
typedef struct PlanSpot { const char *word; signed char x, y; } PlanSpot;
static const PlanSpot planSpots[6] = {{"Front", 0, -1}, {"Behind", 0, 1}, {"Left", -1, 0}, {"Right", 1, 0}, {"Above", 1, -1}, {"Below", -1, 1}};
static const PlanSpot *planSpot(const char *row)
{
    for (int i = 0; row && i < 6; ++i) {
        const char *a = planSpots[i].word, *b = row;
        while (*a && *a == *b) ++a, ++b;
        if (!*a && *b == '\t') return &planSpots[i];
    }
    return NULL;
}
static int planPage(const Tab *tab)
{
    if (!tab->entries || tab->entry_count != 8 || !tab->name || sceClibStrcmp(tab->name, "Item connections")) return 0;
    for (int i = 0; i < 6; ++i) if (!planSpot(tab->entries[i].name)) return 0;
    return 1;
}
static int planStep(const Tab *tab, int selected, int dx, int dy)
{
    const PlanSpot *from = planSpot(tab->entries[selected].name);
    int best = selected, least = 99;
    for (int i = 0; from && i < 6; ++i) {
        const PlanSpot *to = planSpot(tab->entries[i].name);
        int ahead = (to->x - from->x) * dx + (to->y - from->y) * dy;
        int aside = (to->x - from->x) * dy + (to->y - from->y) * dx;
        int cost = ahead + 3 * (aside < 0 ? -aside : aside);
        if (ahead > 0 && cost < least) { best = i; least = cost; }
    }
    return best;
}
// A station at work: the output slot, two buttons, then two rows of data (common/include/page_pictures.h).
static int workPage(const Tab *tab)
{
    return tab->entries && tab->entry_count == 5 && tab->entries[3].name && tab->entries[3].name[0] == 4;
}
// The Big Smeltery: the output slot, two buttons, up to five things in the tank, then two rows of data.
enum { TANK_LAYER = 3, TANK_DATA = 8, TANK_COUNT = 10 };
static int tankPage(const Tab *tab)
{
    return tab->entries && tab->entry_count == TANK_COUNT && tab->entries[TANK_DATA].name && tab->entries[TANK_DATA].name[0] == 5;
}
// On the page the tank comes first, the buttons are below it and the slot is on the right.
static int tankStep(int selected, int actions, int dx, int dy)
{
    if (dx) return dx > 0 ? 0 : selected ? selected : actions > TANK_LAYER ? TANK_LAYER : 1;
    if (!selected) return dy > 0 ? 1 : 0;
    if (selected >= TANK_LAYER) return dy < 0 ? selected > TANK_LAYER ? selected - 1 : selected : selected + 1 < actions ? selected + 1 : 1;
    if (selected == 1) return dy > 0 ? 2 : actions > TANK_LAYER ? actions - 1 : 1;
    return dy < 0 ? 1 : 2;
}
static int panelStep(const Tab *tab, int selected, int actions, int dx, int dy)
{
    if (levelsPage(tab)) actions = LEVEL_ROWS;
    if (selected < 0 || selected >= actions) return actions > 0 ? 0 : selected;
    if (boardPage(tab)) return boardStep(selected, dx, dy);
    if (planPage(tab)) return planStep(tab, selected, dx, dy);
    if (tankPage(tab)) return tankStep(selected, actions, dx, dy);
    if (workPage(tab) && dx) return dx > 0 ? 0 : selected ? selected : 1;      // the slot is on the right
    int next = selected + dy;
    return next >= 0 && next < actions ? next : selected;
}
