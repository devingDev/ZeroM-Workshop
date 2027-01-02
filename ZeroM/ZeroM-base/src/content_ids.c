/* The game's global constructors allocate empty registries. On hardware
 * this can run before PluginReload finishes loading. Install a fresh pair
 * from the game's own constructors immediately before RunStaticCtors
 * registers the first block. Never move live objects or copy C++ headers.
 * No per-frame or per-block lookup hooks. */
#include "itemicons.h"
#include "hooks.h"
#include "content_ids.h"

extern uint32_t zeromGameText, zeromGameData;
enum { BASE = 0xB4, STATES = 16 };
typedef struct { uint32_t offset; unsigned reg; } Bound;
static const Bound bounds[] = {
#include "content_limits.inc"
};
// Verify the native allocators, initializers and the original array lengths.
// Leave all four native sizes intact, including on a normal Workshop install.
typedef struct { uint32_t offset, original; } Check;
static const Check checks[] = {
    {0x0D5C98, 0x60B6F45F}, {0x0D5CE0, 0x70C4F644},
    {0x05E95C, 0x42FCF240}, {0x0622F4, 0x72C0F644},
    // The word starting at 0x0622DE straddles a relocated MOVW.
    // Verify its invariant push separately and the body after MOVT.
    {0x05E56C, 0x47F0E92D}, {0x0622E8, 0xF1111C04},
};
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
static SceUID applied[COUNT(bounds)];
static int numApplied, limit;
int contentFamilyLimit(void) { return limit ? limit : CONTENT_NATIVE; }
_Static_assert(CONTENT_END <= 4096, "12-bit block IDs");
_Static_assert(COUNT(bounds) == 273, "Unreviewed block registry manifest");

static uint32_t movw(unsigned reg, unsigned value)
{
    unsigned lo = 0xF240 | ((value >> 1) & 0x400) | (value >> 12);
    unsigned hi = ((value & 0x700) << 4) | (reg << 8) | (value & 255);
    return lo | hi << 16;
}

static int matches(uint32_t offset, uint32_t expected)
{
    const uint8_t *ptr = (const uint8_t *)(zeromGameText + offset);
    if (memcmp(ptr, &expected, sizeof(expected)) == 0) return 1;
    logInfo("Content: incompatible block registry at %06x", (unsigned)offset);
    return 0;
}

static int apply(uint32_t offset, uint32_t value)
{
    SceUID uid = taiInjectData(info.modid, 0, offset, &value, sizeof(value));
    if (uid < 0) {
        logInfo("Content: block registry unavailable at %06x (%08x)", (unsigned)offset, (unsigned)uid);
        return 0;
    }
    applied[numApplied++] = uid;
    return matches(offset, value);
}

void contentUndo(void)
{
    while (numApplied) taiInjectRelease(applied[--numApplied]);
    limit = CONTENT_NATIVE;
}

static int emptyRegistry(uint32_t *table, uint32_t type, unsigned offset, unsigned count)
{
    if (!table || table[0] != zeromGameText + type) return 0;
    for (unsigned i = 0; i < count; ++i)
        if (table[offset/4+i]) return 0;
    return 1;
}

int contentEnableFamilies(void)
{
    if (limit) return limit;
    limit = CONTENT_NATIVE;
    if (!zeromGameText || !zeromGameData) return limit;
    uint32_t **tables = (uint32_t **)(zeromGameData + (0x81DB83D0u - 0x81DA4000u));
    if (!emptyRegistry(tables[0],0xCF7FB4,BASE,CONTENT_NATIVE) ||
        !emptyRegistry(tables[1],0xCF7FF4,4,CONTENT_NATIVE*STATES)) {
        logInfo("Content: expected an empty v1.84 registry pair before block setup");
        return limit;
    }
    if (*(const uint16_t *)(zeromGameText + 0x0622DE) != 0xB510) {
        logInfo("Content: changed state registry constructor");
        return limit;
    }
    for (unsigned i = 0; i < COUNT(checks); ++i)
        if (!matches(checks[i].offset, checks[i].original)) return limit;
    for (unsigned i = 0; i < COUNT(bounds); ++i)
        if (!matches(bounds[i].offset, movw(bounds[i].reg, CONTENT_NATIVE))) return limit;
    enum { BLOCK_BYTES = BASE + 4*CONTENT_END, STATE_BYTES = 4 + 4*CONTENT_END*STATES };
    uint32_t *blocks = game_malloc(BLOCK_BYTES);
    uint32_t *states = game_malloc(STATE_BYTES);
    if (!blocks || !states) {
        logInfo("Content: cannot allocate empty registries");
        goto rollback;
    }
    for (unsigned i = 0; i < COUNT(bounds); ++i)
        if (!apply(bounds[i].offset, movw(bounds[i].reg, CONTENT_END))) goto rollback;
    // The normal constructors clear just the vanilla arrays. Clear the
    // complete allocations first. The game owns both new objects until exit.
    // Leave the original process-lifetime objects untouched in case another
    // add-on observed them. Neither holds a block or block state.
    memset(blocks,0,BLOCK_BYTES);
    memset(states,0,STATE_BYTES);
    typedef void *(*Construct)(void *);
    ((Construct)(zeromGameText + 0x05E56D))(blocks);
    ((Construct)(zeromGameText + 0x0622DF))(states);
    tables[0] = blocks;
    tables[1] = states;
    logInfo("Content: %d families, %d states, %d additional bytes, %d checked sites",
            CONTENT_END, CONTENT_END * STATES, BLOCK_BYTES+STATE_BYTES, numApplied+(int)COUNT(checks)+1);
    limit = CONTENT_END;
    return limit;
rollback:
    contentUndo();
    if (states) game_free(states);
    if (blocks) game_free(blocks);
    return limit;
}
