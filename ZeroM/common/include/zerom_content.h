#pragma once
#include <stdint.h>

// Register callbacks from start(). Request extra block families only in
// beforeItems, on the game thread before vanilla registers any blocks.
// The return value is an exclusive bound. Check actual IDs after items.
#define ZEROM_CONTENT_SERVICE "zerom.content.v2"
typedef struct ZeroMContent {
    uint32_t version, bytes;
    int (*enableFamilies)(void);
    // The final item pass runs after ordinary onItemsReady callbacks.
    int (*afterItems)(void (*fn)(void *), void *arg);
    // -1 for the combined registration budget, 0 for opaque block cells,
    // 1 for item cells, 2 for transparent crop cells with a guard row.
    // Remaining registrations
    // depend on both table size and atlas space. No implicit reservation.
    int (*iconRoom)(int atlas);
    // Borrow immutable bytes until unload. pixels is 256 palette indices,
    // colours is a contiguous [16][4] RGBA palette. Atlas 0 must be opaque.
    // Use atlas 2 for plant sprites when zerom.crops.v1 is present.
    int (*indexedIcon)(const uint16_t *name, const uint8_t *pixels,
                       const uint8_t *colours, int atlas);
    // Temporary data for large packs. Allocate only at startup, check for
    // NULL and return every allocation before unload. Never free game objects.
    void *(*allocate)(uint32_t bytes);
    void (*release)(void *buffer);
    int (*beforeItems)(void (*fn)(void *), void *arg);
} ZeroMContent;
