#pragma once
#include "../../common/include/zerom_packs.h"
#include <string.h>

// Immutable, mod-owned records. Open addressing keeps the in-world lookups
// independent of the number of mods. One slot is always empty. A rejected
// group unwinds in reverse insertion order, including any hash collisions.
enum { PACK_BUCKETS = 1024, PACK_NATIVE_LIMIT = 768 };
typedef struct PackIndex {
    const ZeroMFixed *names[PACK_BUCKETS], *items[PACK_BUCKETS], *states[PACK_BUCKETS];
    uint32_t used;
} PackIndex;

static int packKeyValid(const char *s) {
    if (!s || *s < 'a' || *s > 'z') return 0;
    for (int i = 1; s[i]; ++i) {
        if (i >= ZEROM_PACK_KEY_MAX) return 0;
        if ((s[i] < 'a' || s[i] > 'z') && (s[i] < '0' || s[i] > '9') && s[i] != '_') return 0;
    }
    return 1;
}
static const ZeroMFixed **packNamedSlot(PackIndex *index, const char *key) {
    uint32_t h = 0;
    for (const char *p = key; *p; ++p) h = h * 31u + (unsigned char)*p;
    unsigned slot = (h ^ (h >> 16)) & (PACK_BUCKETS - 1);
    while (index->names[slot] && strcmp(index->names[slot]->key, key))
        slot = (slot + 1) & (PACK_BUCKETS - 1);
    return &index->names[slot];
}
static const ZeroMFixed **packNumberSlot(const ZeroMFixed **table, int id, int variant, int world) {
    uint32_t n = ((uint32_t)id << 4) | (uint32_t)variant;
    unsigned slot = (uint32_t)(n * 2654435761u) >> 22;
    for (;;) {
        const ZeroMFixed *p = table[slot];
        if (!p || ((world ? p->block : p->item) == id && p->variant == variant)) return &table[slot];
        slot = (slot + 1) & (PACK_BUCKETS - 1);
    }
}
static int packRegisterGroup(PackIndex *index, const ZeroMFixed *list, uint32_t count) {
    if (!list || !count || count > PACK_NATIVE_LIMIT - index->used) return -1;
    uint32_t i = 0;
    for (; i < count; ++i) {
        const ZeroMFixed *entry = list + i;
        if (!packKeyValid(entry->key) || !entry->name || !*entry->name ||
            !entry->item || entry->item > 4095 || entry->variant > 15 ||
            (!entry->block && entry->variant)) break;
        const ZeroMFixed **key = packNamedSlot(index,entry->key);
        const ZeroMFixed **item = packNumberSlot(index->items,entry->item,entry->variant,0);
        const ZeroMFixed **state = entry->block ?
            packNumberSlot(index->states,entry->block,entry->variant,1) : NULL;
        if (*key || *item || (state && *state)) break;
        // A normal tool owns every damage value of its item number.
        if (entry->variant) {
            const ZeroMFixed *base = *packNumberSlot(index->items,entry->item,0,0);
            if (base && !base->block) break;
        } else if (!entry->block) {
            int v = 1;
            while (v < 16 && !*packNumberSlot(index->items,entry->item,v,0)) ++v;
            if (v != 16) break;
        }
        *key = *item = entry;
        if (state) *state = entry;
    }
    if (i != count) {
        while (i) {
            const ZeroMFixed *p = &list[--i];
            *packNamedSlot(index,p->key) = NULL;
            *packNumberSlot(index->items,p->item,p->variant,0) = NULL;
            if (p->block) *packNumberSlot(index->states,p->block,p->variant,1) = NULL;
        }
        return -1;
    }
    index->used += count;
    return 0;
}
static const ZeroMFixed *packNativeItem(PackIndex *index, int id, int variant) {
    if (id <= 0 || id > 4095 || variant < 0) return NULL;
    const ZeroMFixed *base = *packNumberSlot(index->items,id,0,0);
    if (!variant || (base && !base->block)) return base;
    return variant <= 15 ? *packNumberSlot(index->items,id,variant,0) : NULL;
}
