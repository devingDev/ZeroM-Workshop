#pragma once
#include "zerom_blocks.h"

namespace pipez {
// A Sink supplies water, but is neither a pipe nor an actual water block.
// In particular it cannot replace the clear interior of a reactor shell.
enum { SINK = 7 };
// Storage blocks are 8 to 13. Data 15 is the Waystone, which joins nothing.
static inline bool storageBlock(int data) { return data >= 8 && data <= 13; }
static inline bool renewableWater(int code)
{
    return code == (8 << 4) || code == (9 << 4) || code == ((ZM_BLOCK_PIPEZ << 4) | SINK);
}
}
