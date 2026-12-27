#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void minimap_local_tick(void *player);                       // client tick, NULL when leaving
void minimap_server_tick(void *player);                      // server tick: home and last death
int minimap_height(void);                                    // 0 when hidden
void minimap_draw(uint32_t *base, int pitch, int width, int height);   // display hook, top right
// "x y z" and "14:05  Forest". 0 when hidden, 2 at night, otherwise 1. Display hook.
int minimap_info(char *where, char *when, int cap);
#ifdef __cplusplus
}
#endif
