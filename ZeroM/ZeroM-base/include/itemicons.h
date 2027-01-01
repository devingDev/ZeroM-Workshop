#ifndef ITEMICONS_H
#define ITEMICONS_H
/* Custom 16x16 item icons for mods (see itemicons.c). */
#include <stdint.h>

/* name: 16-bit string (the item's icon name); rgba: 16*16*4 bytes, R,G,B,A per pixel.
 * Returns the icon slot or -1. */
int registerItemIcon(const uint16_t *name, const uint8_t *rgba);
/* atlasType: 1 = items atlas (6 free cells), 0 = blocks atlas (2 free cells; the item's
 * getIconType() must return 0). Returns the icon slot or -1. */
int registerItemIconEx(const uint16_t *name, const uint8_t *rgba, int atlasType);
/* Borrow immutable pixels from a resident mod until its hooks are detached. */
int registerStaticIcon(const uint16_t *name, const uint8_t *rgba, int atlasType);
int workshopCaptureAtlas(int items, const uint8_t *pixels, int w, int h, int rows, int bgra);
void *game_malloc(unsigned size);
void game_free(void *ptr);
void itemicons_seal(int registered);
void itemicons_hooks(void);   /* from setupHooks */
void itemicons_unhook(void);  /* from unhook: atlas code patches */

#endif
