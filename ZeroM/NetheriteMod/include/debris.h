/* Ancient Debris (debris.cpp) */
#pragma once
#include "gamemod.h"

void debrisStart(ZeroMData *z);     // start function: strings + block textures
void *debrisCreate();               // onItemsReady: block 253 + its item (returns the item)
void debrisRecipes(void *scrap);    // once per game start: smelting debris -> scrap
void debrisHooks(ZeroMData *z);     // every load: nether generation + pickaxe harvest level
void *debrisBlock();
void *debrisItemPtr();
void debrisScan(void *player);  // dev: count debris around a player (server thread)
