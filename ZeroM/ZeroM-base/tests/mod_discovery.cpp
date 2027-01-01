// Run the production directory scan with controlled Vita directory entries.
#include <cassert>
#include <cstdio>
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
static std::vector<File> files;
static std::vector<string> tried;
static int opens, closes, countGameMods, failOpen, failRead;
static size_t cursor;
static void *loadedGameMods;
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
static void try_load_gamemod(const char *path)
{
    assert(!strncmp(path, "ux0:/zerom/", 11));
    tried.push_back(path + 11);
    if (tried.back() != "broken.suprx" && tried.back() != "pipezmod.suprx") ++countGameMods;
}

#include "../src/mod_discovery.inc"

static void scan(const std::vector<string> &expected, int started, int openError=0, int readError=0)
{
    opens = closes = 0;
    failOpen = openError;
    failRead = readError;
    tried.clear();
    loadGameMods();
    assert(tried == expected && countGameMods == started);
    assert(opens == closes + (openError ? 1 : 0));
}

int main()
{
    scan({}, 0);
    files = {{"a.suprx"}, {"ExtraSMod.SUPRX"}, {"bonus.mod.Suprx"}, {"pipezmod.suprx"},
             {"kitchenmod.suprx"}, {"broken.suprx"}, {"beyondmod.suprx"}, {"mekanismmod.suprx"},
             {"pipezmod.extra.suprx"}, {"ZeroM.suprx"}, {"subfolder.suprx", false},
             {"._copy.suprx"}, {"hidden.suprx.disabled"}, {"abc.skprx"}, {"xsuprx"}, {".suprx"}};
    scan({"ExtraSMod.SUPRX", "pipezmod.suprx", "kitchenmod.suprx", "beyondmod.suprx",
          "mekanismmod.suprx", "a.suprx", "bonus.mod.Suprx", "broken.suprx", "pipezmod.extra.suprx"}, 7);

    files = {{"z.suprx"}, {"extrasmod.suprx"}, {"a.suprx"}};
    scan({"extrasmod.suprx","z.suprx","a.suprx"}, 3);
    scan({}, 0, 1);
    scan({}, 0, 0, 1);
    scan({"extrasmod.suprx"}, 1, 2);
    scan({"extrasmod.suprx"}, 1, 0, 2);

    const string maxName = string(238, 'a') + ".suprx";
    files = {{maxName}, {"x" + maxName}, {string(250,'c') + ".suprx"}, {"small.suprx"}};
    scan({maxName,"small.suprx"}, 2);
    files.clear();
    std::vector<string> all;
    for (int i = 0; i < 50; ++i) {
        all.push_back("addon" + std::to_string(i) + ".suprx");
        files.emplace_back(all.back());
    }
    scan(all, 50);
    puts("PASS  Workshop first, extra mods, file filtering, path limit, absent mods and I/O errors");
}
