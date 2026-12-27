#pragma once
#include <stddef.h>
#include "../../common/include/sound_levels.h"

// The main thread owns labels and the settings file. Gameplay reads the
// flags on the local or server thread. A successful night action clears one.
enum FeatureId {
    F_SKIP_PSN, F_SKIP_AUTOSAVE, F_SPRINT, F_JUMP, F_TREE,
    F_KEEP_INVENTORY, F_ALWAYS_DAY, F_SORT, F_VEIN, F_MAGNET, F_FOOD, F_MINIMAP, F_TERRAIN, F_SUIT_VISION, F_SUIT_SPEED, F_HARVEST, F_REFILL, F_MAP_INFO, F_SPAWNS, F_DREAMS, F_TORCH, F_WHEEL, F_STOW, F_EAT, F_AIM, F_WARN, NUM_FEATURES
};
struct Feature {
    const char *name;
    bool on;
    char label[64];
};
static Feature FEATURES[NUM_FEATURES] = {
    {"Skip PSN notice", true, ""},
    {"Skip autosave notice", true, ""},
    {"Auto sprint", true, ""},
    {"Auto jump", false, ""},
    {"Tree felling", true, ""},
    {"Keep Inventory", false, ""},
    {"Always Day", false, ""},
    {"Sort with R", true, ""},
    {"Vein mining", true, ""},
    {"Item magnet", false, ""},
    {"Food info", true, ""},
    {"Minimap", false, ""},
    {"Skip hidden land", true, ""},
    {"Suit night vision", true, ""},
    {"Suit speed and step", true, ""},
    {"Harvest crops", true, ""},
    {"Refill hand", true, ""},
    {"Map info line", true, ""},
    {"Spawn check", false, ""},
    {"Strange dreams", true, ""},
    {"Torch from pickaxe", true, ""},
    {"Item wheel", true, ""},
    {"Put away with L", true, ""},
    {"Quick eat", true, ""},
    {"Steadier aim", true, ""},
    {"Tool warning", true, ""},
};
// The volume bars, saved as one letter each: A is silent, K is full.
static SoundLevels levels = {{SOUND_FULL, SOUND_FULL, SOUND_FULL, SOUND_FULL, SOUND_FULL, SOUND_FULL, SOUND_FULL, SOUND_FULL, SOUND_FULL}, 0, NULL};
static const char VOLUMES_KEY[] = "Volumes=";

static bool featureEnabled(int i)
{
    return __atomic_load_n(&FEATURES[i].on, __ATOMIC_RELAXED);
}

// Return the old value so a server action only schedules a save on change.
static bool setFeature(int i, bool on)
{
    return __atomic_exchange_n(&FEATURES[i].on, on, __ATOMIC_RELAXED);
}

// Format a complete record before opening the settings file for replacement.
static int formatSettings(char *out, size_t size)
{
    size_t used = 0;
    for (int i = 0; i < NUM_FEATURES; ++i) {
        int n = sceClibSnprintf(out + used, size - used, "%s=%d\n", FEATURES[i].name,
                                featureEnabled(i) ? 1 : 0);
        if (n <= 0 || (size_t)n >= size - used) return 0;
        used += n;
    }
    if (size - used < sizeof VOLUMES_KEY + SOUND_GROUPS + 1) return 0;
    for (const char *p = VOLUMES_KEY; *p; ++p) out[used++] = *p;
    for (int i = 0; i < SOUND_GROUPS; ++i) out[used++] = (char)('A' + levels.bar[i]);
    out[used++] = '\n';
    out[used] = 0;
    return (int)used;
}

static bool skipKey(const char *&line, const char *last, const char *key)
{
    const char *p = line;
    for (; *key; ++key, ++p) if (p >= last || *p != *key) return false;
    line = p;
    return true;
}
static bool readVolumes(const char *line, const char *last)
{
    if (skipKey(line, last, "Machine sounds=0") && line == last) {      // the switch before there were bars
        levels.bar[SOUND_MACHINES] = 0;
        return true;
    }
    if (!skipKey(line, last, VOLUMES_KEY)) return false;
    if (last - line != SOUND_GROUPS) return true;
    for (int i = 0; i < SOUND_GROUPS; ++i) if (line[i] < 'A' || line[i] > 'A' + SOUND_FULL) return true;
    for (int i = 0; i < SOUND_GROUPS; ++i) levels.bar[i] = (uint8_t)(line[i] - 'A');
    return true;
}

// Keep the original two keys compatible. Missing, malformed or unfamiliar
// lines leave the corresponding default alone, including a partial last line.
static void readSettings(const char *line)
{
    while (*line) {
        const char *end = line;
        while (*end && *end != '\n') ++end;
        const char *last = end;
        if (last > line && last[-1] == '\r') --last;
        if (!readVolumes(line, last) && last - line >= 3 && last[-2] == '=' && (last[-1] == '0' || last[-1] == '1')) {
            for (int i = 0; i < NUM_FEATURES; ++i) {
                const char *key = FEATURES[i].name;
                const char *p = line;
                while (p < last - 2 && *key && *p == *key) { ++key; ++p; }
                if (!*key && p == last - 2) {
                    setFeature(i, last[-1] == '1');
                    break;
                }
            }
        }
        line = *end ? end + 1 : end;
    }
}
