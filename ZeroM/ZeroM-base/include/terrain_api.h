#ifndef TERRAIN_API_H
#define TERRAIN_API_H
#ifdef __cplusplus
extern "C" {
#endif
void terrain_hooks(void);
void terrain_leave(void);     /* the local player is gone: the next land is new */
/* "on", "off" or "auto" (the Extras switch). Returns the length written, -1 for a bad mode. */
int terrain_command(const char *mode, char *out, int cap);
#ifdef __cplusplus
}
#endif
#endif
