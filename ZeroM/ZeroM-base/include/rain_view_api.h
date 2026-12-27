#ifndef RAIN_VIEW_API_H
#define RAIN_VIEW_API_H
#ifdef __cplusplus
extern "C" {
#endif
void rain_view_hooks(void);
void rain_view_look(void *culler);   /* once per frame, from the land pass (terrain.cpp) */
/* "on" or "off" until the restart. Returns the length written, -1 for a bad mode. */
int rain_view_command(const char *mode, char *out, int cap);
#ifdef __cplusplus
}
#endif
#endif
