#pragma once
#include <stdint.h>

/* Private to Workshop's compiled recipe tables. They address materials with
 * compact symbols so that recipes, quest icons and process ranges are still
 * constant expressions. The engine, saves and public mod APIs use allocated
 * numbers. This table is frozen at boot and does not contain any game objects.
 * Ordinary third-party modules should use kit::pack and zerom_native.h. */
#define WORKSHOP_IDS_SERVICE "workshop.symbols.v1"
enum { WS_ITEM_RANGE = 2400, WS_BLOCK_RANGE = 672 };
typedef struct WorkshopIds {
    uint16_t items[WS_ITEM_RANGE], itemSymbols[WS_ITEM_RANGE];
    uint16_t blocks[WS_BLOCK_RANGE], blockSymbols[WS_BLOCK_RANGE];
} WorkshopIds;

static inline int wsNumber(const uint16_t *table, int n, unsigned size)
{
    return (unsigned)n < size ? table[n] : n;
}
static inline int wsState(const uint16_t *table, int state)
{
    if ((unsigned)state >= WS_BLOCK_RANGE*16u) return state;
    return (table[state >> 4] << 4) | (state & 15);
}

#ifdef __cplusplus
namespace wsids {
#ifdef ZEROM_WORKSHOP_RUNTIME
// Like zitems::zm, set once per translation unit in zitems::init.
static const WorkshopIds *numbers;
static inline int gameItem(int n) { return wsNumber(numbers->items,n,WS_ITEM_RANGE); }
static inline int localItem(int n) { return wsNumber(numbers->itemSymbols,n,WS_ITEM_RANGE); }
static inline int gameBlock(int n) { return wsNumber(numbers->blocks,n,WS_BLOCK_RANGE); }
static inline int localBlock(int n) { return wsNumber(numbers->blockSymbols,n,WS_BLOCK_RANGE); }
static inline int gameState(int code) { return wsState(numbers->blocks,code); }
static inline int localState(int code) { return wsState(numbers->blockSymbols,code); }
#else
// Standalone SDK users and pure gameplay tests already use game numbers.
static inline int gameItem(int n) {return n;}
static inline int localItem(int n) {return n;}
static inline int gameBlock(int n) {return n;}
static inline int localBlock(int n) {return n;}
static inline int gameState(int n) {return n;}
static inline int localState(int n) {return n;}
#endif
} // namespace wsids
#endif
