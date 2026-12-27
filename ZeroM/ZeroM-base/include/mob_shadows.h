#ifndef MOB_SHADOWS_H
#define MOB_SHADOWS_H
#ifdef __cplusplus
extern "C" {
#endif
void mob_shadows_hooks(void);
/* "on" or "off" (one draw for each mob, as in the original) until the restart. Returns the length written, -1 for a bad mode. */
int mob_shadows_command(const char *mode, char *out, int cap);
#ifdef __cplusplus
}
#endif
#endif
