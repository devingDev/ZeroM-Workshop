#pragma once
#include <stdint.h>

/* Optional declaration for code that implements its own registration.
 * For a Studio item or block use zerom.packs.v1 submit() instead.
 *
 * Put ZEROM_NATIVE_INFO in GameModInfo.version and a ZeroMNativeManifest*
 * in GameModInfo.data. All arrays and strings belong to the module and
 * live until unload. The loader resolves ALL manifests before start().
 * Check assigned->item or assigned->block for zero on older loaders.
 * Numeric assignments are installation-specific. Never serialize pointers
 * or distribute a player's allocation files. */
#define ZEROM_NATIVE_INFO 0x5a4e0100u
#define ZEROM_NATIVE_ABI 1u
enum ZeroMNativeKind {
    ZEROM_NATIVE_ITEM = 1,   /* regular item or tool, all damage values */
    ZEROM_NATIVE_BLOCK,      /* entire block family and an inventory item */
    ZEROM_NATIVE_FAMILY,     /* reserve a family, e.g. for growth stages */
    ZEROM_NATIVE_VARIANT     /* named state within a declared family */
};

typedef struct ZeroMNativeId {
    int item, block, variant;
} ZeroMNativeId;

typedef struct ZeroMNativeClaim {
    const char *key, *name;
    ZeroMNativeId *assigned; /* optional writable result */
    const char *family;      /* VARIANT only, key of this module's FAMILY */
    uint32_t kind;
    uint32_t variant;        /* VARIANT only, 0..15 */
} ZeroMNativeClaim;

typedef struct ZeroMNativeManifest {
    uint32_t version, bytes;
    const ZeroMNativeClaim *claims;
    uint32_t count;
} ZeroMNativeManifest;

/* Read the actual engine bound during onItemsReady. Place native blocks
 * only if their assigned family is below it. */
#define ZEROM_NATIVE_SERVICE "zerom.native.v1"
typedef struct ZeroMNativeStatus {
    uint32_t version, bytes;
    int (*familyLimit)(void);
} ZeroMNativeStatus;
