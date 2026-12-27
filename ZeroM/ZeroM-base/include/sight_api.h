#ifndef SIGHT_API_H
#define SIGHT_API_H
#ifdef __cplusplus
extern "C" {
#endif
void sight_hooks(void);
void sight_leave(void);                                             /* the local player is gone */
void sight_changed(int x0, int y0, int z0, int x1, int y1, int z1); /* blocks changed, any thread */
/* Once per frame on the game thread, before sight_sees. x, y, z = the camera. 0 = everything counts as seen. */
int sight_look(void *player, void *level, int dimension, double x, double y, double z);
int sight_sees(int cx, int cy, int cz);                             /* section numbers: blocks / 16 */
int sight_sees_box(const double *box);                               /* min x, y, z, max x, y, z; at most 16 blocks wide */
void sight_rest(void);                                              /* everything counts as seen until the next look */
int sight_report(char *out, int cap);
#ifdef __cplusplus
}
#endif
#endif
