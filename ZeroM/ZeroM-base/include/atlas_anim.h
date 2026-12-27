#ifndef ATLAS_ANIM_H
#define ATLAS_ANIM_H
#ifdef __cplusplus
extern "C" {
#endif
void atlas_anim_hooks(void);
/* "on" or "off" (the game's full uploads) until the restart, "check" compares the pixels. Returns the length written, -1 for a bad mode. */
int atlas_anim_command(const char *mode, char *out, int cap);
#ifdef __cplusplus
}
#endif
#endif
