#ifndef UNSEEN_MOBS_API_H
#define UNSEEN_MOBS_API_H
#ifdef __cplusplus
extern "C" {
#endif
void unseen_mobs_hooks(void);
/* Around LevelRenderer::renderEntities (mob_shadows.cpp hooks it). */
void unseen_mobs_begin(void *renderer, void *culler);
void unseen_mobs_end(void);
void unseen_mobs_tick(void);    /* once for each tick of the local player */
void unseen_mobs_leave(void);   /* the local player is gone */
/* "on" or "off" until the restart. Returns the length written, -1 for a bad mode. */
int unseen_mobs_command(const char *mode, char *out, int cap);
#ifdef __cplusplus
}
#endif
#endif
