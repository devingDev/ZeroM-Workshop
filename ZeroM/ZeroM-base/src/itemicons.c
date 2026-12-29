/* itemicons.c: custom 16x16 item icons for mods (mod API v4/v5: zeroMData->registerItemIcon(Ex)).
 *
 * Item icons live in two fixed-grid texture atlases, named cell by cell in TextureAtlas::loadUVs
 * with addIcon(single, row, col, name):
 *   items atlas  (icon type 1, single = 0): 16 x 17 cells; free in v1.84: row 16, cols 1..6
 *   blocks atlas (icon type 0, single = 1): 16 x 34 cells; free: (30,1) and (32,14)
 *     ((12..15, 14..15) look free but are water_flow / lava_flow, 2x2 sprites via addIconSize)
 * An item draws its icon from the atlas its getIconType() names (Item: 1). Mods that use a blocks
 * cell give their item a vtable whose getIconType returns 0 (like saplings and flowers).
 *
 *   loadUVs hook            addIcon(single, row, col, name) for the mod icons of that atlas
 *   stitch hook             remembers which atlas is being (re)built
 *   transferFromImage hook  the atlas image is now in the texture's CPU buffer (stitch uploads it
 *                           later). Write the mod icons into their cells.
 * Icons registered after an atlas was built (e.g. after a PluginReload) show up on the next start.
 *
 * Atlas expansion (ZeroM v26; v24 did items only): both atlases use one 16 x 68 cell grid, so there
 * are 2 + 544 free blocks cells and 6 + 816 free item cells. Three parts, all needed:
 *   - addIcon / addIconWithName / addIconSize use the blocks branch for both atlases. Set the row
 *     pitch to 1/68, retaining the native blocks sprite inset (see KEEP_V_INSET below).
 *   - ItemRenderer::buildItemDisplayLists draws items from cached one-cell lists (moved to the icon by
 *     a texture offset): every row constant there (cell height 1/17, 1/34; pixel heights 272, 544;
 *     half texels; the block cube's v inset and texel) is changed to the 68-row value (else items show
 *     squashed together with the icons below them)
 *   - getImageResource hook: while an atlas is being stitched, the loaded image (and its mip levels)
 *     gets empty rows added to 68 cells (items x4, blocks x2); stitch then makes the texture that big
 * If any code byte doesn't match (other game build), nothing is patched and only the old cells exist.
 *
 * Offsets (v1.84): atlas +0x04 icon type, +0x94 mStitchedTexture; Texture +0x0C width, +0x10 height,
 * +0x18 format (1 = BGRA, else RGBA), +0x58 m_data[0]; ByteBuffer +0x18 data;
 * BufferedImage +0x00 int *data[10] (mip levels, game malloc), +0x28 width, +0x2C height.
 */
#include <psp2/kernel/clib.h>
#include <psp2/io/fcntl.h>
#include <string.h>
#include "hooks.h"
#include "mem.h"
#include "itemicons.h"
#include "modtextures.h"

#define NAME_LEN 48
#define MAX_ICONS 640
#define ICON_BYTES (16 * 16 * 4)

typedef struct { int row, col; } Cell;
#define GRID_ROWS 68
static int expanded = 0;   /* both atlases have 68 rows (patches applied) */
static int gridRows(int t) { return expanded ? GRID_ROWS : (t == 0 ? 34 : 17); }
static int freeCount(int t) { return t == 0 ? (expanded ? 2 + 34 * 16 : 2) : (expanded ? 6 + 51 * 16 : 6); }
static Cell freeCell(int t, int k)
{
    static const Cell blocks[2] = {{30, 1}, {32, 14}};
    if (t == 0) {
        if (k < 2)
            return blocks[k];
        k -= 2;
        return (Cell){34 + k / 16, k % 16};   /* new rows 34..67 */
    }
    if (k < 6)
        return (Cell){16, 1 + k};
    k -= 6;
    return (Cell){17 + k / 16, k % 16};       /* new rows 17..67 */
}

/* A plant's top edge can pick up the last pixels of the picture above it, seen as thin lines in the air.
 * Pictures with a gap in their top row therefore fill every second row from the bottom, below an empty one. */
static int clearCells = 0;
static int clearTop(const uint8_t *rgba)
{
    for (int x = 0; x < 16; x++)
        if (!rgba[4 * x + 3])
            return 1;
    return 0;
}
static Cell clearCell(int k) { return (Cell){GRID_ROWS - 1 - 2 * (k / 16), k % 16}; }
/* The first row the clear pictures keep for themselves, with `count` of them. */
static int clearFrom(int count) { return count ? GRID_ROWS - 2 - 2 * ((count - 1) / 16) : GRID_ROWS; }

typedef struct {
    uint16_t name[NAME_LEN];
    const uint8_t *rgba;
    uint8_t *owned;   /* legacy API copies, released with the ZeroM heap */
    int type;   /* 0 blocks, 1 items */
    Cell cell;
} ModIcon;

static ModIcon icons[MAX_ICONS];
static volatile int iconCount = 0;
static int usedCells[2] = {0, 0};

typedef struct { uint32_t raw[8]; } GameWString;   /* the game's std::wstring is 0x1C bytes */

static void *(*wstrCtor)(GameWString *, const uint16_t *) = NULL;
static void (*wstrDtor)(GameWString *) = NULL;
static void (*atlasAddIcon)(void *atlas, int single, int row, int col, GameWString *name) = NULL;

#define FIELD(T, obj, off) (*(T *)((char *)(obj) + (off)))

static int sameName(const uint16_t *a, const uint16_t *b)
{
    int k = 0;
    while (k < NAME_LEN && a[k] == b[k] && a[k])
        k++;
    return k < NAME_LEN && a[k] == b[k];
}

/* The loader removes the atlas hooks before unloading the mods. Static art
 * can stay in the module. API v4/v5 still copy their callers' buffers. */
static int setPixels(ModIcon *icon, const uint8_t *rgba, int borrow)
{
    if (borrow) {
        icon->rgba = rgba;
    } else {
        if (!icon->owned) icon->owned = (uint8_t *)malloc(ICON_BYTES);
        if (!icon->owned) return 0;
        memcpy(icon->owned, rgba, ICON_BYTES);
        icon->rgba = icon->owned;
    }
    return 1;
}

static int registerIcon(const uint16_t *name, const uint8_t *rgba, int atlasType, int borrow)
{
    if (!name || !rgba || (atlasType != 0 && atlasType != 1))
        return -1;
    for (int i = 0; i < iconCount; i++)   /* same name again: update the pixels */
        if (sameName(icons[i].name, name))
            return setPixels(&icons[i], rgba, borrow) ? i : -1;
    const int clear = atlasType == 0 && expanded && clearTop(rgba);
    int room = usedCells[atlasType] < freeCount(atlasType);
    if (clear)
        room = !usedCells[0] || clearFrom(clearCells + 1) > freeCell(0, usedCells[0] - 1).row;
    else if (atlasType == 0 && room)
        room = freeCell(0, usedCells[0]).row < clearFrom(clearCells);
    if (iconCount >= MAX_ICONS || !room) {
        logInfo("item icon: no free cell left in the %s atlas", atlasType ? "items" : "blocks");
        return -1;
    }
    ModIcon *ic = &icons[iconCount];
    int n = 0;
    while (n < NAME_LEN - 1 && name[n]) {
        ic->name[n] = name[n];
        n++;
    }
    ic->name[n] = 0;
    if (!setPixels(ic, rgba, borrow)) return -1;
    ic->type = atlasType;
    ic->cell = clear ? clearCell(clearCells++) : freeCell(atlasType, usedCells[atlasType]++);
    logInfo("item icon %d registered: %s atlas row %d col %d", iconCount, atlasType ? "items" : "blocks",
            ic->cell.row, ic->cell.col);
    return iconCount++;
}

int registerStaticIcon(const uint16_t *name, const uint8_t *rgba, int atlasType)
{
    return registerIcon(name, rgba, atlasType, 1);
}

int registerItemIconEx(const uint16_t *name, const uint8_t *rgba, int atlasType)
{
    return registerIcon(name, rgba, atlasType, 0);
}

int registerItemIcon(const uint16_t *name, const uint8_t *rgba) { return registerItemIconEx(name, rgba, 1); }

static int atlasType(void *atlas)
{
    int t = atlas ? FIELD(int, atlas, 0x04) : -1;
    return (t == 0 || t == 1) ? t : -1;
}

/* TextureAtlas::loadUVs: name our cells */
static void *spritesAddedTo[4];
tai_hook_ref_t *loaduvs_ref;
void loaduvs_hook(void *atlas)
{
    TAI_NEXT(loaduvs_hook, *loaduvs_ref, atlas);
    int t = atlasType(atlas);
    if (t < 0 || !iconCount || !atlasAddIcon || !wstrCtor)
        return;
    for (int i = 0; i < 4; i++)   /* loadUVs keeps its sprites: add ours once per atlas */
        if (spritesAddedTo[i] == atlas)
            return;
    for (int i = 0; i < 4; i++)
        if (!spritesAddedTo[i]) {
            spritesAddedTo[i] = atlas;
            break;
        }
    int added = 0;
    for (int i = 0; i < iconCount; i++) {
        if (icons[i].type != t)
            continue;
        GameWString s;
        wstrCtor(&s, icons[i].name);
        atlasAddIcon(atlas, t == 0 ? 1 : 0, icons[i].cell.row, icons[i].cell.col, &s);
        wstrDtor(&s);
        added++;
    }
    if (added)
        logInfo("%s atlas %08X: added %d mod icon sprite(s)", t ? "items" : "blocks", (unsigned)atlas, added);
}

/* TextureAtlas::stitch: remember which atlas is being built */
static void *volatile stitchingAtlas = NULL;
tai_hook_ref_t *stitch_ref;
void stitch_hook(void *atlas)
{
    void *prev = stitchingAtlas;
    stitchingAtlas = atlasType(atlas) >= 0 ? atlas : NULL;
    TAI_NEXT(stitch_hook, *stitch_ref, atlas);
    stitchingAtlas = prev;
}



/* Texture::transferFromImage: the atlas pixels are now in m_data[0]; stitch uploads them later */
tai_hook_ref_t *transfer_ref;
void transfer_hook(void *tex, void *image)
{
    TAI_NEXT(transfer_hook, *transfer_ref, tex, image);
    void *atlas = stitchingAtlas;
    if (!atlas || FIELD(void *, atlas, 0x94) != tex)
        return;
    int t = atlasType(atlas);
    int w = FIELD(int, tex, 0x0C), h = FIELD(int, tex, 0x10), bgra = FIELD(int, tex, 0x18) == 1;
    void *bb = FIELD(void *, tex, 0x58);
    uint8_t *px = bb ? FIELD(uint8_t *, bb, 0x18) : NULL;
    if (t < 0 || !px || w < 16 || h < gridRows(t))
        return;
    int copied = workshopCaptureAtlas(t, px, w, h, gridRows(t), bgra);
    logInfo("Workshop: sampled %d %s for recipes", copied, t ? "items" : "blocks");
    int cw = w / 16, ch = h / gridRows(t);   /* 16 px cells in the default pack; bigger in HD packs */
    int written = 0;
    for (int i = 0; i < iconCount; i++) {
        if (icons[i].type != t)
            continue;
        int x0 = icons[i].cell.col * cw, y0 = icons[i].cell.row * ch;
        for (int y = 0; y < ch; y++)
            for (int x = 0; x < cw; x++) {
                const uint8_t *s = &icons[i].rgba[((y * 16 / ch) * 16 + (x * 16 / cw)) * 4];
                uint8_t *d = &px[((y0 + y) * w + x0 + x) * 4];
                d[0] = bgra ? s[2] : s[0];
                d[1] = s[1];
                d[2] = bgra ? s[0] : s[2];
                d[3] = s[3];
            }
        written++;
    }
    if (written)
        logInfo("%s atlas texture %dx%d: wrote %d mod icon(s)", t ? "items" : "blocks", w, h, written);
}

/* ---- atlas expansion ---- */
static void *(*gameMalloc)(unsigned int) = NULL;   /* the image is freed by the game's free() */
static void (*gameFree)(void *) = NULL;
#define GAME_MALLOC_STUB 0x00B06384u               /* v1.84 import stubs (ARM) */
#define GAME_FREE_STUB 0x00B062C4u
/* For the developer's screenshots, once the game has shown a picture. */
void *game_malloc(unsigned size) { return expanded && gameMalloc && gameFree ? gameMalloc(size) : NULL; }
void game_free(void *p) { gameFree(p); }

/* atlas image (w x 17 cells items, w x 34 cells blocks) -> w x 68 cells, new rows transparent */
static void expandImage(void *img, int t)
{
    int w = FIELD(int, img, 0x28), h = FIELD(int, img, 0x2C);
    int rows = t == 0 ? 34 : 17;
    if (w < 16 || h * 16 != w * rows)   /* not this atlas in its vanilla size */
        return;
    int f = GRID_ROWS / rows;
    int **data = (int **)img;
    for (int lvl = 0; lvl < 10; lvl++) {
        if (!data[lvl])
            continue;
        unsigned int lw = (unsigned int)(w >> lvl), oldH = (unsigned int)(h >> lvl), newH = (unsigned int)((f * h) >> lvl);
        int *n = gameMalloc(lw * newH * 4);
        if (!n) {
            logInfo("atlas expansion: out of memory (level %d)", lvl);
            return;   /* the levels done so far still match the old height: */
        }
        memcpy(n, data[lvl], lw * oldH * 4);
        memset(n + lw * oldH, 0, lw * (newH - oldH) * 4);
        gameFree(data[lvl]);
        data[lvl] = n;
    }
    FIELD(int, img, 0x2C) = f * h;
    logInfo("%s atlas image %dx%d -> %dx%d", t ? "items" : "blocks", w, h, w, f * h);
}

/* The atlas image can come with ready-made mipmap levels ("...MipMapLevelN" files, BufferedImage
 * data[1..]): the game samples those when an icon is drawn small (inventory, distant blocks), so the
 * mod icons go into every level, box-filtered to that level's cell size. (Writing only level 0 made
 * blocks-atlas icons invisible except when drawn large, e.g. a block held in the hand.) */
static void writeIconsToImage(void *img, int t)
{
    int w = FIELD(int, img, 0x28), h = FIELD(int, img, 0x2C);
    if (w < 16 || h * 16 != w * gridRows(t))   /* not this atlas (square cells) */
        return;
    int **data = (int **)img;
    int levels = 0;
    for (int lvl = 0; lvl < 10; lvl++) {
        int lw = w >> lvl, cs = lw / 16;   /* cell size at this level */
        if (!data[lvl] || cs < 1)
            continue;
        for (int i = 0; i < iconCount; i++) {
            if (icons[i].type != t)
                continue;
            int x0 = icons[i].cell.col * cs, y0 = icons[i].cell.row * cs;
            for (int y = 0; y < cs; y++)
                for (int x = 0; x < cs; x++) {
                    /* source block of the 16x16 icon covered by this pixel */
                    int sx0 = x * 16 / cs, sx1 = (x + 1) * 16 / cs, sy0 = y * 16 / cs, sy1 = (y + 1) * 16 / cs;
                    if (sx1 <= sx0) sx1 = sx0 + 1;
                    if (sy1 <= sy0) sy1 = sy0 + 1;
                    unsigned r = 0, g = 0, b = 0, a = 0, n = 0;
                    for (int sy = sy0; sy < sy1; sy++)
                        for (int sx = sx0; sx < sx1; sx++) {
                            const uint8_t *p = &icons[i].rgba[(sy * 16 + sx) * 4];
                            r += p[0] * p[3];
                            g += p[1] * p[3];
                            b += p[2] * p[3];
                            a += p[3];
                            n++;
                        }
                    uint32_t px = 0;
                    if (a) {   /* alpha-weighted colour, average alpha */
                        px = (uint32_t)(a / n) << 24 | (r / a) << 16 | (g / a) << 8 | (b / a);
                    }
                    data[lvl][(y0 + y) * lw + x0 + x] = (int)px;   /* 0xAARRGGBB */
                }
        }
        levels++;
    }
    logInfo("%s atlas image: mod icons written into %d level(s)", t ? "items" : "blocks", levels);
}

static void atlasImageLoaded(void *img)
{
    int t = atlasType(stitchingAtlas);
    if (!img || t < 0)
        return;
    if (expanded)
        expandImage(img, t);
    if (iconCount)
        writeIconsToImage(img, t);
}

tai_hook_ref_t *getimage_ref, *dlcgetimage_ref;
void *getimage_hook(void *pack, void *name, int a, int b, void *drive, void *x)
{
    void *own = modtextures_image(name);   /* a mod's image (registerImage) */
    if (own)
        return own;
    void *img = TAI_NEXT(getimage_hook, *getimage_ref, pack, name, a, b, drive, x);
    atlasImageLoaded(img);
    return img;
}
void *dlcgetimage_hook(void *pack, void *name, int a, int b, void *drive, void *x)
{
    void *own = modtextures_image(name);
    if (own)
        return own;
    void *img = TAI_NEXT(dlcgetimage_hook, *dlcgetimage_ref, pack, name, a, b, drive, x);
    atlasImageLoaded(img);
    return img;
}

/* The sprite constructor divides 1/16 by this constant for its V edge inset (+0x78).
 * Doubling it to 1088 halves the guard and lets the previous row show through the
 * transparent tops of torches and flowers. Verify movt r0,#0x4408 (544.0f) without
 * writing to it. The renderer's display lists below still need the real 1088 height. */
#define V_INSET_MOVT {0xC4, 0xF2, 0x08, 0x40}
#define KEEP_V_INSET(at) {(at), 4, V_INSET_MOVT, V_INSET_MOVT}
static const struct { uint32_t off; uint8_t len, expect[4], with[4]; } gridPatches[] = {
    /* the 'cbz single' in each addIcon variant -> NOP: all icons use the blocks grid constants */
    {OFF_TEXTUREATLAS_ADDICON + 0x2A, 2, {0x51, 0xB1}, {0x00, 0xBF}},
    {OFF_TEXTUREATLAS_ADDICONWITHNAME + 0x30, 2, {0x50, 0xB1}, {0x00, 0xBF}},
    {OFF_TEXTUREATLAS_ADDICONSIZE + 0x34, 2, {0x50, 0xB1}, {0x00, 0xBF}},
    /* row constants -> 68-row grid (generated from the eboot; addIcon*: blocks branch; buildItemDisplayLists:
     * +0x190.. items 3D lists, +0x9D4 items GUI quad, +0xA74.. blocks 3D lists, +0xE30.. block cube v) */
    {OFF_TEXTUREATLAS_ADDICON + 0x30, 4, {0xC3, 0xF6, 0xF0, 0x40}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3CF0 -> #0x3C70 (0.01470588) */
    KEEP_V_INSET(OFF_TEXTUREATLAS_ADDICON + 0x3A),
    {OFF_TEXTUREATLAS_ADDICONWITHNAME + 0x36, 4, {0xC3, 0xF6, 0xF0, 0x40}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3CF0 -> #0x3C70 (0.01470588) */
    KEEP_V_INSET(OFF_TEXTUREATLAS_ADDICONWITHNAME + 0x40),
    {OFF_TEXTUREATLAS_ADDICONSIZE + 0x3A, 4, {0xC3, 0xF6, 0xF0, 0x40}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3CF0 -> #0x3C70 (0.01470588) */
    KEEP_V_INSET(OFF_TEXTUREATLAS_ADDICONSIZE + 0x44),
    {OFF_ITEMRENDERER_BUILDLISTS + 0x190, 4, {0xC4, 0xF2, 0x88, 0x30}, {0xC4, 0xF2, 0x88, 0x40}},   /* movt r0,#0x4388 -> #0x4488 (1088) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0x1A4, 4, {0xC3, 0xF6, 0xF0, 0x20}, {0xC3, 0xF6, 0xF0, 0x10}},   /* movt r0,#0x3AF0 -> #0x39F0 (0.0004595588) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0x9D4, 4, {0xC3, 0xF6, 0x70, 0x50}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3D70 -> #0x3C70 (0.01470588) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0x9F6, 4, {0xC3, 0xF6, 0x70, 0x50}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3D70 -> #0x3C70 (0.01470588) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0xA74, 4, {0xC4, 0xF2, 0x08, 0x40}, {0xC4, 0xF2, 0x88, 0x40}},   /* movt r0,#0x4408 -> #0x4488 (1088) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0xA88, 4, {0xC3, 0xF6, 0x70, 0x20}, {0xC3, 0xF6, 0xF0, 0x10}},   /* movt r0,#0x3A70 -> #0x39F0 (0.0004595588) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0xE30, 4, {0xC3, 0xF6, 0xF0, 0x40}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3CF0 -> #0x3C70 (0.01470588) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0xE56, 4, {0xC3, 0xF6, 0xF0, 0x40}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3CF0 -> #0x3C70 (0.01470588) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0xEFA, 4, {0xC3, 0xF6, 0xF0, 0x40}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3CF0 -> #0x3C70 (0.01470588) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0xF1C, 4, {0xC3, 0xF6, 0xF0, 0x40}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3CF0 -> #0x3C70 (0.01470588) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0xF54, 4, {0xC3, 0xF6, 0xF0, 0x40}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3CF0 -> #0x3C70 (0.01470588) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0xF7A, 4, {0xC3, 0xF6, 0xF0, 0x40}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3CF0 -> #0x3C70 (0.01470588) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0x1026, 4, {0xC3, 0xF6, 0xF0, 0x40}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3CF0 -> #0x3C70 (0.01470588) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0x104C, 4, {0xC3, 0xF6, 0xF0, 0x40}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3CF0 -> #0x3C70 (0.01470588) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0x10A6, 4, {0xC3, 0xF6, 0xF0, 0x40}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3CF0 -> #0x3C70 (0.01470588) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0x10CC, 4, {0xC3, 0xF6, 0xF0, 0x40}, {0xC3, 0xF6, 0x70, 0x40}},   /* movt r0,#0x3CF0 -> #0x3C70 (0.01470588) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0x1084, 4, {0xC3, 0xF6, 0xE1, 0x40}, {0xC3, 0xF6, 0x61, 0x40}},   /* movt r0,#0x3CE1 -> #0x3C61 (0.01378676) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0x10F2, 4, {0xC3, 0xF6, 0xE1, 0x40}, {0xC3, 0xF6, 0x61, 0x40}},   /* movt r0,#0x3CE1 -> #0x3C61 (0.01378676) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0x1140, 4, {0xC3, 0xF6, 0xF0, 0x20}, {0xC3, 0xF6, 0x70, 0x20}},   /* movt r0,#0x3AF0 -> #0x3A70 (0.0009191176) */
    {OFF_ITEMRENDERER_BUILDLISTS + 0x1166, 4, {0xC3, 0xF6, 0xF0, 0x20}, {0xC3, 0xF6, 0x70, 0x20}},   /* movt r0,#0x3AF0 -> #0x3A70 (0.0009191176) */
};
#undef KEEP_V_INSET
#undef V_INSET_MOVT
#define NPATCH (sizeof(gridPatches) / sizeof(gridPatches[0]))
static SceUID patchUids[NPATCH];

static void expandAtlas(void)
{
    uint8_t *code[NPATCH];
    for (unsigned i = 0; i < NPATCH; i++)
        patchUids[i] = -1;
    for (unsigned i = 0; i < NPATCH; i++) {
        if (module_get_offset(info.modid, 0, gridPatches[i].off, &code[i]) < 0 ||
            memcmp(code[i], gridPatches[i].expect, gridPatches[i].len) != 0) {
            logInfo("atlas expansion: unexpected code at %06X, not patching", (unsigned)gridPatches[i].off);
            return;
        }
    }
    for (unsigned i = 0; i < NPATCH; i++) {
        if (memcmp(gridPatches[i].expect, gridPatches[i].with, gridPatches[i].len) == 0)
            continue;  /* signature check only, no taiHEN slot to release */
        patchUids[i] = taiInjectData(info.modid, 0, gridPatches[i].off, gridPatches[i].with, gridPatches[i].len);
        if (patchUids[i] < 0) {
            logInfo("atlas expansion: inject failed %08X", (unsigned)patchUids[i]);
            itemicons_unhook();
            return;
        }
    }
    module_get_offset(info.modid, 0, GAME_MALLOC_STUB, &gameMalloc);
    module_get_offset(info.modid, 0, GAME_FREE_STUB, &gameFree);
    expanded = 1;
    logInfo("atlas expansion active (16 x %d grid): %d free item cells, %d free blocks cells", GRID_ROWS,
            freeCount(1), freeCount(0));
}

void itemicons_unhook(void)
{
    for (unsigned i = 0; i < NPATCH; i++)
        if (patchUids[i] >= 0) {
            taiInjectRelease(patchUids[i]);
            patchUids[i] = -1;
        }
}

void itemicons_hooks(void)
{
    expandAtlas();
    /* (also serve mods' images, modtextures.c) */
    getimage_ref = add_taiHookFunctionOffset(OFF_TEXTUREPACK_GETIMAGE, getimage_hook);
    dlcgetimage_ref = add_taiHookFunctionOffset(OFF_DLCTEXTUREPACK_GETIMAGE, dlcgetimage_hook);
    module_get_offset(info.modid, 0, OFF_GAME_WSTRING_CTOR | OFF_GAME_WSTRING_CTOR_THUMB, &wstrCtor);
    module_get_offset(info.modid, 0, OFF_GAME_WSTRING_DTOR | OFF_GAME_WSTRING_DTOR_THUMB, &wstrDtor);
    module_get_offset(info.modid, 0, OFF_TEXTUREATLAS_ADDICON | OFF_TEXTUREATLAS_ADDICON_THUMB, &atlasAddIcon);
    loaduvs_ref = add_taiHookFunctionOffset(OFF_TEXTUREATLAS_LOADUVS, loaduvs_hook);
    stitch_ref = add_taiHookFunctionOffset(OFF_TEXTUREATLAS_STITCH, stitch_hook);
    transfer_ref = add_taiHookFunctionOffset(OFF_TEXTURE_TRANSFERFROMIMAGE, transfer_hook);
}
