// Run the production directory scan with controlled Vita directory entries.
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using std::string;
struct File {
    string name;
    bool regular;
    File(string s, bool r = true) : name(s), regular(r) {}
};
struct SceIoDirent { struct { int st_mode; } d_stat; char d_name[256]; };
using SceUID = int;
struct GameMod;
static std::vector<File> files;
static std::vector<string> tried;
static int opens, closes, failOpen, failRead, loaded, released;
static size_t cursor;

#define SCE_S_ISREG(mode) ((mode) == 1)
static const int TOTAL_HOOKS = 192, currentHooks = 0, refusedHooks = 0;
static void logInfo(const char *, ...) {}

static int sceIoDopen(const char *path)
{
    assert(!strcmp(path, "ux0:/zerom") && opens == closes);
    cursor = 0;
    return ++opens == failOpen ? -1 : opens;
}

static int sceIoDread(int dir, SceIoDirent *entry)
{
    assert(dir == opens);
    if (dir == failRead) return -1;
    if (cursor == files.size()) return 0;
    const File &f = files[cursor++];
    assert(f.name.size() <= sizeof entry->d_name);
    memcpy(entry->d_name, f.name.data(), f.name.size());
    entry->d_stat.st_mode = f.regular ? 1 : 0;
    return 1;
}

static void sceIoDclose(int dir) { assert(dir == opens); ++closes; }
#include "../src/mod_discovery.inc"
static bool openGameMod(const char *path, LoadedGameMod *entry)
{
    assert(!strncmp(path, "ux0:/zerom/", 11));
    string filename = path + 11;
    string module = filename.substr(0,filename.size()-6);
    if (module == "last") module = "zeromkit";
    if (module == "other") module = "ZeroMKit";
    if (module.size() >= sizeof entry->name) module = "long";
    entry->id = int(cursor);
    strcpy(entry->name,module.c_str());
    ++loaded;
    return true;
}
static bool stopBeforeStart;
static bool prepareGameMods() {return !stopBeforeStart;}
static bool startGameMod(const LoadedGameMod *entry)
{
    tried.push_back(files[entry->id-1].name);
    return tried.back() != "broken.suprx" && tried.back() != "pipezmod.suprx";
}
static void closeGameMod(SceUID id) { assert(id > 0); ++released; }

static void scan(const std::vector<string> &expected, int started, int openError=0, int readError=0)
{
    opens = closes = loaded = released = 0;
    failOpen = openError;
    failRead = readError;
    tried.clear();
    loadGameMods();
    assert(tried == expected && countGameMods == started);
    assert(opens == closes + (openError ? 1 : 0));
    assert(loaded - released == countGameMods);
    while (countGameMods > 0) closeGameMod(loadedGameMods[--countGameMods].id);
    assert(released == loaded);
    free(loadedGameMods);
    loadedGameMods = nullptr;
}

int main()
{
    scan({}, 0);
    files = {{"a.suprx"}, {"ExtraSMod.SUPRX"}, {"bonus.mod.Suprx"}, {"pipezmod.suprx"},
             {"kitchenmod.suprx"}, {"broken.suprx"}, {"beyondmod.suprx"}, {"mekanismmod.suprx"},
             {"pipezmod.extra.suprx"}, {"ZeroM.suprx"}, {"subfolder.suprx", false},
             {"._copy.suprx"}, {"hidden.suprx.disabled"}, {"abc.skprx"}, {"xsuprx"}, {".suprx"}};
    scan({"beyondmod.suprx", "ExtraSMod.SUPRX", "kitchenmod.suprx", "mekanismmod.suprx",
          "pipezmod.suprx", "a.suprx", "bonus.mod.Suprx", "broken.suprx", "pipezmod.extra.suprx"}, 7);

    files = {{"z.suprx"}, {"extrasmod.suprx"}, {"a.suprx"}};
    scan({"extrasmod.suprx","a.suprx","z.suprx"}, 3);
    std::reverse(files.begin(), files.end());
    scan({"extrasmod.suprx","a.suprx","z.suprx"}, 3);
    scan({}, 0, 1);
    scan({}, 0, 0, 1);
    files = {{"First add-on.suprx"}, {"last.suprx"}, {"other.suprx"}, {"vanilla.suprx"}};
    scan({"last.suprx","First add-on.suprx","vanilla.suprx"}, 3);

    const string maxName = string(238, 'a') + ".suprx";
    files = {{maxName}, {"x" + maxName}, {string(250,'c') + ".suprx"}, {"small.suprx"}};
    scan({maxName,"small.suprx"}, 2);
    files.clear();
    std::vector<string> all;
    for (int i = 0; i < 50; ++i) {
        all.push_back("addon" + std::to_string(i) + ".suprx");
        files.emplace_back(all.back());
    }
    std::sort(all.begin(),all.end());
    scan(all, 50);
    stopBeforeStart=true;
    scan({},0);
    puts("PASS  Workshop and renamed reader first, no duplicate modules, extra mods, file filtering, path limit, absent mods and I/O errors");
}
