#pragma once
#include <stdint.h>
#include <string.h>

// API v9. The loader owns the names and publishes them from the startup
// thread. Keep the lookup index separate so unoccupied slots cost one byte.
// A module may replace a registered pointer. Never cache it in a caller.
enum { SERVICE_CAPACITY = 192, SERVICE_BYTES = 32, SERVICE_SLOTS = 512 };
typedef struct ServiceTable {
    char names[SERVICE_CAPACITY][SERVICE_BYTES];
    void *apis[SERVICE_CAPACITY];
    uint8_t index[SERVICE_SLOTS]; // record number + 1, zero terminates a probe
    int count;
} ServiceTable;

static inline int serviceBucket(const char *name)
{
    if (!name || !*name) return -1;
    unsigned h = 0;
    for (int i = 0; i < SERVICE_BYTES; ++i) {
        unsigned char ch = (unsigned char)name[i];
        if (!ch) return (int)(h & (SERVICE_SLOTS-1));
        h = h * 33u + ch;
    }
    return -1; // never let two overlong names alias the same service
}

static inline int serviceFind(const ServiceTable *table, const char *name, int *vacant)
{
    int slot = serviceBucket(name);
    if (slot < 0) return -1;
    for (int n = 0; n <= SERVICE_CAPACITY; ++n) {
        int record = __atomic_load_n(&table->index[slot],__ATOMIC_ACQUIRE) - 1;
        if (record < 0) {
            if (vacant) *vacant = slot;
            return -1;
        }
        if (!strcmp(table->names[record],name)) return record;
        slot = (slot+1) & (SERVICE_SLOTS-1);
    }
    return -1;
}

static inline int serviceSet(ServiceTable *table, const char *name, void *api)
{
    int vacant = -1;
    int record = serviceFind(table,name,&vacant);
    if (record < 0) {
        if (vacant < 0 || table->count == SERVICE_CAPACITY) return -1;
        record = table->count++;
        // serviceBucket already checked that the terminating NUL fits.
        memcpy(table->names[record],name,strlen(name)+1);
    }
    __atomic_store_n(&table->apis[record],api,__ATOMIC_RELEASE);
    if (vacant >= 0)
        __atomic_store_n(&table->index[vacant],(uint8_t)(record+1),__ATOMIC_RELEASE);
    return 0;
}

static inline void *serviceGet(const ServiceTable *table, const char *name)
{
    int record = serviceFind(table,name,NULL);
    return record < 0 ? NULL : __atomic_load_n(&table->apis[record],__ATOMIC_ACQUIRE);
}
