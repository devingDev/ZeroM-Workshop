#pragma once
/* Pure startup planner shared with host tests. A saved allocation is
 * append-only. Provider order, filenames and labels are never identities.
 * No per-frame lookups or disk access. */
#include "pack_index.h"
#include "../../common/include/zerom_native.h"
#include <stddef.h>
#include <stdlib.h>

enum {
    NATIVE_FIRST_ITEM = 1472, NATIVE_ITEM_END = 2400,
    NATIVE_FIRST_EXTRA = 630, NATIVE_FAMILY_END = 672,
    NATIVE_CAPACITY = PACK_NATIVE_LIMIT,
    NATIVE_KEY_BYTES = ZEROM_PACK_KEY_MAX + 1
};

/* Slots 261, 262 and 319..629 belong to Studio. Low block families pair
 * with a like-numbered item. Higher families pair with an item at +768.
 * The extended window ends before any old Kitchen or Studio item. */
static inline int nativeFamilyAt(unsigned i)
{
    static const uint16_t first[] = {280,281,282,283,284,285,286,287,288,289,290,294,260,254,253};
    unsigned size = sizeof first / sizeof first[0];
    if (i < size) return first[i];
    return i - size < NATIVE_FAMILY_END - NATIVE_FIRST_EXTRA ?
        (int)(NATIVE_FIRST_EXTRA + i - size) : 0;
}
static inline int nativeFamilyNumber(int n)
{
    return n == 253 || n == 254 || n == 260 || (n >= 280 && n <= 290) ||
        n == 294 || (n >= NATIVE_FIRST_EXTRA && n < NATIVE_FAMILY_END);
}
static inline int nativeItemNumber(int n)
{
    /* Studio's second companion is 1760. Music discs occupy 2255..2267. */
    return n >= NATIVE_FIRST_ITEM && n < NATIVE_ITEM_END && n != 1760 &&
        (n < 2255 || n > 2267);
}
static inline int nativeCompanion(int n) { return n < 256 ? n : n + 768; }

typedef struct NativeRecord {
    char key[NATIVE_KEY_BYTES];
    uint8_t kind;
    uint16_t number; /* family for BLOCK, FAMILY and VARIANT */
    uint8_t variant, reserved;
} NativeRecord;
typedef struct NativeBook {
    uint32_t magic, count, checksum;
    NativeRecord rows[NATIVE_CAPACITY];
} NativeBook;
typedef struct NativeRequest {
    const ZeroMNativeClaim *claim;
    const ZeroMNativeManifest *owner;
} NativeRequest;
typedef struct NativePlan {
    NativeBook book;
    uint16_t keys[PACK_BUCKETS], families[NATIVE_FAMILY_END];
    uint16_t states[NATIVE_FAMILY_END];
    uint8_t items[NATIVE_ITEM_END-NATIVE_FIRST_ITEM];
    NativeRequest requests[NATIVE_CAPACITY], active[NATIVE_CAPACITY];
    unsigned count;
    const char *problem;
} NativePlan;

#define NATIVE_MAGIC 0x314b4e5au /* ZNK1, little-endian */
static inline size_t nativeBytes(uint32_t count)
{
    return offsetof(NativeBook,rows) + count * sizeof(NativeRecord);
}
static inline uint32_t nativeChecksum(const NativeBook *b)
{
    const uint8_t *p = (const uint8_t *)b->rows;
    uint32_t h = 2166136261u ^ b->count;
    for (size_t i = 0; i < b->count * sizeof(NativeRecord); ++i)
        h = (h ^ p[i]) * 16777619u;
    return h;
}
static inline uint16_t *nativeSlot(NativePlan *p, const char *key)
{
    unsigned h = 0;
    for (const char *s = key; *s; ++s) h = h * 31u + (unsigned char)*s;
    h ^= h >> 16;
    unsigned slot = h & (PACK_BUCKETS-1);
    while (p->keys[slot] && strcmp(p->book.rows[p->keys[slot]-1].key, key))
        slot = (slot+1) & (PACK_BUCKETS-1);
    return p->keys + slot;
}
static inline int nativeIndex(NativePlan *p, unsigned i)
{
    NativeRecord *r = &p->book.rows[i];
    if (r->key[ZEROM_PACK_KEY_MAX] || !packKeyValid(r->key) || r->reserved ||
        (r->kind != ZEROM_NATIVE_VARIANT && r->variant)) return 0;
    /* Only canonical records are accepted. No hidden bytes after the key. */
    for (size_t k = strlen(r->key)+1; k < sizeof r->key; ++k)
        if (r->key[k]) return 0;
    uint16_t *slot = nativeSlot(p, r->key);
    if (*slot) return 0;
    int n = r->number;
    if (r->kind == ZEROM_NATIVE_ITEM) {
        if (!nativeItemNumber(n) || p->items[n-NATIVE_FIRST_ITEM]) return 0;
        p->items[n-NATIVE_FIRST_ITEM] = 1;
    } else {
        if (!nativeFamilyNumber(n)) return 0;
        if (r->kind == ZEROM_NATIVE_BLOCK || r->kind == ZEROM_NATIVE_FAMILY) {
            if (p->families[n]) return 0;
            p->families[n] = (uint16_t)(i+1);
        } else if (r->kind == ZEROM_NATIVE_VARIANT) {
            const unsigned root = p->families[n];
            if (!root || p->book.rows[root-1].kind != ZEROM_NATIVE_FAMILY ||
                r->variant >= 16 || (p->states[n] & (1u << r->variant))) return 0;
            p->states[n] |= (uint16_t)(1u << r->variant);
        } else return 0;
    }
    *slot = (uint16_t)(i+1);
    return 1;
}
/* Caller owns the proposal. Always validate into a fresh scratch plan. */
static inline int nativeRead(NativePlan *p, const NativeBook *b, size_t size)
{
    if (size < nativeBytes(0) || size > sizeof *b || b->magic != NATIVE_MAGIC ||
        b->count > NATIVE_CAPACITY || nativeBytes(b->count) != size ||
        b->checksum != nativeChecksum(b)) return 0;
    memset(p,0,sizeof *p);
    memcpy(&p->book,b,size);
    for (unsigned i = 0; i < b->count; ++i)
        if (!nativeIndex(p,i)) return 0;
    return 1;
}
static inline int nativeExtends(const NativeBook *newer, const NativeBook *older)
{
    return newer->count >= older->count &&
        !memcmp(newer->rows, older->rows, sizeof(NativeRecord)*older->count);
}
static inline const char *nativeCollect(NativePlan *p, const ZeroMNativeManifest *m)
{
    if (!m || m->version != ZEROM_NATIVE_ABI || m->bytes < sizeof *m ||
        !m->claims || !m->count) return "Invalid native manifest";
    if (m->count > NATIVE_CAPACITY-p->count) return "Too many native entries";
    for (uint32_t i = 0; i < m->count; ++i) {
        const ZeroMNativeClaim *c = &m->claims[i];
        if (!packKeyValid(c->key) || !c->name || !*c->name ||
            c->kind < ZEROM_NATIVE_ITEM || c->kind > ZEROM_NATIVE_VARIANT ||
            (c->kind == ZEROM_NATIVE_VARIANT ?
                (!packKeyValid(c->family) || c->variant > 15) :
                (c->family != NULL || c->variant != 0)))
            return "Invalid native declaration";
        /* A copied declaration must not silently replace an earlier result.
         * The bundled catalog uses NULL and skips this startup-only check. */
        if (c->assigned) {
            for (unsigned j = 0; j < p->count; ++j)
                if (p->requests[j].claim->assigned == c->assigned) {
                    p->problem = c->key;
                    return "Native keys share one result variable";
                }
        }
        NativeRequest *q = &p->requests[p->count++];
        q->claim = c;
        q->owner = m;
    }
    return NULL;
}
static inline int nativeOrder(const void *aa, const void *bb)
{
    const ZeroMNativeClaim *a = ((const NativeRequest *)aa)->claim;
    const ZeroMNativeClaim *b = ((const NativeRequest *)bb)->claim;
    /* Allocate every parent before any child. */
    int d = (a->kind == ZEROM_NATIVE_VARIANT) - (b->kind == ZEROM_NATIVE_VARIANT);
    return d ? d : strcmp(a->key,b->key);
}
static inline const char *nativeAssign(NativePlan *p)
{
    qsort(p->requests,p->count,sizeof(NativeRequest),nativeOrder);
    unsigned nextFamily = 0;
    int nextItem = NATIVE_FIRST_ITEM;
    for (unsigned i = 0; i < p->count; ++i) {
        NativeRequest q = p->requests[i];
        const ZeroMNativeClaim *c = q.claim;
        p->problem = c->key;
        int number = 0;
        if (c->kind == ZEROM_NATIVE_VARIANT) {
            unsigned parent = *nativeSlot(p,c->family);
            if (!parent || p->book.rows[parent-1].kind != ZEROM_NATIVE_FAMILY ||
                p->active[parent-1].owner != q.owner) return "Unknown or foreign native family";
            number = p->book.rows[parent-1].number;
        }
        unsigned index = *nativeSlot(p,c->key);
        if (index) {
            const NativeRecord *r = &p->book.rows[--index];
            if (p->active[index].claim) return "Duplicate native key";
            if (r->kind != c->kind || r->variant != c->variant ||
                (number && r->number != number)) return "Native key changed type or state";
        } else {
            if (p->book.count >= NATIVE_CAPACITY) return "Native key map full";
            if (c->kind == ZEROM_NATIVE_ITEM) {
                while (nextItem < NATIVE_ITEM_END && (!nativeItemNumber(nextItem) ||
                    p->items[nextItem-NATIVE_FIRST_ITEM])) ++nextItem;
                if (nextItem >= NATIVE_ITEM_END) return "No free native item";
                number = nextItem++;
            } else if (c->kind != ZEROM_NATIVE_VARIANT) {
                do { number = nativeFamilyAt(nextFamily++); } while (number && p->families[number]);
                if (!number) return "No free native family";
            }
            index = p->book.count++;
            NativeRecord *r = &p->book.rows[index];
            memset(r,0,sizeof *r);
            memcpy(r->key,c->key,strlen(c->key)+1);
            r->number = (uint16_t)number;
            r->kind = (uint8_t)c->kind;
            r->variant = (uint8_t)c->variant;
            if (!nativeIndex(p,index)) return "Duplicate native state";
        }
        p->active[index] = q;
    }
    p->problem = NULL;
    p->book.magic = NATIVE_MAGIC;
    p->book.checksum = nativeChecksum(&p->book);
    return NULL;
}
static inline ZeroMNativeId nativeId(const NativeRecord *r)
{
    ZeroMNativeId v;
    v.block = r->kind == ZEROM_NATIVE_ITEM ? 0 : r->number;
    v.item = v.block ? nativeCompanion(v.block) : r->number;
    v.variant = r->variant;
    return v;
}
