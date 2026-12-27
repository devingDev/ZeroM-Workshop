#ifndef LAND_ORDER_H
#define LAND_ORDER_H
#ifdef __cplusplus
extern "C" {
#endif
void land_order_hooks(void);
/* "on", "off" (the game's own order) or "reverse" (for measuring) until the restart. Returns the length written, -1 for a bad mode. */
int land_order_command(const char *mode, char *out, int cap);
#ifdef __cplusplus
}
#endif
#endif
