#ifndef NUMBER_TEXT_API_H
#define NUMBER_TEXT_API_H
#ifdef __cplusplus
extern "C" {
#endif
void number_text_hooks(void);
/* "on", "off" (the game's own code) or "check" (both compared). Returns the length written, -1 for a bad mode. */
int number_text_command(const char *mode, char *out, int cap);
#ifdef __cplusplus
}
#endif
#endif
