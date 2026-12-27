#include "game_module.h"
#include "gamemodloader.h"
#include "service_table.h"
#include "devstate.h"
#include "offsets_50974E2C.h"   /* OFF_ITEM_BYID */
#include "itemicons.h"         /* registerItemIcon */
#include "modtextures.h"       /* registerImage, registerArmorModel */
#include "hooks.h"             /* hookGameFunction: add_taiHookFunctionOffset */
#include "gamemod.h"
#include "menu.h"
#include "mem.h"
#include <dlfcn.h>
#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <stdio.h>
#include <string.h>


static int workshopPlugin(const char *name) {
    return !strcmp(name, "mekanismmod.suprx") || !strcmp(name, "pipezmod.suprx") ||
           !strcmp(name, "extrasmod.suprx") || !strcmp(name, "kitchenmod.suprx") ||
           !strcmp(name, "beyondmod.suprx");
}

ZeroMData zeroMData;

void setPlayer(Player* player){
    zeroMData.Player = player;
}

void setServer(void* serverPlayer){
    __atomic_store_n(&zeroMData.Server,serverPlayer,__ATOMIC_RELEASE);
}

/* ServerPlayer ticks (API v2) and main-thread frames (API v3). */
#include "task_queue.h"
#include "minimap_api.h"
uint32_t navigation_triggers(void); /* navigation.c */
static TaskSlot serverTasks[16], mainTasks[32];
static TaskQueue serverQueue = TASK_QUEUE_INIT(serverTasks);
static TaskQueue mainQueue = TASK_QUEUE_INIT(mainTasks);

static int queueServerTask(ZeroMTask task, void* arg){
    return taskSubmit(&serverQueue,task,arg);
}

static int queueMainTask(ZeroMTask task, void* arg){
    return taskSubmit(&mainQueue,task,arg);
}

void runMainThreadTasks(void){
    taskRunBatch(&mainQueue);
}

void runServerTasks(void){
    ZeroMTask movement = (ZeroMTask)getService("workshop.flightTick.v1");
    if (movement) movement(zeroMData.Server);
    ZeroMTask daylight = (ZeroMTask)getService("extras.daylight.v1");
    if (daylight) daylight(zeroMData.Server);
    devstate_describe(zeroMData.Server);
    minimap_server_tick(zeroMData.Server);
    static unsigned pulse;
    if (++pulse % 10 == 0) {
        ZeroMTask check = (ZeroMTask)getService("workshop.discover.v1");
        if (check) check(NULL);
    }
    taskRunBatch(&serverQueue);
}

/* ---- "game items / creative lists are built" (API v3) ---- */
static uint32_t gameText = 0, gameData = 0;
uint32_t zeromGameData = 0;   /* for modtextures.c */
uint32_t zeromGameText = 0;   /* for devworld.cpp */
#define DATA_CREATIVE_MATERIALS 0x3A910u   /* s_groupItems[Materials] (IDA 0x81DDE910) - data base */
#define DATA_CREATIVE_GROUPS    0x3A8D0u   /* s_groupItems (IDA 0x81DDE8D0), 16 bytes each: {?, first, last, end} */
#define DATA_CREATIVE_TABS      0x681Cu    /* the eight tabs (IDA 0x81DAA81C) */
#define DIAMOND_ID 264

static bool itemsReady = false, creativeReady = false;
#define PENDING_TASKS 16
typedef struct { ZeroMTask fn; void* arg; } PendingTask;
static PendingTask itemsPending[PENDING_TASKS], creativePending[PENDING_TASKS];
static int itemsPendingCount = 0, creativePendingCount = 0;

static bool gameItemsBuilt(void){
    void* (*byId)(int) = (void* (*)(int))(gameText + OFF_ITEM_BYID + OFF_ITEM_BYID_THUMB);
    return byId(DIAMOND_ID) != NULL;      /* NULL until Item::staticCtor has run */
}
static bool gameCreativeBuilt(void){
    const uint32_t* vec = (const uint32_t*)(gameData + DATA_CREATIVE_MATERIALS);   /* {?, first, last, end} */
    return vec[1] != vec[2];
}

static int addWhenReady(bool ready, PendingTask* list, int* count, ZeroMTask task, void* arg){
    if (!task)
        return -1;
    if (ready)
        return queueMainTask(task, arg);   /* already past it: next frame, main thread */
    if (*count >= PENDING_TASKS)
        return -1;
    list[*count].fn = task;
    list[*count].arg = arg;
    (*count)++;
    return 0;
}
static int onItemsReady(ZeroMTask task, void* arg){
    if (!itemsReady && gameItemsBuilt())
        itemsReady = true;
    return addWhenReady(itemsReady, itemsPending, &itemsPendingCount, task, arg);
}
/* The game counts the pages of each creative tab once, before any mod adds an item. The stick
 * stops at that old last page, so count again. A tab: +8 groups, +C their numbers, +20 pages,
 * +24 places on a page, +28 items (constructor 0x816679DE). */
static void countCreativePages(void* unused){
    (void)unused;
    uint32_t* const* tabs = *(uint32_t* const* const*)(gameData + DATA_CREATIVE_TABS);
    for (int t = 0; tabs && t < 8; t++) {
        uint32_t* tab = tabs[t];
        if (!tab || !tab[9])
            continue;
        const uint32_t* groups = (const uint32_t*)tab[3];
        uint32_t items = 0;
        for (uint32_t g = 0; groups && g < tab[2]; g++) {
            const uint32_t* list = (const uint32_t*)(gameData + DATA_CREATIVE_GROUPS + groups[g] * 16);
            items += (list[2] - list[1]) / 4;
        }
        uint32_t pages = (items + tab[9] - 1) / tab[9];
        if (pages != tab[8])
            logInfo("creative tab %d: %u items, %u pages instead of %u", t, (unsigned)items, (unsigned)pages, (unsigned)tab[8]);
        tab[10] = items;
        tab[8] = pages;
    }
}
static int onCreativeReady(ZeroMTask task, void* arg){
    if (!creativeReady && gameCreativeBuilt())
        creativeReady = true;
    if (creativeReady && task) {      /* a mod that was loaded later: count behind it */
        int queued = queueMainTask(task, arg);
        queueMainTask(countCreativePages, NULL);
        return queued;
    }
    return addWhenReady(creativeReady, creativePending, &creativePendingCount, task, arg);
}
static void runPending(PendingTask* list, int* count){
    for (int i = 0; i < *count; i++)
        list[i].fn(list[i].arg);
    *count = 0;
}
/* called from the hooks, right after the game built them (main thread) */
void gameItemsReadyNow(void){
    logInfo("game items built: running %d mod task(s)", itemsPendingCount);
    itemsReady = true;
    runPending(itemsPending, &itemsPendingCount);
}
void gameCreativeReadyNow(void){
    logInfo("creative lists built: running %d mod task(s)", creativePendingCount);
    creativeReady = true;
    runPending(creativePending, &creativePendingCount);
    countCreativePages(NULL);
}

/* ---- custom strings for L10N::GetString (API v3) ---- */
#define MAX_STRINGS 768       /* shared by all loaded mods */
#define MAX_STRING_LEN 160    /* includes the terminator */
#define STRING_BUCKETS 2048
#define STRING_POOL_WORDS 24000

/* The game asks us about every vanilla label too. Hash the whole ID so
 * sequential mod IDs with a common prefix do not form a long cluster.
 * A single startup writer publishes text last. No deletions until unhook. */
typedef struct {
    uint32_t id;
    uint16_t *text;
} ModString;
static ModString stringTable[STRING_BUCKETS];
static uint16_t stringPool[STRING_POOL_WORDS];
static int stringCount, stringWords;

static inline unsigned stringBucket(uint32_t id){
    return (id * 2654435769u) >> 21; /* high eleven bits */
}

static inline uint16_t *findModString(uint32_t id, ModString **entry){
    unsigned slot = stringBucket(id);
    for (int i = 0; i <= MAX_STRINGS; ++i) {
        ModString *s = &stringTable[slot];
        uint16_t *text = __atomic_load_n(&s->text, __ATOMIC_ACQUIRE);
        if (!text || s->id == id) {
            if (entry) *entry = s;
            return text;
        }
        slot = (slot + 1) & (STRING_BUCKETS - 1);
    }
    return NULL;
}

static int inStringPool(const uint16_t *text){
    return (uintptr_t)text - (uintptr_t)stringPool < sizeof stringPool;
}

static int registerString(uint32_t id, const uint16_t *text){
    if (!text) return -1;
    ModString *entry = NULL;
    uint16_t *old = findModString(id, &entry);
    if (!entry || (!old && stringCount == MAX_STRINGS)) {
        logInfo("registerString %08X: table full (%d strings)", (unsigned)id, MAX_STRINGS);
        return -1;
    }
    int n = 0;
    while (n < MAX_STRING_LEN - 1 && text[n]) ++n;

    /* The packaged mods fit in the pool. Keep the full legacy capacity
     * for other packs. An ID can use at most one full-size heap buffer,
     * even if a mod registers different text every time it loads. */
    uint16_t *dest;
    if (!old && n + 1 <= STRING_POOL_WORDS - stringWords) {
        dest = &stringPool[stringWords];
        stringWords += n + 1;
    } else if (old && !inStringPool(old)) {
        dest = old;
    } else {
        if (old) {
            int i = 0;
            while (i < n && old[i] == text[i]) ++i;
            if (i == n && !old[i]) return 0;
        }
        dest = (uint16_t *)malloc(MAX_STRING_LEN * sizeof *dest);
        if (!dest) {
            logInfo("registerString %08X: out of memory", (unsigned)id);
            return -1;
        }
    }
    for (int i = 0; i < n; ++i) dest[i] = text[i];
    dest[n] = 0;
    if (!old) {
        entry->id = id;
        ++stringCount;
    }
    __atomic_store_n(&entry->text, dest, __ATOMIC_RELEASE);
    return 0;
}

const uint16_t* lookupModString(uint32_t id){
    return findModString(id, NULL);
}

static void clearModStrings(void){
    for (int i = 0; i < STRING_BUCKETS; ++i) {
        uint16_t *text = stringTable[i].text;
        if (text && !inStringPool(text)) free(text);
    }
    memset(stringTable, 0, sizeof stringTable);
    stringCount = stringWords = 0;
}

/* mod API v6: hook a game function for a mod (released by unhook() before the mods unload) */
static void* hookGameFunction(uint32_t idaAddress, const void* hook){
    if (idaAddress < 0x81000000u || !hook)
        return NULL;
    tai_hook_ref_t* ref = add_taiHookFunctionOffset(idaAddress - 0x81000000u, hook);
    if (!ref || hooks[currentHooks - 1] < 0) {
        logInfo("hookGameFunction %08X failed", (unsigned)idaAddress);
        return NULL;
    }
    return ref;
}

/* mod API v7: the buttons held now (what the game sees, incl. dev-injected presses) */
static uint32_t getButtons(void){
    return current_pad.buttons;
}

/* mod API v8: the analog sticks now, packed lx | ly << 8 | rx << 16 | ry << 24 */
static uint32_t getSticks(void){
    return (uint32_t)current_pad.lx | (uint32_t)current_pad.ly << 8 | (uint32_t)current_pad.rx << 16 |
           (uint32_t)current_pad.ry << 24;
}

/* mod API v8: tasks run before the hooks are released (runUnloadTasks, from module_stop) */
#define MAX_UNLOAD_TASKS 16
static ZeroMTask unloadTask[MAX_UNLOAD_TASKS];
static void* unloadArg[MAX_UNLOAD_TASKS];
static int unloadCount = 0;
static int onUnload(ZeroMTask task, void* arg){
    if (!task || unloadCount >= MAX_UNLOAD_TASKS)
        return -1;
    unloadTask[unloadCount] = task;
    unloadArg[unloadCount++] = arg;
    return 0;
}
void runUnloadTasks(void){
    for (int i = unloadCount - 1; i >= 0; i--)
        unloadTask[i](unloadArg[i]);
    unloadCount = 0;
}

/* mod API v9: services, i.e. pointers mods publish for each other ("pipez.storage" -> struct of functions) */
static ServiceTable services;
static int registerService(const char* name, void* api){
    if (serviceSet(&services,name,api) < 0) {
        logInfo("service %s REFUSED: the table is full or the name too long",name ? name : "?");
        return -1;
    }
    logInfo("service %s registered",name);
    return 0;
}
void* getService(const char* name){
    return serviceGet(&services,name);
}

/* Large tables for mods, inside ZeroM's own heap (mem.c). The system has 1 or 2 MB left
   in all, so nobody should ask it. A name keeps its block, also when a developer reloads the mod. */
static void* keepMemory(const char* name, uint32_t size){
    static struct { char name[24]; uint32_t size; void* data; } kept[8];
    for (int i = 0; name && size && i < 8; i++) {
        if (!kept[i].data) {
            kept[i].data = malloc(size);
            if (!kept[i].data) break;
            sceClibStrncpy(kept[i].name, name, sizeof kept[i].name - 1);
            kept[i].size = size;
            return kept[i].data;
        }
        if (!strcmp(kept[i].name, name)) {
            if (kept[i].size >= size) return kept[i].data;
            void* more = realloc(kept[i].data, size);
            if (!more) break;
            kept[i].data = more;
            kept[i].size = size;
            return more;
        }
    }
    logInfo("no room for %s, %u bytes", name ? name : "?", (unsigned)size);
    return NULL;
}

void initModApi(uint32_t gameTextBase, uint32_t gameDataBase){
    gameText = gameTextBase;
    gameData = gameDataBase;
    zeromGameData = gameDataBase;
    zeromGameText = gameTextBase;
    zeroMData.apiVersion = ZEROM_API_VERSION;
    zeroMData.gameTextBase = gameTextBase;
    zeroMData.gameDataBase = gameDataBase;
    zeroMData.runOnServerTick = queueServerTask;
    zeroMData.registerString = registerString;
    zeroMData.onItemsReady = onItemsReady;
    zeroMData.onCreativeReady = onCreativeReady;
    zeroMData.registerItemIcon = registerItemIcon;
    zeroMData.registerItemIconEx = registerItemIconEx;
    zeroMData.registerImage = registerImage;
    zeroMData.registerArmorModel = registerArmorModel;
    zeroMData.runOnMainThread = queueMainTask;
    zeroMData.hookGameFunction = hookGameFunction;
    zeroMData.getButtons = getButtons;
    zeroMData.getSticks = getSticks;
    zeroMData.onUnload = onUnload;
    zeroMData.registerService = registerService;
    zeroMData.getService = getService;
    registerService("zerom.panel.v1",panelService());
    registerService("zerom.table.v1",tableService());
    registerService("zerom.memory.v1",(void *)keepMemory);
    registerService("zerom.strings.v1",(void *)lookupModString);
    registerService("zerom.volumes.v1",volumesService());
    registerService("zerom.pictures.v1",picturesService());
    registerService("zerom.triggers.v1", (void *)navigation_triggers);
    registerService("zerom.blockName.v1", (void *)zerom_block_name);
    registerService("zerom.staticIcon.v1", (void *)registerStaticIcon);
    itemsReady = gameItemsBuilt();
    creativeReady = gameCreativeBuilt();
    logInfo("at ZeroM start: game items %s, creative lists %s", itemsReady ? "already built" : "not built yet",
            creativeReady ? "already built" : "not built yet");
}

typedef struct {
    void* handle;
    GameMod* (*getGameMod)(void);
} LoadedGameMod;

LoadedGameMod* loadedGameMods;
int countGameMods = 0;

// Vita3K has no hash call for dlsym and gives a module's first segment instead of its export table. The module's own
// header in that segment says where the table is. A mod's module has the name of its file.
static void *emulatedGetGameMod(const char *path)
{
    const char *file = path, *dot;
    char name[28] = {0};
    for (const char *p = path; *p; ++p) if (*p == '/') file = p + 1;
    for (dot = file; *dot && *dot != '.'; ++dot) if (dot - file < 26) name[dot - file] = *dot;
    tai_module_info_t info;
    info.size = sizeof info;
    if (taiGetModuleInfo(name, &info) < 0) return NULL;
    const uint32_t base = info.exports_start;
    for (uint32_t at = base; at + 0x5C <= info.exports_end; at += 4) {
        const uint32_t *head = (const uint32_t *)at;
        if (head[13] != info.module_nid || sceClibStrncmp((const char *)at + 4, name, 26)) continue;
        for (uint32_t e = base + head[9]; e < base + head[10] && *(const uint8_t *)e; e += *(const uint8_t *)e) {
            const uint32_t *table = (const uint32_t *)e;
            const int count = ((const uint16_t *)e)[3];
            for (int i = 0; i < count; ++i)
                if (((const uint32_t *)table[6])[i] == 0xD2E43205) return ((void **)table[7])[i];     // "getGameMod"
        }
    }
    return NULL;
}

void try_load_gamemod(const char* path){
    logInfo("Trying to open lib %s", path);
    void* gameModHandle = dlopen(path, 0);
	logInfo("loaded lib: 0x%08x", gameModHandle);
	if(gameModHandle == NULL){
		return;
	}
    
	GameMod* (*getGameMod)(void) = game_module() ? emulatedGetGameMod(path) : dlsym(gameModHandle, "getGameMod");
	logInfo("got getGameMod function: 0x%08x\n", getGameMod);
	if(getGameMod == NULL){
        dlclose(gameModHandle);
		return;
	}
    loadedGameMods = realloc((void*)loadedGameMods, sizeof(LoadedGameMod)* (countGameMods+1));

    loadedGameMods[countGameMods].handle = gameModHandle;
    loadedGameMods[countGameMods].getGameMod = getGameMod;
    countGameMods++;

	GameMod* loadedMod = getGameMod();
	logInfo("called getGameMod: 0x%08x\n", loadedMod);
	loadedMod->startFunction(&zeroMData);
	logInfo("called start function: 0x%08x\n", getGameMod()->startFunction);
    add_mod_entry(loadedMod);
}

void loadGameMods(){
    countGameMods = 0;
    loadedGameMods = NULL;
    SceUID dir;
    SceIoDirent dir_entry;
    char full_path[256];
    memset(&dir_entry, 0, sizeof(SceIoDirent));
    const char* path = "ux0:/zerom";
    dir = sceIoDopen(path);
    if (dir < 0) {
        logInfo("Error opening directory %s", path);
        return;
    }
    while (sceIoDread(dir, &dir_entry) > 0) {
        logInfo("%s", dir_entry.d_name);
        if (workshopPlugin(dir_entry.d_name)){
            logInfo("Found gamemod: %s", dir_entry.d_name);
            sceClibSnprintf(full_path, sizeof(full_path), "%s/%s", path, dir_entry.d_name);
            try_load_gamemod(full_path);
        }
        memset(&dir_entry, 0, sizeof(SceIoDirent));
    }
    sceIoDclose(dir);
    logInfo("hooks: %d of %d used, %d refused", currentHooks, TOTAL_HOOKS, refusedHooks);


	
}
void unloadGameMods(){
    memset(&services,0,sizeof services);   /* the mods' pointers die with them */
    for(int i = 0; i < countGameMods; i++){
        dlclose(loadedGameMods[i].handle);
    }
    clearModStrings();
    free((void*)loadedGameMods);
}
