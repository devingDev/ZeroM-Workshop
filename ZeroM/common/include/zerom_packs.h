#pragma once
#include <stdint.h>

// The loader owns the public directory. A single Studio reader collects
// named projects from disk and native mods, then completes it at startup.
#define ZEROM_PACKS_SERVICE "zerom.packs.v1"
#define ZEROM_PROJECTS_SERVICE "modkit.projects.v1"
#define ZEROM_PACK_CUBE 1u       // a plain, one-item block with no state to copy
#define ZEROM_PACK_FIXED 2u      // a native entry with an explicit engine binding
#define ZEROM_PACK_NATIVE 4u     // assigned by the native key planner
#define ZEROM_PACK_CROP 8u       // plant state, item identifies its planting input
#define ZEROM_PACK_KEY_MAX 26
typedef struct ZeroMPackEntry {
    const char *key;      // stable across installations and directory order
    const char *name;     // display only, may change
    int item, variant;    // use both to create a stack
    int block;            // 0 for a regular item
    int missing;          // reserved placeholder, never use as a recipe
    uint32_t flags;
} ZeroMPackEntry;

// For native plugins that already implement a game item or block. Both
// strings and the array must stay alive until unload. Ordinary additions
// should use submit so that the reader assigns the numbers automatically.
typedef struct ZeroMFixed {
    const char *key, *name;
    uint16_t item, block;
    uint8_t variant;
} ZeroMFixed;

typedef struct ZeroMPacks {
    uint32_t version, bytes;
    // Call during start(). NULL means accepted for validation. Conflicts
    // can still prevent registration. Input is copied before returning.
    const char *(*submit)(const char *project, uint32_t size);
    // Query at onCreativeReady or later. Each returns 1 on success.
    // Removed projects keep their keys with missing=1. Block variants are
    // exact. A standalone tool's damage does not change its identity.
    int (*find)(const char *key, ZeroMPackEntry *out);
    int (*identify)(int item, int variant, ZeroMPackEntry *out);
    // Get the actual block behind a Studio item. Never guess the layout
    // of an arbitrary item object or assume its ID is block ID + 768.
    void *(*blockFor)(int item, const void *object);
    int (*fromState)(int code, ZeroMPackEntry *out); // block * 16 + variant
    // Static native implementations only. Call during start(). The group
    // is validated as a whole. Zero on success. Does not create game items.
    int (*bind)(const ZeroMFixed *entries, uint32_t count);
} ZeroMPacks;
