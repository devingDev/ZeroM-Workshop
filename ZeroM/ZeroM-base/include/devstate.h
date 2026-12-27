#ifndef DEVSTATE_H
#define DEVSTATE_H
/* devstate.cpp: game state as text for the PC (dev state). C linkage. */
#ifdef __cplusplus
extern "C" {
#endif
const char *target_label(void); /* read after devstate_hud() grants the display pass */
int target_details(char *out); /* BLOCK_STATUS_SIZE bytes, returns a BlockTone (0 = none) */
void devstate_describe(void *server); /* server tick */
int devstate_boss_bars(void);
void devstate_on_boss_bars(int count);
const char *zerom_block_name(int code); /* zerom.blockName.v1, immutable or NULL */
int devstate_hud(void);  /* gameplay HUD only, no game menus */
unsigned devstate_browsing(void); /* latest gameplay frame stamp, zero for stale reports or game menus */
int devstate_left(void); /* a game menu is open or the world is gone, not just a hitch */
int devstate_paused(void); /* the pause menu, with nothing on top of it */
int devstate_container(void); /* the only open screen: 1 = bag, 2 = chest, 0 = anything else */
int devstate_item_id(void *item);
/* The display hook already reads a clock for FPS. Reuse that timestamp
 * only during a timed run. A zero return skips the second clock read. */
unsigned devstate_frame(void);
void devstate_drawn(unsigned start, int panel);
void devstate_on_server_tick(void);
/* "perf [ms]" runs on the dev command thread only. */
unsigned devstate_profile_ms(const char *args);
void devstate_profile(char *dst, int capacity, unsigned ms, const volatile int *running);
void devstate_on_ui_layer(void *layer);       /* UILayer::render hook (render thread) */
void devstate_on_local_tick(void *localPlayer); /* MultiplayerLocalPlayer::tick hook */
/* Borrow the dev thread's snapshot until the next state command. */
int devstate_snapshot(const char **text, int rawLayers);
int devstate_write(const char *path, int rawLayers); /* legacy state file, bytes written or < 0 */
int devstate_ui_has(const char *sub);         /* 1 if an open scene/component name contains sub */
int devstate_in_world(void); /* the local player ticked within the last second */
void devstate_look(float yaw, float pitch);  /* camera, applied on the next local player tick */
#ifdef __cplusplus
}
#endif
#endif
