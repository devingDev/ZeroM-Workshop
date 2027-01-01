// Compile the live loader tables and startup registration blocks, including
// their loops. Only game objects and SDK functions are stand-ins on the PC.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <atomic>
#include <thread>
#include <initializer_list>
#include "../include/offsets_50974E2C.h"

namespace loader {
static void makeString(void *, const uint16_t *) {}
static void (*wstrCtor)(void *, const uint16_t *) = makeString;
static bool failAllocation;
static void *testAllocate(size_t bytes) { return failAllocation ? nullptr : std::malloc(bytes); }
static void *game_malloc(unsigned size) { return testAllocate(size); }
static void game_free(void *p) { std::free(p); }
struct HostImage { int *levels[10]; int width, height; };
static int imageBudget;
static void *gameMalloc(unsigned n) { return imageBudget ? (--imageBudget, testAllocate(n)) : nullptr; }
static void gameFree(void *p) { std::free(p); }
#define FIELD(T,obj,offset) (((HostImage *)(obj))->offset)
#define malloc testAllocate
#define logInfo(...) ((void)0)
#include "loader_tables.inc"
#undef logInfo
#undef malloc
#undef FIELD
}
#include "ZeroM-base/tests/registry_strings.inc"

static void *ourItem(int id)
{
    static int items[2255];
    assert(id > 0 && id < 2255);
    return items + id;
}
static bool fits(const uint16_t *s, int capacity)
{
    if (!s || !*s) return false;
    while (capacity-- > 0)
        if (!*s++) return true;
    return false;
}

// An intentional replacement works during a reload. A replacement during
// cold start means two entries share a name or ID and one would disappear.
struct Registry {
    const char *owner;
    const int apiVersion = 9;
    int check(bool ok, const char *what, int slot)
    {
        if (!ok) {
            std::fprintf(stderr, "%s: %s registration %d failed (invalid, duplicate or out of room)\n",
                         owner, what, slot + 1);
            std::exit(1);
        }
        return slot;
    }
    int registerString(uint32_t id, const uint16_t *text)
    {
        int n = loader::stringCount;
        check(fits(text, MAX_STRING_LEN) && loader::registerString(id, text) == 0 &&
              loader::stringCount == n + 1, "string", n);
        rememberString(n, id, text);
        return 0;
    }
    int registerItemIconEx(const uint16_t *name, const uint8_t *pixels, int type)
    {
        int n = loader::iconCount;
        return check(fits(name, NAME_LEN) && loader::registerItemIconEx(name, pixels, type) == n,
                     "icon", n);
    }
    int registerStaticIcon(const uint16_t *name, const uint8_t *pixels, int type)
    {
        int n = loader::iconCount;
        return check(fits(name, NAME_LEN) && loader::registerStaticIcon(name, pixels, type) == n &&
                     loader::icons[n].rgba == pixels && !loader::icons[n].owned, "static icon", n);
    }
    int registerItemIcon(const uint16_t *name, const uint8_t *pixels)
    {
        return registerItemIconEx(name, pixels, 1);
    }
    template<size_t N>
    int registerImage(const uint16_t *path, const uint8_t (&pixels)[N], int w, int h)
    {
        int n = loader::imageCount;
        return check(fits(path, PATH_LEN) && w > 0 && h > 0 && size_t(w) * h * 4 == N &&
                     loader::registerImage(path, pixels, w, h) == n, "image", n);
    }
    int registerArmorModel(void *item, const uint16_t *name)
    {
        int n = loader::armorCount;
        return check(loader::registerArmorModel(item, name) == n, "armour", n);
    }
};

static int packIcons;
static void report(const char *group)
{
    using namespace loader;
    checkStrings(group);
    if (!std::strcmp(group,"Workshop")) {
        // Every pack icon must be borrowed from its module, without a second heap copy.
        packIcons = iconCount;
        for (int i = 0; i < packIcons; ++i) assert(!icons[i].owned);
    }
    std::printf("PASS  %s free: icons %d/%d (%d block, %d item used), strings %d/%d, "
                "armour %d/%d, images %d/%d, pixel bytes %d/%d\n",
                group, MAX_ICONS - iconCount, MAX_ICONS, usedCells[0], usedCells[1],
                MAX_STRINGS - stringCount, MAX_STRINGS, MAX_ARMOR - armorCount, MAX_ARMOR,
                MAX_IMAGES - imageCount, MAX_IMAGES, (POOL_WORDS - poolUsed) * 4, POOL_WORDS * 4);
}
// The extracted Pipez registration block publishes whether both Sink
// sprites were available before installing its top-face texture override.
namespace pipez { static bool sinkTopReady; }
#include "mod_registrations.inc"

// On 1.84 the sprite's V guard and the display-list height look like the
// same constant. Changing both to 1088 draws wool above a torch.
static void checkAtlasPatches()
{
    const uint8_t inset[] = {0xC4, 0xF2, 0x08, 0x40}; // 544
    const uint8_t pitch[] = {0xC3, 0xF6, 0x00, 0x40}; // 1/128 (high)
    const uint8_t frac[] = {0x40, 0xF2, 0x00, 0x00}; // 1/128 (low)
    const uint8_t height[] = {0xC4, 0xF2, 0x00, 0x50}; // 2048
    const uint8_t halfPitch[] = {0xC3, 0xF6, 0x80, 0x40}; // 1/64
    const uint8_t halfHeight[] = {0xC4, 0xF2, 0x80, 0x40}; // 1024
    auto check = [](uint32_t off, const uint8_t *bytes, const uint8_t *small, bool verifyOnly) {
        int matches = 0;
        for (const auto &p : loader::gridPatches) if (p.off == off) {
            assert(p.len == 4 && !std::memcmp(p.with, bytes, 4));
            assert((std::memcmp(p.expect, p.with, 4) == 0) == verifyOnly);
            assert(!std::memcmp(p.small,small,4));
            ++matches;
        }
        assert(matches == 1);
    };
    const uint32_t rows[] = {OFF_TEXTUREATLAS_ADDICON + 0x30, OFF_TEXTUREATLAS_ADDICONWITHNAME + 0x36,
                             OFF_TEXTUREATLAS_ADDICONSIZE + 0x3A};
    for (auto off : rows) {
        check(off - 4, frac, frac, false);
        check(off, pitch, halfPitch, false);
        check(off + 0xA, inset, inset, true);
    }
    check(OFF_ITEMRENDERER_BUILDLISTS + 0x190, height, halfHeight, false);
    check(OFF_ITEMRENDERER_BUILDLISTS + 0xA74, height, halfHeight, false);
    using namespace loader;
    for (int cols : {16,32,64}) {
        gridWidth=cols;
        int changed=0, horizontal=0;
        for (int i=0;i<int(NPATCH);++i) {
            const auto &patch=gridPatches[i];
            if (!patch.horizontal) continue;
            ++horizontal;
            const auto *bytes=gridBytes(i);
            assert(bytes==(cols==16 ? patch.expect : cols==32 ? patch.small : patch.with));
            if (std::memcmp(bytes,patch.expect,patch.len)) ++changed;
            if (patch.off==OFF_TEXTUREATLAS_ADDICON+0x68) assert(bytes[2]==(cols==16?0x76:cols==32?0x74:0x72));
            if (patch.off==OFF_TEXTUREATLAS_ADDICON+0x80) assert(bytes[2]==(cols==16?0x87:cols==32?0x88:0x89));
            if (patch.off==OFF_ITEMRENDERER_BUILDLISTS+0xF9E) {
                assert(bytes[2]==(cols==32?0xf0:0x70));
                assert(bytes[3]==(cols==16?0x50:0x40));
            }
        }
        assert(horizontal==26 && changed==(cols==16 ? 0 : 26));
    }
    std::puts("PASS  calibrated sprite edge inset in all 3 paths, 64 and 128 rows, both display-list heights");
}

// A failed group of mip allocations must leave the entire source intact.
static void checkResize()
{
    using namespace loader;
    for (int cols : {16,32,64}) for (int rows : {SMALL_ROWS,FULL_ROWS}) for (int type : {0,1}) {
        gridWidth = cols;
        gridHeight = rows;
        for (int fail = 0; fail <= 5; ++fail) {
            HostImage im{{},256,type ? 272 : 544};
            int original = im.height;
            int *saved[5];
            for (int i = 0; i < 5; ++i) {
                size_t n = size_t(im.width >> i) * (im.height >> i);
                saved[i] = im.levels[i] = static_cast<int *>(std::malloc(4*n));
                assert(saved[i]);
                for (size_t j = 0; j < n; ++j) saved[i][j] = int(j+1);
            }
            imageBudget = fail;
            expandImage(&im,type);
            assert(im.height == (fail == 5 ? rows * 16 : original));
            assert(im.width == (fail == 5 ? 16*cols : 256));
            for (int i = 0; i < 5; ++i) {
                if (fail < 5) assert(saved[i] == im.levels[i]);
                const int oldWidth=256 >> i, oldHeight=original >> i, stride=im.width >> i;
                for (int y=0;y<(im.height >> i);++y)
                    for (int x=0;x<stride;++x) {
                        const int expected = (x<oldWidth && y<oldHeight) ? 1+y*oldWidth+x : 0;
                        assert(im.levels[i][y*stride+x] == expected);
                    }
                std::free(im.levels[i]);
            }
            assert(!imageBudget);
        }
    }
    std::puts("PASS  6 grids x 2 atlases, allocation rollback at every mip, exact RGBA copy and padding");
}

static void checkFullNames()
{
    using namespace loader;
    releaseNames();
    gridHeight = FULL_ROWS;
    gridWidth = MAX_COLS;
    std::memset(icons,0,sizeof icons);
    std::memset(nameHeads,0,sizeof nameHeads);
    usedCells[0] = usedCells[1] = clearCells = iconCount = 0;
    uint8_t pixels[ICON_BYTES]{};
    uint16_t name[NAME_LEN]{};
    assert(registerStaticIcon(name,pixels,1) == -1);
    for (auto &c : name) c = 'X';
    assert(registerStaticIcon(name,pixels,1) == -1);
    name[NAME_LEN - 1] = 0;
    failAllocation = true;
    assert(registerStaticIcon(name,pixels,1) == -1 && iconCount == 0 && !names);
    failAllocation = false;
    for (int pass = 0; pass < 2; ++pass) {
        // All keys hash to bucket zero, even with the same stack buffer.
        for (unsigned i = 1; i <= MAX_ICONS; ++i) {
            name[0] = i;
            name[1] = NAME_BUCKETS | (((2166136261u ^ i) * 16777619u) & (NAME_BUCKETS - 1));
            for (int j = 2; j < NAME_LEN-1; ++j) name[j] = NAME_BUCKETS;
            assert(registerStaticIcon(name,pixels,1) == int(i)-1);
        }
        assert(nameHeads[0] == MAX_ICONS && iconCount == MAX_ICONS);
        assert(!fitGrid());
    }
    assert(!contentIconRoom(0) && !contentIconRoom(1));
    releaseNames();
    std::printf("PASS  %d colliding icon names, maximum length, replacements at capacity and failed allocations\n", MAX_ICONS);
}

int main()
{
    checkAtlasPatches();
    checkResize();
    loader::expanded = 1; // supported v1.84 atlas expansion, as in the pack
    Registry api;
    checkPack(api);
    stressStrings();
    using namespace loader;
    int borrowed = 0;
    for (int i = 0; i < iconCount; ++i)
        if (!icons[i].owned) ++borrowed;
    assert(gridHeight == FULL_ROWS && gridWidth == MAX_COLS);
    const int items = usedCells[1], blocks = usedCells[0];
    for (int cols : {16,32,64}) for (int rows : {SMALL_ROWS,FULL_ROWS}) {
        usedCells[1] = 6 + (rows-17)*cols;
        usedCells[0] = 2 + (rows-34-2*((clearCells+cols-1)/cols))*cols;
        assert(fitsGrid(cols,rows));
        ++usedCells[1];
        assert(!fitsGrid(cols,rows));
        --usedCells[1];
        ++usedCells[0];
        assert(!fitsGrid(cols,rows));
    }
    usedCells[0] = blocks;
    usedCells[1] = items;
    assert(fitGrid() && !fitGrid() && gridHeight==SMALL_ROWS && gridWidth==16);
    // No two pictures share a cell, and nothing sits right above a see-through one.
    int plants = 0;
    for (int i = 0; i < iconCount; ++i) for (int j = 0; j < iconCount; ++j) {
        assert((unsigned)icons[i].cell.row < SMALL_ROWS && (unsigned)icons[i].cell.col < unsigned(gridWidth));
        if (i == j || icons[i].type != icons[j].type || icons[i].cell.col != icons[j].cell.col) continue;
        assert(icons[i].cell.row != icons[j].cell.row);
        if (icons[i].type == 0 && clearTop(icons[i].rgba)) assert(icons[j].cell.row != icons[i].cell.row - 1);
    }
    for (int i = 0; i < iconCount; ++i) plants += icons[i].type == 0 && clearTop(icons[i].rgba);
    assert(plants == clearCells && plants >= 64 && clearFrom(clearCells) > freeCell(0,usedCells[0] - 1).row);
    assert(pipez::sinkTopReady && packIcons >= 585 && borrowed == packIcons);
    int wands = 0;
    for (int i = 0; i < packIcons; ++i) {
        if (icons[i].rgba == pipez::ZEROM_WAND) wands |= 1;
        if (icons[i].rgba == pipez::ZEROM_WAND_STONE) wands |= 2;
    }
    assert(wands == 3);
    const uint16_t name[] = {'q','a',0};
    uint8_t tmp[ICON_BYTES] = {17}, replacement[ICON_BYTES] = {23};
    int index = iconCount, n = usedCells[0] + clearCells;
    failAllocation = true;
    assert(registerItemIconEx(name, tmp, 0) == -1 && iconCount == index && usedCells[0] + clearCells == n);
    assert(registerImage(name, tmp, 1, 1) == -1);
    assert(registerStaticIcon(name, tmp, 0) == index && icons[index].rgba == tmp);
    assert(registerItemIconEx(name, replacement, 0) == -1 && icons[index].rgba == tmp);
    failAllocation = false;
    assert(registerItemIconEx(name, replacement, 0) == index);
    replacement[0] = 29;
    assert(icons[index].rgba[0] == 23);
    assert(registerStaticIcon(name, tmp, 0) == index && icons[index].rgba == tmp);
    assert(registerItemIconEx(name, replacement, 0) == index && icons[index].rgba[0] == 29);
    assert(iconCount == index + 1 && usedCells[0] + clearCells == n + 1);
    assert(registerImage(name, tmp, INT32_MAX, 2) == -1);
    int slot = registerImage(name, tmp, 1, 1), words = poolUsed;
    assert(slot >= 0 && images[slot].argb[0] == 0x00110000);
    assert(registerImage(name, replacement, 1, 1) == slot && poolUsed == words);
    assert(images[slot].argb[0] == 0x001d0000);
    for (int i = 0; i < imageCount; ++i) std::free(images[i].argb);
    for (int i = 0; i < iconCount; ++i) std::free(icons[i].owned);
    checkFullNames();
    std::printf("PASS  %d static Workshop icons shared, both wands, legacy copies, allocation failures, reuse and image bounds\n", packIcons);
}
