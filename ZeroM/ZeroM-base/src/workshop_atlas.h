// The recipe book never retains a game texture. Copy just the materials it
// uses while the CPU image is available in the existing atlas upload hook.
#pragma once
#include <stdint.h>
#include <stddef.h>

typedef struct WorkshopCell {
    uint16_t id;
    uint8_t front, top, side;
} WorkshopCell;

// High nibble is row, low nibble is column in TextureAtlas::loadUVs, EU 1.84.
// A plain item keeps its whole 16 x 16 icon, including the transparent pixels.
static const WorkshopCell workshopCells[] = {
    {336,0x16,0,0}, {265,0x17,0,0}, {266,0x27,0,0}, {331,0x38,0,0}, // brick, iron, gold, redstone
    {264,0x37,0,0}, {388,0xba,0,0}, {325,0x4a,0,0}, {368,0x6b,0,0}, // diamond, emerald, bucket, pearl
    {288,0x18,0,0}, {154,0xb8,0,0}, {326,0x4b,0,0},                 // feather, hopper, water bucket
    {310,0x03,0,0}, {311,0x13,0,0}, {312,0x23,0,0}, {313,0x33,0,0}, // diamond armour
    {278,0x63,0,0}, {276,0x43,0,0},                                 // diamond pick and sword
    // The stick is 0x35 in the uploaded sheet. 0x36 is the animated compass.
    {280,0x35,0,0}, {5,0x04,0x04,0x04},                             // stick, oak planks
    {  4,0x10,0x10,0x10}, { 61,0x2c,0x3e,0x2d}, { 20,0x31,0x31,0x31}, // cobble, furnace, glass
    { 33,0x6c,0x6b,0x6c}, { 58,0x3c,0x2b,0x3b}, {158,0x1b,0x3e,0x2d}, // piston, table, dropper
    { 54,0x95,0x95,0x95},                                            // chest wood
    {263,0x07,0,0}, {295,0x09,0,0}, {296,0x19,0,0},                  // coal, wheat seeds, wheat
    {287,0x08,0,0}, {334,0x67,0,0},                                  // string, leather
    {297,0x29,0,0}, {335,0x4d,0,0}, {344,0x0c,0,0}, {353,0x0d,0,0},  // bread, milk, egg, sugar
    {363,0x69,0,0}, {349,0x59,0,0}, {365,0x79,0,0}, {366,0x7a,0,0},  // raw beef, fish, chicken, cooked chicken
    {374,0x8c,0,0}, {391,0x78,0,0}, {392,0x77,0,0},                  // bottle, carrot, potato
    {337,0x39,0,0}, {281,0x47,0,0},                                  // clay ball, bowl
    {341,0x1e,0,0}, {377,0x9d,0,0}, {382,0x89,0,0}, {327,0x4c,0,0},  // slimeball, blaze powder, glistering melon, lava bucket
    {369,0x6c,0,0}, {443,0x0f,0,0},                                  // blaze rod, elytra
    {14,0x20,0x20,0x20}, {15,0x21,0x21,0x21},                        // gold ore, iron ore
    {17,0x14,0x15,0x14},                                             // oak log
    {1,0x01,0x01,0x01}, {3,0x02,0x02,0x02},                          // stone, dirt: what a pipe mostly lies on
    {13,0x13,0x13,0x13},                                             // gravel
    {49,0x25,0x25,0x25},                                             // obsidian
    {50,0x50,0x50,0},                                                // torch: flat like the mushroom
    {39,0x1d,0x1d,0}                                                 // mushroom: a flat picture on the block sheet
};
enum { WORKSHOP_SPRITES = sizeof workshopCells / sizeof *workshopCells };
static uint32_t workshopSprites[WORKSHOP_SPRITES][256];
static unsigned workshopAtlasVersion;

typedef struct WorkshopAtlas {
    const uint8_t *pixels;
    int width, cell, bgra;
} WorkshopAtlas;

static inline uint32_t workshopSample(const WorkshopAtlas *src, int cell, int u, int v, int light)
{
    int x = (cell & 15) * src->cell + ((2 * u + 1) * src->cell >> 5);
    int y = (cell >> 4) * src->cell + ((2 * v + 1) * src->cell >> 5);
    const uint8_t *p = src->pixels + 4 * (y * src->width + x);
    if (p[3] < 128) return 0;
    unsigned r = p[src->bgra ? 2 : 0] * light >> 8;
    unsigned g = p[1] * light >> 8;
    unsigned b = p[src->bgra ? 0 : 2] * light >> 8;
    return 0xff000000u | r | (g << 8) | (b << 16);
}

// Project the three inventory faces into one small sprite. This runs once
// during a texture load, never on a frame or a server tick.
static uint32_t workshopBlockPixel(const WorkshopAtlas *src, WorkshopCell cell, int x, int y)
{
    int edge = x < 8 ? x : 15 - x;
    int split = 4 + edge / 2;
    if (y < (7 - edge) / 2 || y >= split + 9) return 0;
    if (y < split) {
        int u = 2 * y + x - 7, v = 2 * y - x + 8;
        return workshopSample(src, cell.top, u < 0 ? 0 : u, v < 0 ? 0 : v, 256);
    }
    int u = (x & 7) * 15 / 7, v = (y - split) * 15 / 8;
    int light = x < 8 ? 226 : 180;
    if (cell.id == 54) { // Only the top is in the atlas. Add the model's seam and latch.
        if ((x == 3 || x == 4) && v >= 3 && v <= 7)
            return x == 3 ? 0xffe1e1dfu : 0xff969490u;
        if (v == 5) light = 62;
    }
    return workshopSample(src, x < 8 ? cell.front : cell.side, u, v, light);
}

static unsigned workshopAtlasRevision(void)
{
    return __atomic_load_n(&workshopAtlasVersion, __ATOMIC_ACQUIRE);
}

static int workshopReadAtlas(int items, const uint8_t *pixels, int w, int h, int rows, int bgra)
{
    if (!pixels || (items != 0 && items != 1) || w < 16 || w > 4096 || h < 1 ||
        (rows != 64 && rows != 128 && rows != 68 && rows != (items ? 17 : 34)) || h % rows)
        return 0;
    const int cell = h / rows;
    if (w % cell) return 0;
    const int cols = w / cell;
    if (cols != 16 && !((cols == 32 || cols == 64) && (rows == 64 || rows == 128))) return 0;
    WorkshopAtlas src = {pixels, w, cell, bgra};
    int count = 0;
    for (int i = 0; i < WORKSHOP_SPRITES; ++i) {
        WorkshopCell cell = workshopCells[i];
        if (items != !cell.top) continue;
        ++count;
        for (int y = 0; y < 16; ++y) {
            for (int x = 0; x < 16; ++x) {
                uint32_t color = items || !cell.side ? workshopSample(&src, cell.front, x, y, 256) :
                                         workshopBlockPixel(&src, cell, x, y);
                // A texture pack can change while a recipe is on screen.
                __atomic_store_n(&workshopSprites[i][y * 16 + x], color, __ATOMIC_RELAXED);
            }
        }
    }
    __atomic_add_fetch(&workshopAtlasVersion, 1u, __ATOMIC_RELEASE);
    return count;
}

static const uint32_t *workshopSprite(int id)
{
    for (int i = 0; i < WORKSHOP_SPRITES; ++i)
        if (workshopCells[i].id == id) return workshopSprites[i];
    return NULL;
}
