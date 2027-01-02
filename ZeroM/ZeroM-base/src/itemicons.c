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
 * Size both sheets once after registration. Small packs can keep 16 columns.
 * Three parts:
 *   - addIcon / addIconWithName / addIconSize use the blocks branch for both atlases. Set the row
 *     pitch to 1/rows, allowing for coordinate rounding (see SPRITE_V_INSET below).
 *   - ItemRenderer::buildItemDisplayLists draws items from cached one-cell lists (moved to the icon by
 *     a texture offset): every row constant there (cell height 1/17, 1/34; pixel heights 272, 544;
 *     half texels; the block cube's v inset and texel) is changed to the chosen grid value (else items show
 *     squashed together with the icons below them)
 *   - getImageResource hook: while an atlas is being stitched, the loaded image (and its mip levels)
 *     gets empty rows added to the chosen height; stitch then makes the texture that big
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
#include "content_ids.h"
#include "modtextures.h"

#define NAME_LEN 48
#define MAX_ICONS 6144
#define ICON_BYTES (16 * 16 * 4)

typedef struct { int row, col; } Cell;
/* During startup reserve addresses on the larger grid. Once the final
 * contributors have registered, refit before the first texture upload. */
#define MAX_COLS 64
static int gridWidth = MAX_COLS;
#define FULL_ROWS 128
#define SMALL_ROWS 64
static int gridHeight = FULL_ROWS;
static int expanded = 0;
static int gridRows(int t) { return expanded ? gridHeight : (t == 0 ? 34 : 17); }
static int gridCols(void) { return expanded ? gridWidth : 16; }
static int freeCount(int t) { return t == 0 ? 2 + (gridRows(0) - 34) * gridWidth : 6 + (gridRows(1) - 17) * gridWidth; }
static Cell freeCell(int t, int k)
{
    static const Cell blocks[2] = {{30, 1}, {32, 14}};
    if (t == 0) {
        if (k < 2)
            return blocks[k];
        k -= 2;
        return (Cell){34 + k / gridWidth, k % gridWidth};   /* new rows 34..127 */
    }
    if (k < 6)
        return (Cell){16, 1 + k};
    k -= 6;
    return (Cell){17 + k / gridWidth, k % gridWidth};       /* new rows 17..127 */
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
static Cell clearCell(int k) { return (Cell){gridHeight - 1 - 2 * (k / gridWidth), k % gridWidth}; }
/* The first row the clear pictures keep for themselves, with `count` of them. */
static int clearFrom(int count) { return count ? gridHeight - 2 - 2 * ((count - 1) / gridWidth) : gridHeight; }

#define NAME_BUCKETS 8192
#define PAGE_WORDS 2048
typedef struct NamePage {
    struct NamePage *previous;
    int used, fromGame;
    uint16_t words[PAGE_WORDS];
} NamePage;
static NamePage *names;
/* 1-based links keep the empty hash table in zero-initialised storage. */
static uint16_t nameHeads[NAME_BUCKETS];
typedef struct {
    const uint16_t *name;
    const uint8_t *rgba;
    const uint8_t *palette;   /* optional. rgba then holds 256 indices */
    uint8_t *owned;   /* legacy API copies, released with the ZeroM heap */
    uint16_t next;
    uint8_t type;   /* 0 blocks, 1 items */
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

/* The caller's UTF-16 buffer may live on the stack. Copy just the used
 * words. A full sheet of short identifiers uses only a few 4 KiB pages. */
static int prepareName(int words)
{
    if (names && PAGE_WORDS - names->used >= words) return 1;
    NamePage *p = (NamePage *)game_malloc(sizeof(NamePage));
    int fromGame = p != NULL;
    if (!p) p = (NamePage *)malloc(sizeof(NamePage));
    if (!p) return 0;
    p->fromGame = fromGame;
    p->used = 0;
    p->previous = names;
    names = p;
    return 1;
}
static void releaseNames(void)
{
    while (names) {
        NamePage *p = names;
        names = p->previous;
        if (p->fromGame) game_free(p);
        else free(p);
    }
}

/* Each transparent row gets an empty neighbour. Check both sheets with
 * their real reservations before choosing the smallest shared layout. */
static int fitsGrid(int cols, int rows)
{
    const int opaque = rows - 34 - 2 * ((clearCells + cols - 1) / cols);
    return opaque >= 0 && usedCells[0] <= 2 + opaque * cols &&
           usedCells[1] <= 6 + (rows - 17) * cols;
}

/* Called once after registration, before any UVs exist. Reassign by type
 * in insertion order, keeping the vanilla gaps and plant guards. */
static int fitGrid(void)
{
    if (!expanded || gridWidth != MAX_COLS || gridHeight != FULL_ROWS) return 0;
    static const struct { int cols, rows; } choices[] = {
        {16, SMALL_ROWS}, {16, FULL_ROWS}, {32, FULL_ROWS}
    };
    const int from = clearFrom(clearCells);
    for (unsigned j = 0; j < sizeof choices / sizeof choices[0]; ++j) {
        if (!fitsGrid(choices[j].cols, choices[j].rows)) continue;
        gridWidth = choices[j].cols;
        gridHeight = choices[j].rows;
        int next[2] = {0, 0}, clear = 0;
        for (int i = 0; i < iconCount; ++i) {
            ModIcon *icon = &icons[i];
            int t = icon->type;
            if (!t && icon->cell.row >= from) icon->cell = clearCell(clear++);
            else icon->cell = freeCell(t, next[t]++);
        }
        return 1;
    }
    return 0;
}

/* The loader removes the atlas hooks before unloading the mods. Static art
 * can stay in the module. API v4/v5 still copy their callers' buffers. */
static int setPixels(ModIcon *icon, const uint8_t *rgba, int borrow, const uint8_t *palette)
{
    if (borrow) {
        icon->rgba = rgba;
    } else {
        if (!icon->owned) icon->owned = (uint8_t *)malloc(ICON_BYTES);
        if (!icon->owned) return 0;
        memcpy(icon->owned, rgba, ICON_BYTES);
        icon->rgba = icon->owned;
    }
    icon->palette = palette;
    return 1;
}

static const uint8_t *pixelAt(const ModIcon *icon, int n)
{
    return icon->palette ? &icon->palette[4*icon->rgba[n]] : &icon->rgba[4*n];
}

int contentIconRoom(int type)
{
    if (type == -1) return MAX_ICONS - iconCount;
    if (type == 2) {
        if (!expanded) return 0;
        int start = 34;
        if (usedCells[0] > 2) start = freeCell(0,usedCells[0]-1).row + 1;
        int left = (gridHeight-start)/2 * gridWidth - clearCells;
        return left < MAX_ICONS-iconCount ? left : MAX_ICONS-iconCount;
    }
    if ((unsigned)type > 1) return 0;
    int left = freeCount(type) - usedCells[type];
    if (!type && expanded) left -= gridWidth * (gridHeight - clearFrom(clearCells));
    const int room = MAX_ICONS - iconCount;
    return left < 0 ? 0 : (room < left ? room : left);
}

static int registerIcon(const uint16_t *name, const uint8_t *rgba, int atlasType, int borrow,
                        const uint8_t *palette)
{
    const int plant = atlasType == 2 && palette && expanded;
    if (plant) atlasType = 0;
    if (!name || !rgba || (atlasType != 0 && atlasType != 1))
        return -1;
    uint32_t hash = 2166136261u;
    int words = 0;
    while (words < NAME_LEN && name[words])
        hash = (hash ^ name[words++]) * 16777619u;
    if (!words || words == NAME_LEN) return -1;
    ++words;  /* include terminator */
    unsigned bucket = hash & (NAME_BUCKETS - 1);
    for (unsigned link = nameHeads[bucket]; link; link = icons[link - 1].next) {
        int i = (int)link - 1;
        if (sameName(icons[i].name, name))
            return setPixels(&icons[i], rgba, borrow, palette) ? i : -1;
    }
    const int clear = plant || (atlasType == 0 && expanded && !palette && clearTop(rgba));
    int room = usedCells[atlasType] < freeCount(atlasType);
    if (clear)
        room = clearFrom(clearCells + 1) >= 34 &&
               (!usedCells[0] || clearFrom(clearCells + 1) > freeCell(0, usedCells[0] - 1).row);
    else if (atlasType == 0 && room)
        room = freeCell(0, usedCells[0]).row < clearFrom(clearCells);
    if (iconCount >= MAX_ICONS || !room) {
        logInfo("item icon: no free cell left in the %s atlas", atlasType ? "items" : "blocks");
        return -1;
    }
    ModIcon *ic = &icons[iconCount];
    if (!prepareName(words) || !setPixels(ic, rgba, borrow, palette)) return -1;
    ic->name = &names->words[names->used];
    memcpy(&names->words[names->used], name, words * sizeof(uint16_t));
    names->used += words;
    ic->next = nameHeads[bucket];
    nameHeads[bucket] = (uint16_t)(iconCount + 1);
    ic->type = atlasType;
    ic->cell = clear ? clearCell(clearCells++) : freeCell(atlasType, usedCells[atlasType]++);
    // At this point coordinates are provisional. Report final atlas totals
    // once when stitched, instead of logging thousands of stale positions.
    return iconCount++;
}

/* Indices already live in the resident pack. Avoid 1 KiB of extra loader
 * heap per icon. Only texture stitch and resource pack changes read them. */
int contentIndexedIcon(const uint16_t *name, const uint8_t *pixels, const uint8_t *colours, int type)
{
    if (!pixels || !colours || (unsigned)type > 2 || (type == 2 && !expanded)) return -1;
    for (int k = 0; k < 256; ++k)
        if (pixels[k] >= 16 || (!type && colours[4*pixels[k]+3] != 255)) return -1;
    return registerIcon(name, pixels, type, 1, colours);
}

int registerStaticIcon(const uint16_t *name, const uint8_t *rgba, int atlasType)
{
    return registerIcon(name, rgba, atlasType, 1, NULL);
}

int registerItemIconEx(const uint16_t *name, const uint8_t *rgba, int atlasType)
{
    return registerIcon(name, rgba, atlasType, 0, NULL);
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
    itemicons_seal(0);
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
    itemicons_seal(0);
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
    if (t < 0 || !px || w < 16 || w > 4096 || w % gridCols() || h != (w / gridCols()) * gridRows(t))
        return;
    int copied = workshopCaptureAtlas(t, px, w, h, gridRows(t), bgra);
    logInfo("Workshop: sampled %d %s for recipes", copied, t ? "items" : "blocks");
    int cw = w / gridCols(), ch = h / gridRows(t);   /* 16 px cells in the default pack; bigger in HD packs */
    int written = 0;
    for (int i = 0; i < iconCount; i++) {
        if (icons[i].type != t)
            continue;
        int x0 = icons[i].cell.col * cw, y0 = icons[i].cell.row * ch;
        for (int y = 0; y < ch; y++)
            for (int x = 0; x < cw; x++) {
                const uint8_t *s = pixelAt(&icons[i], (y * 16 / ch) * 16 + (x * 16 / cw));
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

/* atlas image (w x 17 cells items, w x 34 cells blocks) -> selected grid, new rows transparent */
static void expandImage(void *img, int t)
{
    int w = FIELD(int, img, 0x28), h = FIELD(int, img, 0x2C);
    int rows = t == 0 ? 34 : 17;
    if (w < 16 || w > 4096 || w % 16 || h != (w / 16) * rows)   /* not this atlas in its vanilla size */
        return;
    /* Scale once, before reducing each mip. Neither grid is a multiple of 17. */
    const unsigned int width = (unsigned int)(w / 16) * gridWidth;
    if (width > 4096 || (unsigned int)(w / 16) * gridHeight > 4096) return;
    const unsigned int height = (unsigned int)(w / 16) * gridHeight;
    int **data = (int **)img;
    int *next[10] = {0};
    for (int lvl = 0; lvl < 10; lvl++) {
        if (!data[lvl]) continue;
        unsigned int lw = (unsigned int)(w >> lvl), oldH = (unsigned int)(h >> lvl), newH = height >> lvl;
        const unsigned int stride = width >> lvl;
        if (!lw || !oldH || !stride || !newH) continue;
        int *n = (int *)gameMalloc(stride * newH * 4);
        if (!n) {
            logInfo("atlas expansion: out of memory (level %d)", lvl);
            for (int i = 0; i < lvl; ++i) if (next[i]) gameFree(next[i]);
            return;
        }
        memset(n,0,stride * newH * 4);
        for (unsigned row = 0; row < oldH; ++row)
            memcpy(n + row * stride, data[lvl] + row * lw, lw * 4);
        next[lvl] = n;
    }
    for (int lvl = 0; lvl < 10; ++lvl) {
        if (!next[lvl]) continue;
        gameFree(data[lvl]);
        data[lvl] = next[lvl];
    }
    FIELD(int, img, 0x28) = (int)width;
    FIELD(int, img, 0x2C) = (int)height;
    logInfo("%s atlas image %dx%d -> %dx%d", t ? "items" : "blocks", w, h, (int)width, (int)height);
}

/* The atlas image can come with ready-made mipmap levels ("...MipMapLevelN" files, BufferedImage
 * data[1..]): the game samples those when an icon is drawn small (inventory, distant blocks), so the
 * mod icons go into every level, box-filtered to that level's cell size. (Writing only level 0 made
 * blocks-atlas icons invisible except when drawn large, e.g. a block held in the hand.) */
static void writeIconsToImage(void *img, int t)
{
    int w = FIELD(int, img, 0x28), h = FIELD(int, img, 0x2C);
    if (w < gridCols() || w % gridCols() || h * gridCols() != w * gridRows(t))   /* not this atlas (square cells) */
        return;
    int **data = (int **)img;
    int levels = 0;
    for (int lvl = 0; lvl < 10; lvl++) {
        int lw = w >> lvl, cs = lw / gridCols();   /* cell size at this level */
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
                            const uint8_t *p = pixelAt(&icons[i], sy * 16 + sx);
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

/* V endpoints use a 544 sprite inset denominator (0.235 texel).
 * Display-list heights must still match the whole image. */
#define V_INSET_MOVT {0xC4, 0xF2, 0x08, 0x40}
#define SPRITE_V_INSET(at) {(at), 4, 0, V_INSET_MOVT, V_INSET_MOVT, V_INSET_MOVT}
/* T32 MOVW/MOVT r0, #immediate encoded in little-endian halfwords. */
#define IMM(op,x) { (op) | (((x) >> 12) & 15), 0xF2 | (((x) >> 9) & 4), (x) & 255, ((x) >> 4) & 0x70 }
/* Halve height and double reciprocal measurements. These normal positive
 * binary32 constants have an unchanged mantissa, including the low word. */
#define SMALL_HI(y) ((y) == 0x4500 ? (y) - 0x80 : (y) + 0x80)
#define HIGH(at,x,y) { (at), 4, 0, IMM(0xC0,x), IMM(0xC0,y), IMM(0xC0,SMALL_HI(y)) }
#define PAIR(at,d,x,y) { (at)-(d), 4, 0, IMM(0x40,x), IMM(0x40,y), IMM(0x40,y) }, HIGH(at,(x)>>16,(y)>>16)
#define LIST(off) (OFF_ITEMRENDERER_BUILDLISTS + (off))
/* The column pitch is 1/16, 1/32 or 1/64. Keep the 1/16 *geometry* step of the extruded
 * item lists. Only the sampling step and the two texel centres change. */
#define UPATCH(at,old,mid,wide,rd) { (at), 4, 1, {0x5f,0xf0,old,rd}, {0x5f,0xf0,wide,rd}, {0x5f,0xf0,mid,rd} }
#define UCELL(at,rd) UPATCH(at,0x76,0x74,0x72,rd)
#define UWIDE(at) UPATCH(at,0x87,0x88,0x89,0x40)
#define UTEXEL(at,rd) UPATCH(at,0x6e,0x6c,0x6a,rd)
#define UHALF(at) UPATCH(at,0x6c,0x6a,0x68,0x50)
#define U15(at) { (at), 4, 1, IMM(0xC0,0x3d70), IMM(0xC0,0x3c70), IMM(0xC0,0x3cf0) }
static const struct { uint32_t off; uint8_t len, horizontal, expect[4], with[4], small[4]; } gridPatches[] = {
    UCELL(OFF_TEXTUREATLAS_ADDICON + 0x68,0x50),
    UWIDE(OFF_TEXTUREATLAS_ADDICON + 0x80),
    UCELL(OFF_TEXTUREATLAS_ADDICONWITHNAME + 0x6C,0x50),
    UWIDE(OFF_TEXTUREATLAS_ADDICONWITHNAME + 0x84),
    UCELL(OFF_TEXTUREATLAS_ADDICONSIZE + 0x72,0x50),
    UWIDE(OFF_TEXTUREATLAS_ADDICONSIZE + 0x86),
    UTEXEL(LIST(0x1D2),0x50), UHALF(LIST(0x1DE)),
    UTEXEL(LIST(0xAB6),0x50), UHALF(LIST(0xAC2)),
    UCELL(LIST(0x990),0x50), UCELL(LIST(0xA02),0x51),
    UCELL(LIST(0xE3C),0x51), UCELL(LIST(0xE86),0x50),
    UCELL(LIST(0xEB6),0x50), UCELL(LIST(0xF28),0x51),
    UCELL(LIST(0xF60),0x51), UCELL(LIST(0xF86),0x51),
    U15(LIST(0xF9E)), U15(LIST(0xFBE)),
    UTEXEL(LIST(0x1032),0x51), UTEXEL(LIST(0x1058),0x51),
    UCELL(LIST(0x10B2),0x51), UCELL(LIST(0x10D8),0x51),
    UCELL(LIST(0x114C),0x51), UCELL(LIST(0x1172),0x51),
    /* the 'cbz single' in each addIcon variant -> NOP: all icons use the blocks grid constants */
    {OFF_TEXTUREATLAS_ADDICON + 0x2A, 2, 0, {0x51, 0xB1}, {0x00, 0xBF}, {0x00, 0xBF}},
    {OFF_TEXTUREATLAS_ADDICONWITHNAME + 0x30, 2, 0, {0x50, 0xB1}, {0x00, 0xBF}, {0x00, 0xBF}},
    {OFF_TEXTUREATLAS_ADDICONSIZE + 0x34, 2, 0, {0x50, 0xB1}, {0x00, 0xBF}, {0x00, 0xBF}},
    /* Exact binary32 constants. Only change the two instructions which
     * load r0. On the GUI path unrelated code separates them by 8 bytes.
     * +190 items, +9D4 inventory quad, +A74 blocks, +E30 block cube. */
    PAIR(OFF_TEXTUREATLAS_ADDICON + 0x30, 4, 0x3CF0F0F1u, 0x3C000000u),  /* cell */
    SPRITE_V_INSET(OFF_TEXTUREATLAS_ADDICON + 0x3A),
    PAIR(OFF_TEXTUREATLAS_ADDICONWITHNAME + 0x36, 4, 0x3CF0F0F1u, 0x3C000000u),  /* cell */
    SPRITE_V_INSET(OFF_TEXTUREATLAS_ADDICONWITHNAME + 0x40),
    PAIR(OFF_TEXTUREATLAS_ADDICONSIZE + 0x3A, 4, 0x3CF0F0F1u, 0x3C000000u),  /* cell */
    SPRITE_V_INSET(OFF_TEXTUREATLAS_ADDICONSIZE + 0x44),
    HIGH(LIST(0x190), 0x4388, 0x4500),   /* height = 2048 */
    PAIR(LIST(0x1A4), 4, 0x3AF0F0F1u, 0x39800000u),  /* half texel */
    PAIR(LIST(0x9D4), 12, 0x3D70F0F1u, 0x3C000000u),  /* cell */
    PAIR(LIST(0x9F6), 12, 0x3D70F0F1u, 0x3C000000u),  /* cell */
    HIGH(LIST(0xA74), 0x4408, 0x4500),   /* height = 2048 */
    PAIR(LIST(0xA88), 4, 0x3A70F0F1u, 0x39800000u),  /* half texel */
    PAIR(LIST(0xE30), 12, 0x3CF0F0F1u, 0x3C000000u),  /* cell */
    PAIR(LIST(0xE56), 12, 0x3CF0F0F1u, 0x3C000000u),  /* cell */
    PAIR(LIST(0xEFA), 12, 0x3CF0F0F1u, 0x3C000000u),  /* cell */
    PAIR(LIST(0xF1C), 12, 0x3CF0F0F1u, 0x3C000000u),  /* cell */
    PAIR(LIST(0xF54), 12, 0x3CF0F0F1u, 0x3C000000u),  /* cell */
    PAIR(LIST(0xF7A), 12, 0x3CF0F0F1u, 0x3C000000u),  /* cell */
    PAIR(LIST(0x1026), 12, 0x3CF0F0F1u, 0x3C000000u),  /* cell */
    PAIR(LIST(0x104C), 12, 0x3CF0F0F1u, 0x3C000000u),  /* cell */
    PAIR(LIST(0x10A6), 12, 0x3CF0F0F1u, 0x3C000000u),  /* cell */
    PAIR(LIST(0x10CC), 12, 0x3CF0F0F1u, 0x3C000000u),  /* cell */
    PAIR(LIST(0x1084), 12, 0x3CE1E1E2u, 0x3BF00000u),  /* 15 texels */
    PAIR(LIST(0x10F2), 12, 0x3CE1E1E2u, 0x3BF00000u),  /* 15 texels */
    PAIR(LIST(0x1140), 12, 0x3AF0F0F1u, 0x3A000000u),  /* texel */
    PAIR(LIST(0x1166), 12, 0x3AF0F0F1u, 0x3A000000u),  /* texel */
};
#undef U15
#undef UHALF
#undef UTEXEL
#undef UWIDE
#undef UCELL
#undef UPATCH
#undef SPRITE_V_INSET
#undef V_INSET_MOVT
#undef LIST
#undef PAIR
#undef HIGH
#undef SMALL_HI
#undef IMM
#define NPATCH (sizeof(gridPatches) / sizeof(gridPatches[0]))

static const uint8_t *gridBytes(unsigned i)
{
    if (gridPatches[i].horizontal) {
        if (gridWidth == 16) return gridPatches[i].expect;
        return gridWidth == 32 ? gridPatches[i].small : gridPatches[i].with;
    }
    return gridHeight == SMALL_ROWS ? gridPatches[i].small : gridPatches[i].with;
}
static SceUID patchUids[NPATCH];

static int gridPending;

static int supportsGrid(void)
{
    for (unsigned i = 0; i < NPATCH; i++) {
        uint8_t *code;
        if (module_get_offset(info.modid, 0, gridPatches[i].off, &code) < 0 ||
            memcmp(code, gridPatches[i].expect, gridPatches[i].len) != 0) {
            logInfo("atlas expansion: unexpected code at %06X, not patching", (unsigned)gridPatches[i].off);
            return 0;
        }
    }
    return 1;
}

static void prepareAtlas(void)
{
    for (unsigned i = 0; i < NPATCH; i++) patchUids[i] = -1;
    if (!supportsGrid() ||
        module_get_offset(info.modid, 0, GAME_MALLOC_STUB, &gameMalloc) < 0 ||
        module_get_offset(info.modid, 0, GAME_FREE_STUB, &gameFree) < 0) return;
    expanded = gridPending = 1;
}

static void restoreGrid(void)
{
    for (unsigned i = 0; i < NPATCH; i++)
        if (patchUids[i] >= 0) {
            taiInjectRelease(patchUids[i]);
            patchUids[i] = -1;
        }
}

/* Game startup and the first stitch both run on the main thread. A
 * stitch before the final item callback conservatively takes both full
 * sheets. Recheck all sites now that other mods have installed hooks. */
void itemicons_seal(int registered)
{
    if (!gridPending) return;
    gridPending = 0;
    if (!supportsGrid()) goto failed;
    if (registered) fitGrid();
    for (unsigned i = 0; i < NPATCH; i++) {
        const uint8_t *bytes = gridBytes(i);
        if (!memcmp(gridPatches[i].expect, bytes, gridPatches[i].len)) continue;
        patchUids[i] = taiInjectData(info.modid, 0, gridPatches[i].off, bytes, gridPatches[i].len);
        if (patchUids[i] < 0) {
            logInfo("atlas expansion: inject failed %08X", (unsigned)patchUids[i]);
            goto failed;
        }
    }
    logInfo("atlas expansion active (%d x %d grid): %d free item cells, %d free blocks cells",
            gridWidth, gridHeight, contentIconRoom(1), contentIconRoom(0));
    return;
failed:
    restoreGrid();
    expanded = 0;
    /* Never write expanded coordinates into vanilla image buffers. */
    iconCount = usedCells[0] = usedCells[1] = clearCells = 0;
    memset(nameHeads, 0, sizeof nameHeads);
    logInfo("atlas expansion cancelled, restored original dimensions");
}

void itemicons_unhook(void)
{
    restoreGrid();
    releaseNames();
}

void itemicons_hooks(void)
{
    prepareAtlas();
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
