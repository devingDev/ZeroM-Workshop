// Compile the live loader tables and startup registration blocks, including
// their loops. Only game objects and SDK functions are stand-ins on the PC.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <atomic>
#include <thread>
#include "../include/offsets_50974E2C.h"

namespace loader {
static void makeString(void *, const uint16_t *) {}
static void (*wstrCtor)(void *, const uint16_t *) = makeString;
static bool failAllocation;
static void *testAllocate(size_t bytes) { return failAllocation ? nullptr : std::malloc(bytes); }
#define malloc testAllocate
#define logInfo(...) ((void)0)
#include "loader_tables.inc"
#undef logInfo
#undef malloc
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
    const uint8_t pitch[] = {0xC3, 0xF6, 0x70, 0x40}; // 1/68
    const uint8_t height[] = {0xC4, 0xF2, 0x88, 0x40}; // 1088
    auto check = [](uint32_t off, const uint8_t *bytes, bool verifyOnly) {
        int matches = 0;
        for (const auto &p : loader::gridPatches) if (p.off == off) {
            assert(p.len == 4 && !std::memcmp(p.with, bytes, 4));
            assert((std::memcmp(p.expect, p.with, 4) == 0) == verifyOnly);
            ++matches;
        }
        assert(matches == 1);
    };
    const uint32_t rows[] = {OFF_TEXTUREATLAS_ADDICON + 0x30, OFF_TEXTUREATLAS_ADDICONWITHNAME + 0x36,
                             OFF_TEXTUREATLAS_ADDICONSIZE + 0x3A};
    for (auto off : rows) {
        check(off, pitch, false);
        check(off + 0xA, inset, true);
    }
    check(OFF_ITEMRENDERER_BUILDLISTS + 0x190, height, false);
    check(OFF_ITEMRENDERER_BUILDLISTS + 0xA74, height, false);
    std::puts("PASS  native sprite edge inset in all 3 paths, 68 rows and 1088px display lists");
}

int main()
{
    checkAtlasPatches();
    loader::expanded = 1; // supported v1.84 atlas expansion, as in the pack
    Registry api;
    checkPack(api);
    stressStrings();
    using namespace loader;
    int borrowed = 0;
    for (int i = 0; i < iconCount; ++i)
        if (!icons[i].owned) ++borrowed;
    // No two pictures share a cell, and nothing sits right above a see-through one.
    int plants = 0;
    for (int i = 0; i < iconCount; ++i) for (int j = 0; j < iconCount; ++j) {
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
    std::printf("PASS  %d static Workshop icons shared, both wands, legacy copies, allocation failures, reuse and image bounds\n", packIcons);
}
