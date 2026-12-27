#pragma once
#include <stdint.h>

// One short status line under the block name. The loader asks the owner of
// the block on the server thread, once when the player looks at a new block
// and then every ten ticks. Verify the block at x y z before reading it.
// Return a tone and write at most size - 1 ASCII characters, or return zero.
#define BLOCK_STATUS_MACHINES "workshop.status.v1"
#define BLOCK_STATUS_KITCHEN "kitchen.status.v1"

// The Builder's Wand comes first while it is in the hand. It also needs the
// face, in Direction order, and works for any block.
#define BLOCK_STATUS_WAND "pipez.wand.v1"

enum { BLOCK_STATUS_SIZE = 32 };  // 31 characters fit beside the flight meter
enum BlockTone { STATUS_NONE, STATUS_INFO, STATUS_GOOD, STATUS_WAIT };

typedef int (*BlockStatusFn)(void *level, int x, int y, int z, int code, char *out, int size);
typedef int (*WandStatusFn)(void *player, int x, int y, int z, int face, char *out, int size);
