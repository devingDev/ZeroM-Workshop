#pragma once
#include <stdint.h>
// EU 1.84. This only sizes the native block and state registries.
// Inventory numbers from block 332 onward require an independent pairing.
enum { CONTENT_NATIVE = 319, CONTENT_STUDIO_END = 630, CONTENT_END = 672 };
int contentEnableFamilies(void);
int contentFamilyLimit(void);
void contentUndo(void);
int contentIconRoom(int atlas);
int contentIndexedIcon(const uint16_t *name, const uint8_t *pixels,
                       const uint8_t *colours, int atlas);
