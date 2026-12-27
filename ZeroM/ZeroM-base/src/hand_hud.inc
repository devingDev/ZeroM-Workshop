// The item wheel and the picture beside a tool warning. The nine slot pictures come from the finished frame's own hotbar,
// read once: display memory is slow to read.
#include "hand_wheel.h"
enum { TILE = 36, TILE_X = 182, TILE_Y = 323, TILE_STEP = 40, WHEEL_X = 360, WHEEL_Y = 174, WHEEL_R = 92 };
static uint32_t tilePixels[WHEEL_SLOTS][TILE * TILE];

static int tileLight(uint32_t px) { return (px & 255) + (px >> 8 & 255) + (px >> 16 & 255); }
// The hotbar's dark rim has a light edge right below it. Not there: hidden, or another layout.
static bool tilesRead(const uint32_t *base, int pitch, int width, int height)
{
    if (!base || width != 720 || height != 408) return false;
    int seen = 0;
    for (int i = 0; i < WHEEL_SLOTS; ++i) {
        const uint32_t *p = base + 320 * pitch + TILE_X + 18 + i * TILE_STEP;
        seen += tileLight(p[pitch]) > tileLight(p[0]) + 90;
    }
    if (seen < 6) return false;
    for (int i = 0; i < WHEEL_SLOTS; ++i) for (int y = 0; y < TILE; ++y)
        sceClibMemcpy(tilePixels[i] + y * TILE, base + (TILE_Y + y) * pitch + TILE_X + i * TILE_STEP, TILE * 4);
    return true;
}
static void tileDraw(int slot, bool picture, bool lit, int cx, int cy, uint32_t *base, int pitch)
{
    const int rim = lit ? 4 : 2, size = TILE + 2 * rim;
    const uint32_t edge = bookColors[lit ? WB_TEAL : WB_LINE], ink = bookColors[WB_INK];
    uint32_t *out = base + (cy - size / 2) * pitch + cx - size / 2;
    for (int y = 0; y < size; ++y, out += pitch) {
        const int row = y - rim, bit = (row - 8) / 2;
        const bool inside = row >= 0 && row < TILE;
        for (int x = 0; x < size; ++x) bookRow[x] = edge;
        if (inside && picture) sceClibMemcpy(bookRow + rim, tilePixels[slot] + row * TILE, TILE * 4);
        else if (inside) {
            const unsigned bits = row >= 8 && bit < FONT_HEIGHT ? font[('1' + slot) * FONT_HEIGHT + bit] : 0;
            for (int x = 0; x < TILE; ++x)
                bookRow[rim + x] = x >= 12 && x < 24 && bits & (128u >> (x - 12) / 2) ? bookColors[WB_WHITE] : ink;
        }
        sceClibMemcpy(out, bookRow, size * 4);
    }
}
static void wheelDraw(const Wheel *w, uint32_t *base, int pitch, int width, int height)
{
    static bool shown, picture;
    if (!w->open || !base || width < 720 || height < 408) { shown = false; return; }
    if (!shown) { picture = tilesRead(base, pitch, width, height); shown = true; }
    for (int i = 0; i < WHEEL_SLOTS; ++i)
        tileDraw(i, picture, i == w->slot, WHEEL_X + WHEEL_R * wheelSpot[i][0] / 100, WHEEL_Y + WHEEL_R * wheelSpot[i][1] / 100, base, pitch);
}

static struct { uint32_t note; uint64_t until; bool picture; int slot; char text[40]; } handNote;
static bool handNoteRead(uint32_t note, uint64_t now)       // true when there is a new one
{
    static const char *const names[] = {"", "Tool", "Boots", "Leggings", "Chestplate", "Helmet"};
    if (note == handNote.note) return false;
    handNote.note = note;
    const int kind = note >> 16 & 255, uses = note & 0xFFF;
    if (kind >= NOTE_TOOL && kind <= NOTE_HELMET)
        sceClibSnprintf(handNote.text, sizeof handNote.text, uses == 1 ? "%s: 1 use left" : "%s: %d uses left", names[kind], uses);
    else if (kind == NOTE_NOT_HUNGRY || kind == NOTE_NO_FOOD)
        sceClibSnprintf(handNote.text, sizeof handNote.text, "%s", kind == NOTE_NO_FOOD ? "No food in your bag" : "Not hungry");
    else return false;
    handNote.slot = kind == NOTE_TOOL ? (int)(note >> 12 & 15) : -1;
    handNote.until = now + (kind < NOTE_NOT_HUNGRY ? 3500000 : 1500000);
    handNote.picture = false;
    return true;
}
