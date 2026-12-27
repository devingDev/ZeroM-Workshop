#ifndef MODTEXTURES_H
#define MODTEXTURES_H
/* Game images and worn-armour textures for mods (see modtextures.c, mod API v6). */
#include <stdint.h>

int registerImage(const uint16_t *path, const uint8_t *rgba, int w, int h);
int registerArmorModel(void *armorItem, const uint16_t *modelName);
void *modtextures_image(const void *nameStr);   /* from the getImageResource hooks */
void modtextures_hooks(void);                   /* from setupHooks */

#endif
