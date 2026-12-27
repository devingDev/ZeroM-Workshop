#ifndef NAVIGATION_H
#define NAVIGATION_H
#include <psp2common/ctrl.h>
#include <taihen.h>
#include "menu.h"
#include "log.h"

extern SceCtrlButtons btnConfirm, btnAbort;

void navigation_hooks();
void navigation_release_hooks();
uint32_t navigation_triggers(void);

#endif
