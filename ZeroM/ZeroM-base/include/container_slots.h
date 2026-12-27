#ifndef CONTAINER_SLOTS_H
#define CONTAINER_SLOTS_H
#ifdef __cplusplus
extern "C" {
#endif
void container_slots_hooks(void);
/* "on" or "off" (the game's own code). Not while a container is open. Returns the length written, -1 for a bad mode. */
int container_slots_command(const char *mode, char *out, int cap);
#ifdef __cplusplus
}
#endif
#endif
