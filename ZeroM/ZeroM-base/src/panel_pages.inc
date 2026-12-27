// Three pages that show instead of tell: the board of Extras, the plan around a pipe and the Waystone radar.

// ---- Extras: every switch as a picture, lit when it is on ----
static int panelSwitch(const char *name, char label[64])       // 1 on, 0 off, -1 not a switch
{
    int length = 0;
    while (length < 63 && name[length] && name[length] != ':') ++length;
    if (length >= 63 || name[length] != ':') return -1;
    int on = !sceClibStrcmp(name + length, ": ON");
    if (!on && sceClibStrcmp(name + length, ": OFF")) return -1;
    sceClibMemcpy(label, name, length);
    label[length] = 0;
    return on;
}
static void panelPill(int right, int y, int on)
{
    bookFill(right - 30, y, 30, 11, on ? WB_EMERALD : WB_INK);
    bookCenter(right - 15, y, on ? WB_GREEN : WB_MIST, on ? "ON" : "OFF");
}
enum { BOARD_TILE = 24, BOARD_STEP = 28, BOARD_LINE = 38, BOARD_TOP = 25, BOARD_BAND = BOARD_TOP + BOARD_LINES * BOARD_LINE + 1 };
static int boardX(int line, int cell)
{
    int x = 13 + cell * BOARD_STEP;
    for (int i = 0; i < BOARD_GROUPS; ++i) if (boardGroups[i].line == line && boardGroups[i].cell && boardGroups[i].cell <= cell) x += 15;
    return x;
}
static int boardOn(const Tab *tab)
{
    char label[64];
    int n = 0;
    for (int i = 0; i < tab->entry_count; ++i) n += panelSwitch(tab->entries[i].name, label) == 1;
    return n;
}
static void panelBoard(const Tab *tab, int selected, int w)
{
    char label[64];
    for (int i = 0; i < BOARD_GROUPS; ++i)
        bookText(boardX(boardGroups[i].line, boardGroups[i].cell), BOARD_TOP + boardGroups[i].line * BOARD_LINE, WB_MIST, boardGroups[i].name);
    for (int i = 0; i < BOARD_LINES * BOARD_ROW; ++i) {
        int line = i / BOARD_ROW, cell = i % BOARD_ROW, row = boardCells[line][cell];
        int x = boardX(line, cell), y = BOARD_TOP + line * BOARD_LINE + 11;
        if (row < 0) continue;
        int on = panelSwitch(tab->entries[row].name, label);
        bookFill(x, y, BOARD_TILE, BOARD_TILE, on == 1 ? WB_EMERALD : on ? WB_PAPER : WB_INK);
        bookFrame(x, y, BOARD_TILE, BOARD_TILE, on == 1 ? WB_TEAL : on ? WB_STEEL : WB_LINE);
        panelPicture(x + 4, y + 4, (unsigned)(PICTURE_EXTRAS + row) << 5, !on);
        if (row == selected) {
            bookFrame(x - 1, y - 1, BOARD_TILE + 2, BOARD_TILE + 2, WB_GOLD);
            bookFrame(x, y, BOARD_TILE, BOARD_TILE, WB_GOLD);
        }
    }
    const char *name = tab->entries[selected].name;
    int on = panelSwitch(name, label);
    bookFill(1, BOARD_BAND, w - 2, 30, WB_PAPER);
    panelText(10, BOARD_BAND + 3, w - 60, WB_GOLD, on < 0 ? name : label);
    if (on >= 0) panelPill(w - 10, BOARD_BAND + 3, on);
    panelText(10, BOARD_BAND + 16, w - 20, WB_ICE, extrasHints[selected]);
}

// ---- Pipes: what stands around the pipe as the player sees it, and which way the items go ----
enum PipeMode { PORT_NONE, PORT_PULL, PORT_PUSH, PORT_LINK };
enum { PLAN_X = 92, PLAN_Y = 82, PLAN_STEP = 40, PLAN_TILE = 24, PLAN_SIDE = 190 };
static const uint8_t portInk[] = {WB_DIM, WB_GOLD, WB_TEAL, WB_LILAC};

static int planMode(const char *row)
{
    const char *mode = panelSecond(row);
    static const char *const names[] = {"", "PULL\t", "PUSH\t", "LINK\t"};
    for (int k = PORT_PULL; mode && k <= PORT_LINK; ++k) if (!sceClibStrncmp(mode, names[k], 5)) return k;
    return PORT_NONE;
}
// The neighbour: its picture mark, if any, and its name.
static const char *planName(const char *row, const char **picture)
{
    const char *s = panelSecond(panelSecond(row));
    *picture = NULL;
    if (!s) return "";
    if (*s != PAGE_PICTURE || !s[1] || !s[2] || !s[3]) return s;
    *picture = s;
    return s + 4;
}
static void planTile(int cx, int cy, const char *picture, int dim, int color)
{
    int x = cx - PLAN_TILE / 2, y = cy - PLAN_TILE / 2;
    bookFill(x, y, PLAN_TILE, PLAN_TILE, WB_INK);
    bookFrame(x, y, PLAN_TILE, PLAN_TILE, color);
    if (picture) panelPicture(x + 4, y + 4, pagePictureCode(picture), dim);
}
// Dots run along the line the way the items go.
static void planFlow(int sx, int sy, int mode, unsigned beat)
{
    const int from = PLAN_TILE / 2, to = PLAN_STEP - PLAN_TILE / 2 - 1, color = portInk[mode], phase = (int)(beat % 6);
    for (int k = from; k <= to; ++k) {
        if (mode == PORT_NONE) { if (k % 4 == 0) bookPixels[PLAN_Y + sy * k][PLAN_X + sx * k] = WB_LINE; continue; }
        int step = mode == PORT_PULL ? (k + phase) % 6 : (k + 6 - phase) % 6;
        int lit = mode == PORT_LINK || step < 2;
        bookFill(PLAN_X + sx * k - (lit ? 1 : 0), PLAN_Y + sy * k - (lit ? 1 : 0), lit ? 2 : 1, lit ? 2 : 1, lit ? color : WB_STEEL);
    }
    if (mode != PORT_PULL && mode != PORT_PUSH) return;
    int tip = mode == PORT_PULL ? from : to, ux = mode == PORT_PULL ? -sx : sx, uy = mode == PORT_PULL ? -sy : sy;
    for (int a = 0; a < 6; ++a) for (int b = 0; b < 6; ++b) {
        int x = PLAN_X + sx * tip, y = PLAN_Y + sy * tip;
        if (sx && sy) { if (a + b > 5) continue; x -= ux * a; y -= uy * b; }          // a corner
        else {
            if (b > a || a > 4) continue;
            x -= ux * a; y -= uy * a;
            bookPixels[y + (ux ? b : 0)][x + (uy ? b : 0)] = (uint8_t)color;
            bookPixels[y - (ux ? b : 0)][x - (uy ? b : 0)] = (uint8_t)color;
            continue;
        }
        bookPixels[y][x] = (uint8_t)color;
    }
}
static int panelPlan(const Tab *tab, int selected, int w, unsigned beat)
{
    static const char *const says[] = {"Nothing to move here.", "Takes items out of it.", "Puts items into it.", "Pipes share their items."};
    static const char *const compass[] = {"Down", "Up", "North", "South", "West", "East"};
    static const char *const label[] = {"-", "PULL", "PUSH", "LINK"};
    const char *pipe = tab->entries[6].name && tab->entries[6].name[0] == PAGE_PICTURE ? tab->entries[6].name : NULL;
    for (int i = 0; i < 6; ++i) {
        const PlanSpot *at = planSpot(tab->entries[i].name);
        const char *picture;
        int mode = planMode(tab->entries[i].name), cx = PLAN_X + at->x * PLAN_STEP, cy = PLAN_Y + at->y * PLAN_STEP;
        planName(tab->entries[i].name, &picture);
        planFlow(at->x, at->y, mode, beat);
        planTile(cx, cy, picture, mode == PORT_NONE, i == selected ? WB_GOLD : mode ? portInk[mode] : WB_LINE);
        if (i == selected) bookFrame(cx - 13, cy - 13, 26, 26, WB_GOLD);
        int wide = bookWidth(at->word);
        int tx = !at->y ? cx - wide / 2 : at->x > 0 || (!at->x && at->y > 0) ? cx + 16 : cx - 16 - wide;
        bookText(tx, at->y ? cy - 5 : cy - 24, i == selected ? WB_GOLD : WB_DIM, at->word);
    }
    planTile(PLAN_X, PLAN_Y, pipe, 0, WB_ICE);

    // The chosen side, large.
    const char *row = tab->entries[selected].name, *picture, *name = planName(row, &picture);
    int mode = planMode(row), x = PLAN_SIDE, wide = w - PLAN_SIDE - 8;
    bookFill(x - 8, 22, w - x + 7, 119, WB_PAPER);
    bookFill(x - 8, 22, 1, 119, WB_LINE);
    panelText(x, 27, wide, WB_WHITE, name);
    int left = mode == PORT_PULL || mode == PORT_NONE;
    const char *first = left ? picture : pipe, *second = left ? pipe : picture;
    if (mode != PORT_NONE) {
        if (first) stepPicture(x, 44, pagePictureCode(first), 2);
        if (second) stepPicture(x + 58, 44, pagePictureCode(second), 2);
        for (int k = 0; k < 16; ++k) {
            int lit = mode == PORT_LINK || (k + 12 - (int)(beat % 6)) % 6 < 2;
            bookFill(x + 36 + k, 59, 1, 2, lit ? portInk[mode] : WB_STEEL);
        }
        if (mode != PORT_LINK) for (int k = 0; k < 6; ++k) bookFill(x + 53 - k, 60 - k, 1, 2 * k + 1, portInk[mode]);
    } else if (picture) stepPicture(x, 44, pagePictureCode(picture), 2);
    bookText(x, 86, portInk[mode], label[mode]);
    const char *side = compass[selected];
    bookText(w - 10 - bookWidth(side), 86, WB_DIM, side);
    const char *status = tab->entries[7].name;
    if (status && *status) bookParagraph(x, 101, wide, 3, WB_ROSE, status);
    else bookParagraph(x, 101, wide, 3, WB_MIST, says[mode]);
    return mode == PORT_PULL || mode == PORT_PUSH;
}

// ---- Waystones: north is up, the near ones are pushed outwards so that all of them can be told apart ----
enum { RADAR_X = 277, RADAR_Y = 84, RADAR_R = 50, RADAR_LIST = 218 };
static int radarPage(const Tab *tab)
{
    return tab->entries && tab->name && !sceClibStrncmp(tab->name, "Waystone   /", 12) && panelPictured(tab);
}
static unsigned radarRoot(uint64_t n)
{
    uint64_t root = 0;
    for (uint64_t bit = 1ull << 62; bit; bit >>= 2) {
        if (n >= root + bit) { n -= root + bit; root = (root >> 1) + bit; }
        else root >>= 1;
    }
    return (unsigned)root;
}
static const char *radarNumber(const char *s, int *out)
{
    int minus = *s == '-', n = 0;
    if (minus) ++s;
    for (; *s >= '0' && *s <= '9' && n < 100000000; ++s) n = 10 * n + *s - '0';
    *out = minus ? -n : n;
    return *s == ' ' ? s + 1 : s;
}
static int radarOffset(const Entry *e, int *dx, int *dz, unsigned *far)      // the third part of a row: blocks east, blocks south
{
    const char *s = panelSecond(e->name);
    s = s ? panelSecond(s) : NULL;
    if (!s) return 0;
    radarNumber(radarNumber(s, dx), dz);
    *far = radarRoot((uint64_t)((int64_t)*dx * *dx) + (uint64_t)((int64_t)*dz * *dz));
    return 1;
}
static void radarRing(int r, int color)
{
    for (int x = 0, y = r; x <= y; ++x) {
        while (y * y + x * x > r * r + r) --y;
        for (int k = 0; k < 8; ++k) {
            int a = k & 4 ? y : x, b = k & 4 ? x : y;
            bookPixels[RADAR_Y + (k & 1 ? b : -b)][RADAR_X + (k & 2 ? a : -a)] = (uint8_t)color;
        }
    }
}
static void panelRadar(const Tab *tab, int selected, int bottom)
{
    bookFill(RADAR_LIST + 2, 22, 115, bottom - 22, WB_INK);
    bookFill(RADAR_X - RADAR_R, RADAR_Y, 2 * RADAR_R + 1, 1, WB_GRID);
    bookFill(RADAR_X, RADAR_Y - RADAR_R, 1, 2 * RADAR_R + 1, WB_GRID);
    radarRing(RADAR_R / 3, WB_GRID);
    radarRing(2 * RADAR_R / 3, WB_GRID);
    radarRing(RADAR_R, WB_LINE);
    bookFill(RADAR_X - 5, RADAR_Y - RADAR_R - 6, 11, 11, WB_INK);
    bookGlyph(RADAR_X - 2, RADAR_Y - RADAR_R - 6, WB_ROSE, 'N');
    int dx, dz, chosen = 0;
    unsigned far, most = 1;
    for (int i = 0; i < tab->entry_count; ++i) if (radarOffset(&tab->entries[i], &dx, &dz, &far) && far > most) most = far;
    for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < tab->entry_count; ++i) {
        if ((i == selected) != pass || !radarOffset(&tab->entries[i], &dx, &dz, &far)) continue;
        int r = far ? 20 + (int)((RADAR_R - 30) * radarRoot((uint64_t)far * 65536 / most) / 256) : 0;
        int x = RADAR_X + (far ? (int)((int64_t)dx * r / (int64_t)far) : 0), y = RADAR_Y + (far ? (int)((int64_t)dz * r / (int64_t)far) : 0);
        if (!pass) { bookFill(x - 1, y - 1, 3, 3, WB_ICE); continue; }
        chosen = 1;
        for (int k = 3; k < r; k += 2)
            bookPixels[RADAR_Y + (int)((int64_t)dz * k / (int64_t)far)][RADAR_X + (int)((int64_t)dx * k / (int64_t)far)] = WB_GOLD;
        const char *name = tab->entries[i].name;
        bookFill(x - 10, y - 10, 20, 20, WB_NAVY);
        bookFrame(x - 10, y - 10, 20, 20, WB_GOLD);
        if (name[0] == PAGE_PICTURE) panelPicture(x - 8, y - 8, pagePictureCode(name), 0);
    }
    const char *place = panelSecond(tab->entries[selected].name);
    if (!chosen && place && tab->entries[selected].func && (*place == 'N' || *place == 'T' || *place == 'O'))
        panelPicture(RADAR_X - 8, RADAR_Y - 8, (unsigned)(PICTURE_PLACES + 7) << 5, 0);      // a portal: not in this dimension
    else for (int k = 0; k < 4; ++k) bookFill(RADAR_X - k, RADAR_Y - 3 + k, 2 * k + 1, 7 - 2 * k, WB_TEAL);
}

// ---- A station at work: what goes in, a bar with the time left, and the slot with what is ready ----
enum { WORK_TOP = 25, WORK_SLOTS = 47, WORK_SLOT = 22, WORK_BAR_X = 135, WORK_BAR = 76, WORK_OUT_X = 228, WORK_OUT = 40, WORK_BUTTONS = 88, WORK_BOTTOM = 119 };
static const char *workCount(const char *s, int *digits)
{
    for (*digits = 0; s[*digits] >= '0' && s[*digits] <= '9';) ++*digits;
    return s + *digits;
}
static int panelOutput(const char *out, int y, int chosen)                // the slot with what is ready. Is there anything?
{
    int full = out[0] == PAGE_PICTURE, digits;
    bookFill(WORK_OUT_X, y, WORK_OUT, WORK_OUT, full ? WB_EMERALD : WB_INK);
    bookFrame(WORK_OUT_X, y, WORK_OUT, WORK_OUT, full ? WB_TEAL : WB_LINE);
    if (full) {
        stepPicture(WORK_OUT_X + 4, y + 4, pagePictureCode(out), 2);
        workCount(out + 4, &digits);
        if (digits) stepCount(WORK_OUT_X + WORK_OUT - 3, y + WORK_OUT - 3, out + 4, digits);
    } else if (out[0] == PAGE_LACKING) panelPicture(WORK_OUT_X + 12, y + 12, pagePictureCode(out), 1);
    if (chosen) {
        bookFrame(WORK_OUT_X - 1, y - 1, WORK_OUT + 2, WORK_OUT + 2, WB_GOLD);
        bookFrame(WORK_OUT_X, y, WORK_OUT, WORK_OUT, WB_GOLD);
    }
    return full;
}
static const char *panelWork(const Tab *tab, int selected, int w)          // the action of the chosen row
{
    const Entry *e = tab->entries;
    const char *s = e[3].name + 1, *out = e[0].name;
    int digits;
    panelText(12, WORK_TOP, w - 24, WB_WHITE, e[4].name);
    for (int x = 12; *s == PAGE_PICTURE && s[1] && s[2] && s[3] && x + WORK_SLOT < WORK_BAR_X; x += WORK_SLOT + 2) {
        bookFill(x, WORK_SLOTS, WORK_SLOT, WORK_SLOT, WB_INK);
        bookFrame(x, WORK_SLOTS, WORK_SLOT, WORK_SLOT, WB_LINE);
        panelPicture(x + 3, WORK_SLOTS + 3, pagePictureCode(s), 0);
        const char *count = s + 4;
        s = workCount(count, &digits);
        if (digits && !(digits == 1 && *count == '1')) stepCount(x + WORK_SLOT - 1, WORK_SLOTS + WORK_SLOT - 1, count, digits);
    }
    const char *left = panelSecond(e[3].name), *done = panelSecond(left), *part = panelSecond(done);
    int percent = 0, end = WORK_BAR_X + WORK_BAR;
    for (; left && *left >= '0' && *left <= '9'; ++left) percent = percent * 10 + *left - '0';
    if (percent > 100) percent = 100;
    bookFill(WORK_BAR_X, WORK_SLOTS + 6, WORK_BAR, 10, WB_INK);
    bookFrame(WORK_BAR_X, WORK_SLOTS + 6, WORK_BAR, 10, WB_STEEL);
    bookFill(WORK_BAR_X + 2, WORK_SLOTS + 8, (WORK_BAR - 4) * percent / 100, 6, percent == 100 ? WB_GREEN : WB_GOLD);
    for (int k = 0; k < 5; ++k) bookFill(end + 7 - k, WORK_SLOTS + 11 - k, 1, 2 * k + 1, percent ? WB_GOLD : WB_STEEL);
    if (done) panelRich(WORK_BAR_X, WORK_SLOTS + 16, percent == 100 ? WB_GREEN : WB_ICE, WB_ICE, done, 1);
    if (part) panelRich(end - panelRich(0, 0, 0, 0, part, 0), WORK_SLOTS + 16, WB_MIST, WB_MIST, part, 1);

    int full = panelOutput(out, WORK_SLOTS - 9, selected == 0);
    for (int i = 1; i < 3; ++i) {
        int top = WORK_BUTTONS + (i - 1) * 15;
        if (i == selected) panelFocus(w, top, 14);
        bookGlyph(12, top + 1, i == selected ? WB_GOLD : WB_STEEL, '>');
        panelText(23, top + 1, w - 40, i == selected ? WB_GOLD : WB_WHITE, e[i].name);
    }
    return selected ? "Select" : full ? "Take" : NULL;
}

// ---- The Big Smeltery: the tank with its layers, their names, the slot, two buttons and a line that says what is missing ----
enum { TANK_X = 12, TANK_TOP = 27, TANK_W = 42, TANK_UNIT = 3, TANK_NAMES = 62, TANK_ROW = 19, TANK_LINE = 156, TANK_BOTTOM = 173 };
static int tankNumber(const char **s, int base, int digits)
{
    int n = 0;
    for (; digits-- > 0; ++*s) {
        int c = **s, v = c >= '0' && c <= '9' ? c - '0' : base == 16 && c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (v < 0) break;
        n = n * base + v;
    }
    return n;
}
static const char *panelTank(const Tab *tab, int selected, int w)
{
    const Entry *e = tab->entries;
    const char *s = e[TANK_DATA].name + 1, *left, *action = "Select";
    int total = tankNumber(&s, 10, 3), room = (++s, tankNumber(&s, 10, 3)), percent = (++s, tankNumber(&s, 10, 3)), tall;
    left = *s ? s + 1 : s;
    s = panelSecond(left);
    if (room < 1 || room > 32) room = 32;
    tall = room * TANK_UNIT;
    bookFill(TANK_X, TANK_TOP, TANK_W, tall + 2, WB_INK);
    for (int i = 0, y = TANK_TOP + 1 + tall; s && *s && i < TANK_DATA - TANK_LAYER; ++i) {
        int units = tankNumber(&s, 10, 2), color = tankNumber(&s, 16, 6), h = units * TANK_UNIT, metal = *s == 'm';
        if (*s) ++s;
        if (y - h <= TANK_TOP) h = y - TANK_TOP - 1;
        y -= h;
        uint32_t ink = 0xff000000u | (uint32_t)(color & 255) << 16 | (uint32_t)(color & 0xff00) | (uint32_t)(color >> 16);
        uint32_t shine = 0xff000000u | (((ink & 0xfefefe) >> 1) + 0x7f7f7f);
        bookFill(TANK_X + 1, y, TANK_W - 2, h, bookInk(ink));
        bookFill(TANK_X + 1, y, TANK_W - 2, 1, bookInk(shine));
        int row = TANK_LAYER + i, top = TANK_TOP + i * TANK_ROW, on = row == selected;
        if (!e[row].name || !e[row].name[0]) continue;
        if (on) {
            bookFill(TANK_NAMES - 3, top - 1, WORK_OUT_X - TANK_NAMES - 8, TANK_ROW - 1, WB_PAPER);
            bookFrame(TANK_NAMES - 3, top - 1, WORK_OUT_X - TANK_NAMES - 8, TANK_ROW - 1, WB_GOLD);
            action = metal ? "Cast" : "Take out";
        }
        bookFill(TANK_NAMES, top + 1, 4, 14, bookInk(ink));
        panelRich(TANK_NAMES + 7, top, on ? WB_GOLD : WB_WHITE, on ? WB_GOLD : WB_WHITE, e[row].name, 1);
        const char *many = panelSecond(e[row].name);
        if (many) panelRich(WORK_OUT_X - 17 - panelRich(0, 0, 0, 0, many, 0), top, WB_ICE, WB_ICE, many, 1);
    }
    for (int k = 8; k < room; k += 8) bookFill(TANK_X + TANK_W - 8, TANK_TOP + 1 + tall - k * TANK_UNIT, 7, 1, WB_LINE);
    bookFrame(TANK_X, TANK_TOP, TANK_W, tall + 2, WB_STEEL);
    char count[12];
    sceClibSnprintf(count, sizeof count, "%d / %d", total, room);
    bookCenter(TANK_X + TANK_W / 2, TANK_TOP + tall + 6, total >= room ? WB_GOLD : WB_MIST, count);

    int full = panelOutput(e[0].name, TANK_TOP, selected == 0);
    if (!selected) action = full ? "Take" : NULL;
    bookFill(WORK_OUT_X, TANK_TOP + 46, WORK_OUT, 8, WB_INK);
    bookFrame(WORK_OUT_X, TANK_TOP + 46, WORK_OUT, 8, WB_STEEL);
    if (percent > 100) percent = 100;
    bookFill(WORK_OUT_X + 2, TANK_TOP + 48, (WORK_OUT - 4) * percent / 100, 4, percent == 100 ? WB_GREEN : WB_GOLD);
    panelRich(WORK_OUT_X + (WORK_OUT - panelRich(0, 0, 0, 0, left, 0)) / 2, TANK_TOP + 57, WB_ICE, WB_ICE, left, 1);
    for (int i = 1; i < TANK_LAYER; ++i) {
        int top = TANK_TOP + tall + 3 + (i - 1) * 13;
        if (i == selected) {
            bookFill(TANK_NAMES - 3, top - 1, w - TANK_NAMES - 9, 13, WB_PAPER);
            bookFrame(TANK_NAMES - 3, top - 1, w - TANK_NAMES - 9, 13, WB_GOLD);
        }
        bookGlyph(TANK_NAMES, top + 1, i == selected ? WB_GOLD : WB_STEEL, '>');
        panelText(TANK_NAMES + 10, top + 1, w - TANK_NAMES - 30, i == selected ? WB_GOLD : WB_WHITE, e[i].name);
    }
    bookFill(9, TANK_LINE - 2, w - 18, 1, WB_LINE);
    if (e[TANK_DATA + 1].name) panelRich(12, TANK_LINE, WB_ICE, WB_ICE, e[TANK_DATA + 1].name, 1);
    return action;
}

// ---- Volume bars: a picture, a name and ten steps ----
enum { LEVEL_TOP = 23, LEVEL_STEP = 16, LEVEL_X = 112, LEVEL_BLOCK = 13 };
static int panelLevels(const Tab *tab, int selected, int w)       // the chosen bar
{
    int chosen = 0;
    for (int i = 0; i < LEVEL_ROWS; ++i) {
        const char *row = tab->entries[i].name, *number = panelSecond(row);
        int bar = 0, y = LEVEL_TOP + i * LEVEL_STEP, on = i == selected;
        for (const char *s = number; s && *s >= '0' && *s <= '9'; ++s) bar = bar * 10 + *s - '0';
        if (bar > 10) bar = 10;
        if (on) { chosen = bar; panelFocus(w, y, LEVEL_STEP); }
        if (row && *row && row[1] && row[2] && row[3]) {
            panelPicture(12, y, pagePictureCode(row), bar == 0);
            panelRich(34, y, bar ? on ? WB_GOLD : WB_WHITE : WB_DIM, WB_WHITE, row + 4, 1);
        }
        for (int k = 0; k < 10; ++k)
            bookFill(LEVEL_X + k * LEVEL_BLOCK, y + 4, LEVEL_BLOCK - 2, 8, k >= bar ? WB_LINE : on ? WB_GOLD : WB_TEAL);
        if (bar) {
            char text[8];
            sceClibSnprintf(text, sizeof text, "%d", bar);
            bookText(w - 12 - bookWidth(text), y + 3, on ? WB_GOLD : WB_MIST, text);
        } else bookText(w - 12 - bookWidth("OFF"), y + 3, WB_ROSE, "OFF");
    }
    return chosen;
}
