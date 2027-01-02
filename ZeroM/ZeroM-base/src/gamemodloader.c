#include "game_module.h"
#include "gamemodloader.h"
#include "service_table.h"
#include "zerom_content.h"
#include "zerom_crops.h"
#include "content_ids.h"
#include "devstate.h"
#include "offsets_50974E2C.h"   /* OFF_ITEM_BYID */
#include "itemicons.h"         /* registerItemIcon */
#include "modtextures.h"       /* registerImage, registerArmorModel */
#include "hooks.h"             /* hookGameFunction: add_taiHookFunctionOffset */
#include "gamemod.h"
#include "menu.h"
#include "mem.h"
#include <psp2/kernel/modulemgr.h>
#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <stdio.h>
#include <string.h>

void *cropService(ZeroMData *api);
void releaseCrops(void);
void sealCrops(void);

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
// Snapshot only the pending range. Space for a burst of world changes
// without imposing a per-frame scan or starving the next recurring task.
static TaskSlot serverTasks[128], mainTasks[64];
static TaskQueue serverQueue = TASK_QUEUE_INIT(serverTasks);
static TaskQueue mainQueue = TASK_QUEUE_INIT(mainTasks);

static int queueServerTask(ZeroMTask task, void* arg){
    int result = taskSubmit(&serverQueue,task,arg);
    if (result && task) {
        static unsigned refused;
        unsigned count = __atomic_add_fetch(&refused,1,__ATOMIC_RELAXED);
        if (!(count & (count-1))) logInfo("Server task queue full (%u refused)",count);
    }
    return result;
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
#define PENDING_TASKS 48
typedef struct { ZeroMTask fn; void* arg; } PendingTask;
static PendingTask itemsPending[PENDING_TASKS], creativePending[PENDING_TASKS];
static int itemsPendingCount = 0, creativePendingCount = 0;
static PendingTask finalItems[PENDING_TASKS];
static int finalCount;
static PendingTask earlyItems[PENDING_TASKS];
static int earlyCount, loadingDone, canGrow;
static int beforeItems(ZeroMTask fn, void *arg)
{
    if (itemsReady || loadingDone || !fn || earlyCount >= PENDING_TASKS) return -1;
    earlyItems[earlyCount++] = (PendingTask){fn, arg};
    return 0;
}
static int enableFamilies(void)
{
    /* Older Studio readers check for exactly 630. This service continues
     * to expose their own bank window. Native providers have a separate API. */
    int limit = canGrow ? contentEnableFamilies() : CONTENT_NATIVE;
    return limit > CONTENT_STUDIO_END ? CONTENT_STUDIO_END : limit;
}
static int afterItems(ZeroMTask fn, void *arg)
{
    if (itemsReady || !fn || finalCount >= PENDING_TASKS) return -1;
    finalItems[finalCount++] = (PendingTask){fn, arg};
    return 0;
}
static void *contentAllocate(uint32_t bytes){
    return bytes && bytes <= 2u*1024u*1024u ? game_malloc(bytes) : NULL;
}
static ZeroMContent content = {
    2, sizeof(ZeroMContent), enableFamilies, afterItems,
    contentIconRoom, contentIndexedIcon, contentAllocate, game_free, beforeItems
};

#include "pack_directory.inc"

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
/* On the handheld PluginReload runs beside Minecraft. A large folder
 * can still be loading when Minecraft is ready to register blocks.
 * Publish all startup callbacks together. No polling after startup. */
void gameModsLoaded(void)
{
    __atomic_store_n(&loadingDone, 1, __ATOMIC_RELEASE);
}
void gameBeforeItems(void)
{
    while (!__atomic_load_n(&loadingDone, __ATOMIC_ACQUIRE)) sceKernelDelayThread(2000);
    if (nativeLive && nativeLive->extra) {
        nativeLimit=contentEnableFamilies();
        if (nativeLimit < NATIVE_FAMILY_END) {
            nativeError("Block registry not available",NULL);
            earlyCount=itemsPendingCount=creativePendingCount=finalCount=0;
            return;
        }
    }
    canGrow = 1;
    runPending(earlyItems, &earlyCount);
    canGrow = 0;
}
/* called from the hooks, right after the game built them (main thread) */
void gameItemsReadyNow(void){
    logInfo("game items built: running %d mod task(s)", itemsPendingCount);
    itemsReady = true;
    runPending(itemsPending, &itemsPendingCount);
    sealPacks();
    runPending(finalItems, &finalCount);
    sealCrops();
    itemicons_seal(1);
}
void gameCreativeReadyNow(void){
    logInfo("creative lists built: running %d mod task(s)", creativePendingCount);
    creativeReady = true;
    runPending(creativePending, &creativePendingCount);
    countCreativePages(NULL);
}

/* ---- custom strings for L10N::GetString (API v3) ---- */
#define MAX_STRINGS 6400       /* shared by all loaded mods */
#define MAX_STRING_LEN 160    /* includes the terminator */
#define STRING_BUCKET_BITS 14
#define STRING_BUCKETS (1 << STRING_BUCKET_BITS)
#define STRING_POOL_WORDS 32768   /* built-ins use under 24,000 words */
#define LABEL_WORDS 2048
typedef struct LabelPage {
    struct LabelPage *previous;
    unsigned used;
    uint16_t words[LABEL_WORDS];
} LabelPage;
static LabelPage *labels;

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
    return (id * 2654435769u) >> (32 - STRING_BUCKET_BITS);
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
    if ((uintptr_t)text - (uintptr_t)stringPool < sizeof stringPool) return 1;
    for (const LabelPage *p=labels; p; p=p->previous)
        if ((uintptr_t)text - (uintptr_t)p->words < sizeof p->words) return 1;
    return 0;
}

/* A Studio name has at most 24 characters. Forcing every name into its
 * own full-size replacement buffer exhausted ZeroM's heap on long packs.
 * Add pages on demand. They never move while the game can see them. */
static uint16_t *extraLabel(unsigned words){
    if (!labels || words > LABEL_WORDS-labels->used) {
        LabelPage *p = (LabelPage *)game_malloc(sizeof(LabelPage));
        if (!p) return NULL;
        p->previous = labels;
        p->used = 0;
        labels = p;
    }
    uint16_t *dest = labels->words + labels->used;
    labels->used += words;
    return dest;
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
    uint16_t *dest = NULL;
    if (!old && n + 1 <= STRING_POOL_WORDS - stringWords) {
        dest = &stringPool[stringWords];
        stringWords += n + 1;
    } else if (!old) {
        dest = extraLabel(n+1);
    } else if (!inStringPool(old)) {
        dest = old;
    } else {
        int i = 0;
        while (i < n && old[i] == text[i]) ++i;
        if (i == n && !old[i]) return 0;
    }
    if (!dest) {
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
    while (labels) {
        LabelPage *p = labels;
        labels = p->previous;
        game_free(p);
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
#define MAX_UNLOAD_TASKS 48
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
static void returnLoans(void);
void runUnloadTasks(void){
    for (int i = unloadCount - 1; i >= 0; i--)
        unloadTask[i](unloadArg[i]);
    unloadCount = 0;
    returnLoans();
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

/* Keep small tables in ZeroM's fixed heap. Large recipe pictures can grow
 * beyond the remaining space. Only borrow their actual size, keep their
 * allocation origin across reloads and never pass them to ZeroM's free. */
static struct { char name[24]; uint32_t size; void* data; bool loan; } kept[8];
static void returnLoans(void){
    for (int i = 0; i < 8; ++i) if (kept[i].loan) {
        game_free(kept[i].data);
        memset(&kept[i], 0, sizeof kept[i]);
    }
}
static void* keepMemory(const char* name, uint32_t size){
    for (int i = 0; name && size && i < 8; i++) {
        if (kept[i].data && strcmp(kept[i].name, name)) continue;
        if (kept[i].size >= size) return kept[i].data;
        bool loan = kept[i].loan || size > 64u*1024u;
        void *p = loan ? contentAllocate(size) : NULL;
        if (p) {
            if (kept[i].data) {
                memcpy(p, kept[i].data, kept[i].size);
                if (kept[i].loan) game_free(kept[i].data);
                else free(kept[i].data);
            }
        } else {
            if (kept[i].loan) break;
            loan = false;
            p = kept[i].data ? realloc(kept[i].data, size) : malloc(size);
            if (!p) break;
        }
        kept[i].loan = loan;
        kept[i].data = p;
        kept[i].size = size;
        sceClibStrncpy(kept[i].name, name, sizeof kept[i].name - 1);
        return p;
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
    registerService(ZEROM_CONTENT_SERVICE, &content);
    growers = (const ZeroMCrops *)cropService(&zeroMData);
    registerService(ZEROM_CROPS_SERVICE, (void *)growers);
    wsBind(&workshopIds,NULL);
    registerService(WORKSHOP_IDS_SERVICE,&workshopIds);
    registerService(ZEROM_NATIVE_SERVICE,(void *)&nativeStatus);
    registerService(ZEROM_PACKS_SERVICE, &packDirectory);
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

#include "mod_discovery.inc"

/* The system returns the loaded module's identity. Its filename is a
 * transport detail. Look up the standard ZeroM entry point in that module. */
static GameMod *gameDescriptor(SceUID uid, const char *name)
{
    tai_module_info_t info = {0};
    info.size = sizeof info;
    if (taiGetModuleInfo(name,&info) < 0 || info.modid != uid) return NULL;
    uintptr_t begin = info.exports_start, end = info.exports_end;
    if (end <= begin) return NULL;
    if (game_module()) {
        /* Vita3K reports the entire first segment. The module header
         * describes the two export table offsets inside that segment. */
        const uintptr_t base = begin;
        bool found = false;
        for (uintptr_t off = 0; off + 0x5C <= end - base; off += 4) {
            const uint32_t *head = (const uint32_t *)(base + off);
            if (head[13] != info.module_nid || sceClibStrncmp((const char *)head + 4, name, 26)) continue;
            if (head[9] > head[10] || head[10] > end - base) continue;
            begin = base + head[9];
            end = base + head[10];
            found = true;
            break;
        }
        if (!found) return NULL;
    }
    /* On hardware taiHEN already returned the export table itself. */
    while (end - begin >= 0x20) {
        const uint32_t *table = (const uint32_t *)begin;
        const uint16_t *fields = (const uint16_t *)begin;
        const unsigned size = fields[0], count = fields[3];
        if (size < 0x20 || size > end - begin || (size & 3)) break;
        if (count && table[6] && table[7]) {
            const uint32_t *ids = (const uint32_t *)table[6];
            typedef GameMod *(*Descriptor)(void);
            const Descriptor *functions = (const Descriptor *)table[7];
            for (unsigned i = 0; i < count; ++i)
                if (ids[i] == 0xD2E43205u && functions[i]) return functions[i](); /* getGameMod */
        }
        begin += size;
    }
    return NULL;
}

static void closeGameMod(SceUID id)
{
    sceKernelStopUnloadModule(id,0,NULL,0,NULL,NULL);
}

static bool openGameMod(const char *path, LoadedGameMod *out)
{
    SceUID uid = sceKernelLoadStartModule(path,0,NULL,0,NULL,NULL);
    if (uid < 0) {
        logInfo("Cannot open %s (0x%08x)",path,uid);
        return false;
    }
    /* Never unload a handle which the system has already returned to us. */
    for (int i = 0; i < countGameMods; ++i) if (loadedGameMods[i].id == uid) {
        logInfo("Skipping %s: already loaded",path);
        return false;
    }
    SceKernelModuleInfo module = {0};
    module.size = sizeof module;
    if (sceKernelGetModuleInfo(uid,&module) < 0 || !module.module_name[0] ||
        module.module_name[sizeof module.module_name - 1]) {
        logInfo("Skipping %s: no module identity",path);
        closeGameMod(uid);
        return false;
    }
    out->id = uid;
    memcpy(out->name,module.module_name,sizeof out->name);
    logInfo("Found gamemod: %s in %s",out->name,path);
    return true;
}

/* Inspect every descriptor once before any client sees an assignment.
 * Unknown legacy GameModInfo.data is never interpreted as a manifest. */
static bool prepareGameMods(void)
{
    NativePlan *p=(NativePlan *)contentAllocate(sizeof *p);
    NativeFiles *f=(NativeFiles *)contentAllocate(sizeof *f);
    const char *why="Not enough startup memory";
    const char *which=NULL;
    if (p && f) {
        memset(p,0,sizeof *p);
        memset(f,0,sizeof *f);
        why=nativeRestore(f,p,readNativeFile);
        for (int i=0;!why && i<countGameMods;++i) {
            LoadedGameMod *e=loadedGameMods+i;
            e->descriptor=gameDescriptor(e->id,e->name);
            GameMod *m=e->descriptor;
            if (!m || !m->startFunction) continue;
            GameModInfo *info=m->gameModInfo;
            if (info && info->version==ZEROM_NATIVE_INFO) {
                why=nativeCollect(p,(const ZeroMNativeManifest *)info->data);
            } else if (workshopModule(e->name) && !sameModName(e->name,"extrasmod") &&
                       !sameModName(e->name,"gamemodemod") && !sameModName(e->name,"zeromkit")) {
                why="Update all Workshop files";
            }
            if (why) which=e->name;
        }
        if (!why && (p->count || p->book.count)) why=nativePublish(p,f);
        if (p->problem) which=p->problem;
    }
    if (why) {
        nativeError(why,which);
        memset(&nativePacks,0,sizeof nativePacks);
        wsBind(&workshopIds,NULL);
        if (nativeLive) {game_free(nativeLive);nativeLive=NULL;}
    }
    if (p) game_free(p);
    if (f) game_free(f);
    return !why;
}

static bool startGameMod(const LoadedGameMod *loaded)
{
    GameMod *mod = loaded->descriptor;
    if (!mod || !mod->startFunction) {
        logInfo("Skipping %s: missing getGameMod, descriptor or start function",loaded->name);
        return false;
    }
    mod->startFunction(&zeroMData);
    logInfo("called start function: 0x%08x for %s",(unsigned)(uintptr_t)mod->startFunction,loaded->name);
    add_mod_entry(mod);
    return true;
}

void unloadGameMods(void)
{
    memset(&services, 0, sizeof services);
    /* Add-ons can use Workshop services. Stop dependants before their providers. */
    while (countGameMods > 0) closeGameMod(loadedGameMods[--countGameMods].id);
    releaseCrops();
    if (nativeLive) {game_free(nativeLive);nativeLive=NULL;}
    clearModStrings();
    free(loadedGameMods);
    loadedGameMods = NULL;
}
