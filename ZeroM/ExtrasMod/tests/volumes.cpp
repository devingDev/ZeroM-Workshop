// The volume bars: which sound belongs to which bar, what the hook makes of it, the page and the settings file.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#define sceClibSnprintf std::snprintf
#include "../src/settings.h"
#define LOG(...) ((void)0)
struct Entry { char *name; void (*func)(void *); void *funcArg; bool toggled, bigSelect; };
struct Tab { char *name; Entry *entries; int entry_count, current_selected_entry; };
struct Loader {
    unsigned apiVersion;
    uintptr_t gameTextBase;
    std::map<std::string, void *> services;
    void *hookGameFunction(uint32_t at, const void *) { assert(at == 0x814CEECC); return this; }
    int registerServiceNow(const char *name, void *p) { services[name] = p; return 0; }
    void *getServiceNow(const char *name) { return services[name]; }
    int (*registerService)(const char *, void *);
    void *(*getService)(const char *);
    int runOnMainThread(void (*f)(void *), void *arg) { f(arg); return 0; }
};
static Loader state;
static Loader *zm = &state;
static int saves, shown;
static void saveSettings() { ++saves; }
static uintptr_t table[2048];           // the game's pointers to its sound events
static void *gameAt(uint32_t ida) { assert(ida >= 0x81DA65F0 && ida < 0x81DA65F0 + 4 * 2048); return &table[(ida - 0x81DA65F0) / 4]; }
static float original;
static int is3DSeen;
static void gameUpdate(void *, void *, bool *is3D, int, float *, float *, float *, float *volume) { *volume = original; *is3D = true; ++is3DSeen; }
#define ZEROM_NEXT(hook, ref, ...) gameUpdate(__VA_ARGS__)
#include "../src/volumes.inc"

struct Info { char raw[0x40]; };
static float heard(void *event, float volume)
{
    // The event sits at +0x14, unaligned for a 64-bit pointer, which is fine on the PC.
    Info info = {};
    std::memcpy(info.raw + 0x14,&event,sizeof event);
    bool is3D = false;
    float x = 0, y = 0, z = 0, out = -1;
    original = volume;
    volumes::update(&state,&info,&is3D,1,&x,&y,&z,&out);
    assert(is3D);
    return out;
}

int main()
{
    using namespace volumes;
    state.apiVersion = 9;
    state.registerService = [](const char *n, void *p) { return state.registerServiceNow(n,p); };
    state.getService = [](const char *n) { return state.getServiceNow(n); };
    state.services["zerom.volumes.v1"] = reinterpret_cast<void *>(+[] { ++shown; });
    // Before the game has made its events every sound stays as it is.
    int stray;
    assert(heard(&stray,0.5f) == 0.5f && ready == 0);
    // Every pointer its own event, some of them missing, some shared.
    static int events[2048];
    for (int i = 0; i < SOUND_EVENTS; ++i) table[i] = uintptr_t(&events[i]);
    table[100] = 0;
    fillPage();
    assert(install() && state.services[SOUND_LEVELS] == &levels && state.services["extras.volumePage.v1"] == &page);
    int seen[SOUND_GROUPS + 1] = {};
    for (int i = 0; i < SOUND_EVENTS; ++i) if (table[i]) {
        const int g = SOUND_EVENT_GROUP[i >> 1] >> (i & 1 ? 4 : 0) & 15;
        assert(g <= SOUND_OTHER && groupOf(&events[i]) == g);
        ++seen[g];
        for (int bar : {0,3,10}) {
            if (g < SOUND_GROUPS) levels.bar[g] = uint8_t(bar);
            const float v = heard(&events[i],0.8f), want = g < SOUND_GROUPS ? 0.8f * float(bar * bar) / 100 : 0.8f;
            assert(v > want - 1e-5f && v < want + 1e-5f);
        }
    }
    for (int g = 0; g <= SOUND_OTHER; ++g) assert(seen[g] > 0 || g == SOUND_MACHINES);
    {   // Sounds that share their name with another one: slime, magma cube, creeper hiss, skeleton bow, monster hurt, enderman, shulker.
        auto bar = [](uint32_t at) { return groupOf(*static_cast<void **>(gameAt(at))); };
        for (uint32_t at : {0x81DA6C4Cu,0x81DA6C58u,0x81DA6C5Cu,0x81DA6C64u,0x81DA6C78u,0x81DA6C7Cu,0x81DA6C80u,0x81DA6C84u,0x81DA69E8u,0x81DA69ECu,
                            0x81DA6C6Cu,0x81DA6C70u,0x81DA6718u,0x81DA6C3Cu,0x81DA690Cu,0x81DA6904u,0x81DA67A8u,0x81DA6C00u,0x81DA6660u}) assert(bar(at) == SOUND_MONSTERS);
        for (uint32_t at : {0x81DA6B1Cu,0x81DA6B18u,0x81DA6B0Cu,0x81DA6B24u,0x81DA6648u}) assert(bar(at) == SOUND_YOU);          // hurt, dead, falls, bow
        for (uint32_t at : {0x81DA66F4u,0x81DA6894u,0x81DA68A8u,0x81DA6BB0u,0x81DA6CF8u,0x81DA6E00u}) assert(bar(at) == SOUND_STEPS);  // walking
        for (uint32_t at : {0x81DA6D10u,0x81DA6840u,0x81DA6CE8u,0x81DA6C48u}) assert(bar(at) == SOUND_BLOCKS);                  // TNT, explosion, mining, slime block
        assert(bar(0x81DA69B8) == SOUND_WEATHER && bar(0x81DA6D28) == SOUND_OTHER);                                            // lightning, menu click
    }
    assert(levels.engine == &state && groupOf(&stray) == SOUND_OTHER);
    {   // Music has no info at all.
        bool is3D; float x, y, z, out = 0;
        original = 0.7f;
        update(&state,nullptr,&is3D,1,&x,&y,&z,&out);
        assert(out == 0.7f);
    }
    for (int g = 0; g < SOUND_GROUPS; ++g) if (SOUND_SAMPLE[g]) assert(groupOf(*static_cast<void **>(gameAt(SOUND_SAMPLE[g]))) == g);
    // The page. No engine, so nothing is played on the PC.
    levels.engine = nullptr;
    assert(page.entry_count == 27);
    for (int g = 0; g < SOUND_GROUPS; ++g) {
        auto click = [&](int part) { entries[part * SOUND_GROUPS + g].func(entries[part * SOUND_GROUPS + g].funcArg); };
        levels.bar[g] = 10; label(g);
        const int start = saves;
        click(2);
        assert(levels.bar[g] == 10 && saves == start);          // already full
        for (int k = 9; k >= 0; --k) { click(1); assert(levels.bar[g] == k); }
        click(1);
        assert(!levels.bar[g] && saves == start + 10 && rows[g][0] == PAGE_LACKING);
        click(2); click(2); click(2);
        assert(levels.bar[g] == 3 && rows[g][0] == PAGE_PICTURE && std::string(rows[g]).substr(4) == std::string(NAMES[g]) + "\t3");
        click(0); assert(!levels.bar[g]);
        click(0); assert(levels.bar[g] == 3);                   // back to where it was
        assert(entries[SOUND_GROUPS + g].name == rows[g] && entries[2 * SOUND_GROUPS + g].name == rows[g]);
    }
    const int samples = levels.sample;
    entries[2 * SOUND_GROUPS + SOUND_MACHINES].func(entries[2 * SOUND_GROUPS + SOUND_MACHINES].funcArg);
    assert(levels.sample == samples + 1);
    open(nullptr);
    assert(shown == 1);
    // The settings file.
    char text[640];
    for (int turn = 0; turn < 200; ++turn) {
        uint8_t want[SOUND_GROUPS];
        for (int g = 0; g < SOUND_GROUPS; ++g) levels.bar[g] = want[g] = uint8_t((turn * 7 + g * 5) % 11);
        assert(formatSettings(text,sizeof text) > 0);
        for (auto &b : levels.bar) b = 10;
        readSettings(text);
        assert(!std::memcmp(want,levels.bar,sizeof want));
    }
    assert(std::strlen(text) < 600);
    for (auto &b : levels.bar) b = 10;
    readSettings("Machine sounds=1\nVolumes=ABC\nVolumes=ABCDEFGHZ\nVolumes=\nMachine sounds=\n");
    for (auto b : levels.bar) assert(b == 10);
    readSettings("Volumes=ABCDEFGHI\r\nAuto jump=1\n");
    for (int g = 0; g < SOUND_GROUPS; ++g) assert(levels.bar[g] == g);
    assert(featureEnabled(F_JUMP));
    levels.bar[SOUND_MACHINES] = 10;
    readSettings("Machine sounds=0\r\n");                       // switched off before the update
    assert(levels.bar[SOUND_MACHINES] == 0);
    std::printf("PASS  Volume bars: %d sound events in 9 groups, the page, 200 settings files\n",int(SOUND_EVENTS));
}
