// Block names and the startup hint share the journal's 960-pixel scanline.
// Leave its page, icon palette and flight-meter cache untouched.
// Leave the first rows free for the game's own bars. Scale with the two
// gameplay resolutions and keep the central reticle clear even for five.
static int hudBossInset(int count, int width, int height)
{
    if (count <= 0 || count > 5 || width < 600 || height < 360) return 0;
    return count * (width >= 900 ? 40 : 30);
}

static uint32_t hudLetterColor(unsigned phase)
{
    static const uint8_t wheel[] = {WB_ROSE, WB_ORANGE, WB_GOLD, WB_GREEN, WB_TEAL, WB_ICE, WB_BLUE, WB_LILAC};
    unsigned i = phase >> 5, t = phase & 31;
    uint32_t a = bookColors[wheel[i & 7]], b = bookColors[wheel[(i + 1) & 7]];
    uint32_t color = 0xff000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        unsigned x = (a >> shift) & 255, y = (b >> shift) & 255;
        color |= ((x * (32 - t) + y * t) >> 5) << shift;
    }
    return color;
}

static void hudPair(uint32_t *dst, int pitch, int pixels)
{
    bookCopyRows(dst, pitch, pixels, 2);
}

// A smaller second line under the name. The flight meter and quest notices
// own the right-hand corner from the same row down, so slide left of them.
enum { HUD_DETAIL_TOP = 34, HUD_DETAIL_ROWS = 24, HUD_DETAIL_PAD = 10 };
static int hudDetailLeft(int w, int width, int corner)
{
    int x = (width - w) / 2, limit = width - corner - w;
    if (corner && x > limit) x = limit;
    return x < 0 ? 0 : x;
}

// Length that fits in limit pixels, and its width with the padding.
static int hudFit(const char *text, int limit, int *w)
{
    int length = 0;
    *w = 2 * HUD_DETAIL_PAD;
    for (; length < 31 && text[length]; ++length) {
        int advance = text[length] == ' ' ? 8 : 12;
        if (*w + advance > limit) break;
        *w += advance;
    }
    return length;
}

static void hudLine(const char *text, int length, int w, uint32_t color, uint32_t *top, int pitch)
{
    uint32_t ink = bookColors[WB_INK];
    for (int x = 0; x < w; ++x) bookRow[x] = ink;
    hudPair(top, pitch, w);
    hudPair(top + 22 * pitch, pitch, w);
    for (int y = 0; y < FONT_HEIGHT; ++y) {
        uint32_t *out = bookRow + HUD_DETAIL_PAD;
        for (int i = 0; i < length; ++i) {
            unsigned ch = (unsigned char)text[i];
            if (ch == ' ') { out += 8; continue; }
            if (ch > 127) ch = '?';
            unsigned bits = font[ch * FONT_HEIGHT + y];
            for (int x = 0; x < FONT_WIDTH; ++x, out += 2)
                out[0] = out[1] = (bits & (128u >> x)) ? color : ink;
        }
        hudPair(top + (2 + 2 * y) * pitch, pitch, w);
    }
}

static void hudDetails(const char *text, int tone, int corner,
                       uint32_t *base, int pitch, int width, int height)
{
    if (!base || !text || !tone || pitch < width || height < HUD_DETAIL_TOP + HUD_DETAIL_ROWS) return;
    int w, length = hudFit(text, width - corner, &w);
    if (!length) return;
    hudLine(text, length, w, bookColors[tone == 3 ? WB_AMBER : tone == 2 ? WB_GREEN : WB_MIST],
            base + HUD_DETAIL_TOP * pitch + hudDetailLeft(w, width, corner), pitch);
}

// Coordinates, then time and biome, under the minimap and flush with its right edge.
enum { HUD_MAP_ROWS = 2 * HUD_DETAIL_ROWS + 4, HUD_MAP_LIMIT = 320, HUD_MAP_RIGHT = 16 };
static void hudMapInfo(const char *where, const char *when, int night,
                       uint32_t *base, int pitch, int width, int height)
{
    if (!base || pitch < width || width < 600 || height < HUD_MAP_ROWS) return;
    for (int line = 0; line < 2; ++line) {
        const char *text = line ? when : where;
        int w, length = hudFit(text, HUD_MAP_LIMIT, &w);
        if (length) hudLine(text, length, w, bookColors[line && night ? WB_AMBER : WB_MIST],
                            base + (4 + line * HUD_DETAIL_ROWS) * pitch + width - HUD_MAP_RIGHT - w, pitch);
    }
}

// What the current craft needs from the block in view, under its status.
// Falls back to the first brief characters when the row is too short.
static void hudJob(const char *text, int brief, int tone, int below, int corner,
                   uint32_t *base, int pitch, int width, int height)
{
    int top = HUD_DETAIL_TOP + (below ? HUD_DETAIL_ROWS + 2 : 0);
    if (!base || !tone || pitch < width || height < top + HUD_DETAIL_ROWS) return;
    int limit = width - corner, w = 2 * HUD_DETAIL_PAD, length = 0;
    if (limit > WB_W * 8/3) limit = WB_W * 8/3;
    for (; text[length]; ++length) w += text[length] == ' ' ? 8 : 12;
    if (w > limit) {
        w = 2 * HUD_DETAIL_PAD;
        for (length = 0; length < brief; ++length) {
            int advance = text[length] == ' ' ? 8 : 12;
            if (w + advance > limit) break;
            w += advance;
        }
    }
    if (!length) return;
    hudLine(text, length, w, bookColors[tone == 3 ? WB_AMBER : tone == 2 ? WB_GREEN : WB_MIST],
            base + top * pitch + hudDetailLeft(w, width, corner), pitch);
}

// Like AppleSkin: a gold outline around the drumsticks for saturation. With
// food in hand, what it would add fades in and out. value is ExtrasMod's
// extras.food.v1 (food_info.h).
//
// The game draws each drumstick as 9x9 cells of 2x2 pixels in its 720x408
// frame, the first one on the right. Look for the dark outline in the
// finished frame, so nothing is drawn when the bar is hidden or elsewhere.
enum { FOOD_X = 524, FOOD_Y = 283, FOOD_STEP = 16, FOOD_CELLS = 9 };
enum { FOOD_GOLD = 0xff1e9ef8, FOOD_RED = 0xff3636b8, FOOD_MEAT = 0xff41609a, FOOD_BONE = 0xffc8dadf };  // ABGR

// 1 to 4: outline, by the quarter of saturation that lights it, starting at
// the bone like the bar itself. r and m are meat, b is bone.
static const char foodShape[FOOD_CELLS][FOOD_CELLS + 1] = {
    "..43.....",
    ".4rr3....",
    "4rrrm2...",
    "4rrmmm2..",
    ".4mmmm2..",
    "..4mmm2..",
    "...322b11",
    "......2b1",
    "......21."
};

static uint32_t *foodCell(uint32_t *icon, int pitch, int x, int y) { return icon + 2 * y * pitch + 2 * x; }

static int foodIcon(uint32_t *icon, int pitch)
{
    static const uint8_t edge[][2] = {{3,0}, {0,3}, {6,4}, {2,5}, {4,6}, {8,7}, {7,8}};
    for (unsigned i = 0; i < sizeof edge / sizeof *edge; ++i) {
        uint32_t px = *foodCell(icon, pitch, edge[i][0], edge[i][1]);
        if ((px & 255) >= 0x60 || (px >> 8 & 255) >= 0x60 || (px >> 16 & 255) >= 0x60) return 0;
    }
    return 1;
}

static void foodPaint(uint32_t *cell, int pitch, uint32_t color, int alpha)
{
    if (alpha < 256) {
        uint32_t old = *cell;
        uint32_t rb = ((old & 0xff00ff) * (256 - alpha) + (color & 0xff00ff) * alpha) >> 8 & 0xff00ff;
        uint32_t g = ((old & 0xff00) * (256 - alpha) + (color & 0xff00) * alpha) >> 8 & 0xff00;
        color = 0xff000000u | rb | g;
    }
    cell[0] = cell[1] = cell[pitch] = cell[pitch + 1] = color;
}

// Lit quarters of one drumstick. Each stands for two points of saturation.
static int foodQuarters(int tenths, int icon)
{
    int part = tenths - 20 * icon;
    return part <= 0 ? 0 : part >= 20 ? 4 : (part + 4) / 5;
}

static void hudFood(int value, uint64_t now, uint32_t *base, int pitch, int width, int height)
{
    if (value < 0 || !base || pitch < width || width != 720 || height != 408) return;
    int saturation = value & 255, food = value >> 8 & 31;
    int gain = 0, after = saturation;
    if (value & 1 << 26) {
        gain = value >> 13 & 31;
        after += value >> 18 & 255;
    }
    // One fade in and out every 1.05 seconds, never fully solid.
    int phase = (int)(now >> 12 & 255), pulse = (phase < 128 ? phase : 255 - phase) * 3 / 2;
    for (int i = 0; i < 10; ++i) {
        int lit = foodQuarters(saturation, i), next = foodQuarters(after, i);
        // Points of hunger in this drumstick, now and after eating.
        int have = food - 2 * i, will = have + gain;
        have = have < 0 ? 0 : have > 2 ? 2 : have;
        will = will < 0 ? 0 : will > 2 ? 2 : will;
        if (!next && will == have) continue;
        uint32_t *icon = base + FOOD_Y * pitch + FOOD_X - FOOD_STEP * i;
        // The bar shakes by one cell when saturation has run out.
        if (!foodIcon(icon, pitch)) {
            if (foodIcon(icon - 2 * pitch, pitch)) icon -= 2 * pitch;
            else if (foodIcon(icon + 2 * pitch, pitch)) icon += 2 * pitch;
            else continue;
        }
        for (int y = 0; y < FOOD_CELLS; ++y) for (int x = 0; x < FOOD_CELLS; ++x) {
            char shape = foodShape[y][x];
            uint32_t *cell = foodCell(icon, pitch, x, y);
            if (shape >= '1' && shape <= '4') {
                int quarter = shape - '0';
                if (quarter <= lit) foodPaint(cell, pitch, FOOD_GOLD, 256);
                else if (quarter <= next) foodPaint(cell, pitch, FOOD_GOLD, pulse);
            } else if (shape != '.' && will > have && (will == 2 || x >= 4)) {
                foodPaint(cell, pitch, shape == 'b' ? FOOD_BONE : shape == 'r' ? FOOD_RED : FOOD_MEAT, pulse);
            }
        }
    }
}

static void hudNameplate(const char *text, int rainbow, uint64_t now,
                         uint32_t *base, int pitch, int width, int height)
{
    // 28 px tall, ending above the flight gauge at y=34. At most 792 px
    // including padding, so even the widest row fits the shared scratch.
    enum { TOP = 4, PAD = 12, LIMIT = 64 };
    if (!base || pitch < width || height < TOP + 28 || !text) return;
    uint32_t colors[LIMIT];
    int length = 0, w = 2 * PAD;
    while (length < LIMIT && text[length]) {
        int advance = text[length] == ' ' ? 8 : 12;
        if (w + advance > width) break;
        w += advance;
        // One smooth palette cycle per 8.4 seconds, independent of FPS.
        colors[length] = rainbow ? hudLetterColor((unsigned)(now >> 15) + length * 16) : bookColors[WB_WHITE];
        ++length;
    }
    if (!length) return;

    uint32_t *top = base + TOP * pitch + (width - w) / 2;
    uint32_t ink = bookColors[WB_INK], line = bookColors[WB_LINE];
    for (int x = 0; x < w; ++x) bookRow[x] = line;
    hudPair(top + 2, pitch, w - 4);
    hudPair(top + 26 * pitch + 2, pitch, w - 4);
    for (int x = 2; x < w - 2; ++x) bookRow[x] = ink;
    hudPair(top + 2 * pitch, pitch, w);
    hudPair(top + 24 * pitch, pitch, w);

    // Replace both pixels of every glyph bit. Even blank bits are opaque,
    // so the display buffer only receives contiguous writes.
    for (int y = 0; y < FONT_HEIGHT; ++y) {
        uint32_t edge = y >= 3 && y < 7 ? bookColors[WB_TEAL] : line;
        bookRow[0] = bookRow[1] = bookRow[w - 2] = bookRow[w - 1] = edge;
        uint32_t *out = bookRow + PAD;
        for (int i = 0; i < length; ++i) {
            unsigned ch = (unsigned char)text[i];
            if (ch == ' ') {
                out += 8;  // the ink under a space never changes between rows
                continue;
            }
            if (ch > 127) ch = '?';
            unsigned bits = font[ch * FONT_HEIGHT + y];
            for (int x = 0; x < FONT_WIDTH; ++x) {
                out[0] = out[1] = (bits & (128u >> x)) ? colors[i] : ink;
                out += 2;
            }
        }
        hudPair(top + (4 + 2 * y) * pitch, pitch, w);
    }
}
