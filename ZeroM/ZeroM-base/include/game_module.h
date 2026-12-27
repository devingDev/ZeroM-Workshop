#ifndef GAME_MODULE_H
#define GAME_MODULE_H
/* The game as taiHEN wants it. A Vita takes TAI_MAIN_MODULE (null). The Vita3K emulator only knows modules by name. */
#ifdef __cplusplus
extern "C" {
#endif
const char *game_module(void);
#ifdef __cplusplus
}
#endif
#endif
