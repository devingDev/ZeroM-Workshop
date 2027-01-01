/* Two startup passes, preserving the device's directory order within each.
 * The five names select priority only. No per-frame work or filename queue. */
enum ModPass { MOD_IGNORE, MOD_WORKSHOP, MOD_ADDON };

static unsigned char modLower(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

static bool sameModName(const char *a, const char *b)
{
    while (*a && modLower(*a) == modLower(*b)) { ++a; ++b; }
    return !*a && !*b;
}

static enum ModPass modPass(const char *name)
{
    static const char *const workshop[] = {
        "beyondmod.suprx", "extrasmod.suprx", "kitchenmod.suprx",
        "mekanismmod.suprx", "pipezmod.suprx"
    };
    const size_t suffix = sizeof(".suprx") - 1;
    size_t len = strlen(name);
    if (len <= suffix || name[0] == '.' || !sameModName(name + len - suffix, ".suprx") ||
        sameModName(name, "ZeroM.suprx")) return MOD_IGNORE;
    for (size_t i = 0; i < sizeof(workshop) / sizeof(workshop[0]); ++i)
        if (sameModName(name, workshop[i])) return MOD_WORKSHOP;
    return MOD_ADDON;
}

static bool scanGameMods(enum ModPass pass)
{
    static const char directory[] = "ux0:/zerom";
    SceUID dir = sceIoDopen(directory);
    if (dir < 0) {
        logInfo("Error opening directory %s: 0x%08x", directory, dir);
        return false;
    }
    char path[256];  /* libdl's fullpath buffer */
    const size_t prefix = sizeof directory;  /* slash takes the place of the NUL */
    memcpy(path, directory, prefix - 1);
    path[prefix - 1] = '/';
    int result;
    for (;;) {
        SceIoDirent entry;
        memset(&entry, 0, sizeof entry);
        result = sceIoDread(dir, &entry);
        if (result <= 0) break;
        if (!SCE_S_ISREG(entry.d_stat.st_mode) || entry.d_name[sizeof entry.d_name - 1] ||
            modPass(entry.d_name) != pass) continue;
        size_t len = strlen(entry.d_name);
        if (len >= sizeof path - prefix) {
            logInfo("Skipping overlong mod path: %s", entry.d_name);
            continue;
        }
        memcpy(path + prefix, entry.d_name, len + 1);
        logInfo("Found gamemod: %s", entry.d_name);
        try_load_gamemod(path);
    }
    sceIoDclose(dir);
    if (result < 0) logInfo("Error reading directory %s: 0x%08x", directory, result);
    return result == 0;
}

void loadGameMods(void)
{
    countGameMods = 0;
    loadedGameMods = NULL;
    if (scanGameMods(MOD_WORKSHOP)) {
        int bundled = countGameMods;
        scanGameMods(MOD_ADDON);
        logInfo("Started %d Workshop mods and %d additional mods", bundled, countGameMods - bundled);
    }
    logInfo("hooks: %d of %d used, %d refused", currentHooks, TOTAL_HOOKS, refusedHooks);
}
