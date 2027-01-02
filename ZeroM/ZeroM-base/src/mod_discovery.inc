/* Resolve identity once at startup. Providers must start before clients even
 * if the user sorted, copied or renamed the files on another computer. */
typedef struct { SceUID id; char name[28]; GameMod *descriptor; } LoadedGameMod;
static LoadedGameMod *loadedGameMods;
int countGameMods;
static bool openGameMod(const char *path, LoadedGameMod *out);
static bool prepareGameMods(void);
static bool startGameMod(const LoadedGameMod *loaded);
static void closeGameMod(SceUID id);

static unsigned char modLower(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

static int modNameOrder(const char *a, const char *b)
{
    while (*a && modLower(*a) == modLower(*b)) { ++a; ++b; }
    return (int)modLower(*a) - (int)modLower(*b);
}

static bool sameModName(const char *a, const char *b)
{
    return modNameOrder(a,b) == 0;
}

static bool workshopModule(const char *name)
{
    static const char *const workshop[] = {
        "beyondmod", "extrasmod", "kitchenmod", "mekanismmod", "pipezmod",
        "netheritemod", "gamemodemod", "zeromkit"
    };
    for (size_t i = 0; i < sizeof(workshop) / sizeof(workshop[0]); ++i)
        if (sameModName(name, workshop[i])) return true;
    return false;
}

static bool modFile(const char *name)
{
    const size_t suffix = sizeof(".suprx") - 1;
    size_t len = strlen(name);
    return len > suffix && name[0] != '.' && sameModName(name + len - suffix, ".suprx") &&
           !sameModName(name, "ZeroM.suprx");
}

static void rememberGameMod(const char *path, int *providers, int *capacity)
{
    LoadedGameMod entry = {0};
    if (!openGameMod(path,&entry)) return;
    for (int i = 0; i < countGameMods; ++i) {
        if (sameModName(loadedGameMods[i].name,entry.name)) {
            logInfo("Skipping %s: duplicate module %s",path,entry.name);
            closeGameMod(entry.id);
            return;
        }
    }
    if (countGameMods == *capacity) {
        int cap = *capacity ? *capacity * 2 : 16;
        LoadedGameMod *next = (LoadedGameMod *)realloc(loadedGameMods,sizeof(*next) * cap);
        if (!next) {
            logInfo("Cannot track %s: out of memory",path);
            closeGameMod(entry.id);
            return;
        }
        loadedGameMods = next;
        *capacity = cap;
    }
    int at = countGameMods;
    // Directory enumeration and filenames vary across devices. Run the
    // built-in providers in a stable order, then the additional modules.
    // The ID planner separately orders claims by their permanent keys.
    int begin = *providers;
    if (workshopModule(entry.name)) {
        at = (*providers)++;
        begin = 0;
    }
    while (at > begin && modNameOrder(entry.name,loadedGameMods[at-1].name) < 0) --at;
    memmove(loadedGameMods + at + 1,loadedGameMods + at,(countGameMods - at) * sizeof(entry));
    loadedGameMods[at] = entry;
    ++countGameMods;
}

void loadGameMods(void)
{
    static const char directory[] = "ux0:/zerom";
    countGameMods = 0;
    loadedGameMods = NULL;
    SceUID dir = sceIoDopen(directory);
    if (dir < 0) {
        logInfo("Error opening directory %s: 0x%08x", directory, dir);
        return;
    }
    char path[256];
    const size_t prefix = sizeof directory;
    memcpy(path, directory, prefix - 1);
    path[prefix - 1] = '/';
    int result, providers = 0, capacity = 0;
    for (;;) {
        SceIoDirent entry;
        memset(&entry, 0, sizeof entry);
        result = sceIoDread(dir, &entry);
        if (result <= 0) break;
        if (!SCE_S_ISREG(entry.d_stat.st_mode) || entry.d_name[sizeof entry.d_name - 1] ||
            !modFile(entry.d_name)) continue;
        size_t len = strlen(entry.d_name);
        if (len >= sizeof path - prefix) {
            logInfo("Skipping overlong mod path: %s", entry.d_name);
            continue;
        }
        memcpy(path + prefix, entry.d_name, len + 1);
        rememberGameMod(path,&providers,&capacity);
    }
    sceIoDclose(dir);
    if (result < 0) {
        logInfo("Error reading directory %s: 0x%08x", directory, result);
        while (countGameMods) closeGameMod(loadedGameMods[--countGameMods].id);
        return;
    }
    if (!prepareGameMods()) {
        while (countGameMods) closeGameMod(loadedGameMods[--countGameMods].id);
        return;
    }
    int queued = countGameMods, bundled = 0;
    countGameMods = 0;
    for (int i = 0; i < queued; ++i) {
        LoadedGameMod entry = loadedGameMods[i];
        if (!startGameMod(&entry)) {
            closeGameMod(entry.id);
            continue;
        }
        loadedGameMods[countGameMods++] = entry;
        if (i < providers) ++bundled;
    }
    logInfo("Started %d Workshop mods and %d additional mods", bundled, countGameMods - bundled);
    logInfo("hooks: %d of %d used, %d refused", currentHooks, TOTAL_HOOKS, refusedHooks);
}
