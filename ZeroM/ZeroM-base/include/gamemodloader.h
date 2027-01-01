#ifndef GAMEMODLOADER_H
#define GAMEMODLOADER_H
#include "player.h"
void loadGameMods();
void gameModsLoaded(void);
void gameBeforeItems(void);
void unloadGameMods();
void runUnloadTasks(void);   /* mod API v8 onUnload tasks: before unhook() */
void setPlayer(Player* player);
void setServer(void* serverPlayer);
/* mod API v2: game segment bases + server-tick task queue (see gamemod.h) */
void initModApi(uint32_t gameTextBase, uint32_t gameDataBase);
void *getService(const char *name);
void runServerTasks(void);   /* call from the ServerPlayer::tick hook */
/* mod API v3 */
void runMainThreadTasks(void);           /* call from a hook the game runs on its main thread every frame */
void gameItemsReadyNow(void);            /* call right after MinecraftWorld_RunStaticCtors (Item::staticCtor) */
void gameCreativeReadyNow(void);         /* call right after UIScene_CreativeMenu::staticCtor */
const uint16_t* lookupModString(uint32_t id);   /* text a mod registered for this string id, or NULL */
extern int countGameMods;
#endif
