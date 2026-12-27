#pragma once
// The volume bars of the Extras mod, for every mod that makes its own sound. Service SOUND_LEVELS.
#include <stdint.h>
#define SOUND_LEVELS "extras.volumes.v1"
enum SoundGroup {
    SOUND_VILLAGERS, SOUND_ANIMALS, SOUND_MONSTERS, SOUND_YOU, SOUND_STEPS, SOUND_BLOCKS, SOUND_MACHINES, SOUND_WEATHER, SOUND_NATURE,
    SOUND_GROUPS, SOUND_OTHER = SOUND_GROUPS        // menus, music, records: the game's own sliders
};
enum { SOUND_FULL = 10 };
typedef struct SoundLevels {
    uint8_t bar[SOUND_GROUPS];      // 0 to 10
    uint8_t sample;                 // counts up when the machine bar moved: let it be heard once
    void *engine;                   // the game's SoundEngine, null until its first sound
} SoundLevels;
// Half a bar should sound half as loud, so the strength falls faster than the bar.
static inline float soundStrength(int bar) { return bar <= 0 ? 0.0f : bar >= SOUND_FULL ? 1.0f : (float)(bar * bar) / (float)(SOUND_FULL * SOUND_FULL); }
