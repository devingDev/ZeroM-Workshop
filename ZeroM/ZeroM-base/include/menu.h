#ifndef MENU_H
#define MENU_H
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/display.h>
#include <psp2/ctrl.h>
#include <psp2/power.h>
#include <taihen.h>
#include <string.h>
#include "renderer.h"
#include "log.h"
#include "menuitems.h"
#include "gamemod.h"


extern SceCtrlData current_pad;

bool directPanel(void);
bool navigateWorkshop(uint32_t pressed, bool scroll);
void workshopReport(char *out, int capacity, int includeFrame);
void browseWorkshop(void);
void openCraftChoice(void);
void pollWorkshop(void);               // pending table, preview and saved job
void *tableService(void);
void openJournal(void);
void menuOffer(uint32_t offer);
bool menuLoad(void);
void menuLeave(void);
int craftChoiceActive(void);
bool navigateCraftChoice(uint32_t pressed, uint64_t now);
void *panelService(void);
void *volumesService(void);
void *picturesService(void);           // common/include/page_pictures.h
int menu_draw_hooks(void);
void menu_draw_release_hooks();
void menu_end();
void add_mod_entry_to_mods_tab(Menu* menu, GameMod* gameMod);
void add_mod_entry(GameMod* gameMod);
void execute_entry(void);
void menuHidePanel(void);
void menu_go_back();
void change_current_tab(int direction);
void change_current_entry(int direction);
void change_current_column(int direction);

Menu* GetMenuPointer();
Menu* GetActiveMenu(void);

#endif
