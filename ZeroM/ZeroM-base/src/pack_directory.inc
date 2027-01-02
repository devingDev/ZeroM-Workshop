#include "pack_index.h"

// Native providers are resolved before startup. The directory closes before Studio
// assigns its first ID. A lookup on the render/server threads never scans
// the disk or a plugin list, even when the reader is absent.
static PackIndex nativePacks;
static const ZeroMPacks *projects;
static const ZeroMCrops *growers;
static unsigned char fixedMissing[4096 / 8];
static int directorySealed;

#include "native_directory.inc"

static const ZeroMPacks *projectReader(void) {
    const ZeroMPacks *p = (const ZeroMPacks *)getService(ZEROM_PROJECTS_SERVICE);
    return p && p->version >= 1 && p->bytes >= sizeof(*p) &&
        p->submit && p->find && p->identify && p->fromState && p->blockFor ? p : NULL;
}
static void sealPacks(void) {
    if (directorySealed) return;
    projects = projectReader();
    void *(*byId)(int) = (void *(*)(int))(gameText + OFF_ITEM_BYID + OFF_ITEM_BYID_THUMB);
    unsigned absent = 0;
    for (unsigned i = 0; i < PACK_BUCKETS; ++i) {
        const ZeroMFixed *e = nativePacks.names[i];
        if (!e || byId(e->item)) continue;
        fixedMissing[e->item >> 3] |= (1u << (e->item & 7));
        ++absent;
        logInfo("named content missing item %s = %u",e->key,e->item);
    }
    directorySealed = 1;
    logInfo("named content: %u native keys, %u missing, Studio %s",
        nativePacks.used,absent,projects ? "available" : "absent");
}
static int bindPacks(const ZeroMFixed *entries, uint32_t count) {
    if (entries && count<=PACK_NATIVE_LIMIT) for (unsigned i=0;i<count;++i) {
        const ZeroMFixed *e=entries+i;
        if (nativeRecord(e->key) || (e->block && nativeFamilyNumber(e->block)) ||
            nativeItemNumber(e->item) || nativeFamilyNumber(e->item < 256 ? e->item : (int)e->item - 768)) {
            logInfo("Static binding overlaps managed native content");
            return -1;
        }
    }
    if (directorySealed || packRegisterGroup(&nativePacks,entries,count) != 0) {
        logInfo("REFUSED conflicting, invalid or late content group (%u entries)",count);
        return -1;
    }
    return 0;
}
static const char *submitProject(const char *data,uint32_t size) {
    if (directorySealed) return "Registration closed";
    const ZeroMPacks *reader = projectReader();
    return reader ? reader->submit(data,size) : "Install matching zeromkit reader";
}
static int describeFixed(const ZeroMFixed *e,ZeroMPackEntry *out) {
    int missing = !!(fixedMissing[e->item >> 3] & (1u << (e->item & 7)));
    int allocated = nativeEntryIndex(e);
    if (allocated >= 0 && nativeLive->missing[allocated]) missing = 1;
    *out = (ZeroMPackEntry){ e->key, e->name, e->item, e->variant, e->block,
                            missing, allocated >= 0 ? ZEROM_PACK_NATIVE : ZEROM_PACK_FIXED };
    return 1;
}
static int findPack(const char *name, ZeroMPackEntry *out) {
    if (!out || !directorySealed || !packKeyValid(name)) return 0;
    const ZeroMFixed *e = *packNamedSlot(&nativePacks,name);
    if (e) return describeFixed(e,out);
    const NativeRecord *r = nativeRecord(name);
    if (r) {
        /* Family keys are reserved and are never usable recipe ingredients. */
        *out = (ZeroMPackEntry){r->key,r->key,0,0,r->number,1,ZEROM_PACK_NATIVE};
        return 1;
    }
    return projects && projects->find(name,out);
}
static int identifyPack(int id,int variant,ZeroMPackEntry *out) {
    if (!out || !directorySealed || id <= 0 || variant < 0) return 0;
    const ZeroMFixed *e = packNativeItem(&nativePacks,id,variant);
    return e ? describeFixed(e,out) : projects && projects->identify(id,variant,out);
}
static void *packBlock(int id,const void *object) {
    if (!object || !directorySealed || id <= 0) return NULL;
    /* Resolve a declared native family through the registry. Never assume
     * the object passed by a plugin has a BlockItem layout. */
    int block = id < 256 ? id : id - 768;
    if (nativeLive && block > 0 && block < nativeLimit && nativeCompanion(block) == id && nativeLive->paired[block]) {
        // Some families have no published variant zero, e.g. supply crates.
        void *(*byId)(int) = (void *(*)(int))(gameText + OFF_ITEM_BYID + OFF_ITEM_BYID_THUMB);
        char *registry = *(char **)(gameData+(0x81DB83D0-0x81DA4000));
        return registry && byId(id) == object ? *(void **)(registry+0xB4+block*4) : NULL;
    }
    return projects ? projects->blockFor(id,object) : NULL;
}
static int packFromState(int code,ZeroMPackEntry *out) {
    if (!out || !directorySealed || code <= 0) return 0;
    const ZeroMFixed *e = *packNumberSlot(nativePacks.states,code >> 4,code & 15,1);
    if (e) return describeFixed(e,out);
    if (projects && projects->fromState(code,out)) return 1;
    // Crop families have no BlockItem. Expose the seed key and the crop's
    // title for each of its four stages, independent of provider or slot.
    const ZeroMPlant *plant = growers ? growers->byState(code) : NULL;
    if (!plant || !plant->plant) return 0;
    e = packNativeItem(&nativePacks,plant->plant,0);
    if (!e || !describeFixed(e,out)) return 0;
    out->block = code >> 4;
    out->name = plant->name;
    out->flags |= ZEROM_PACK_CROP;
    return 1;
}
const char *packBlockLabel(int code) {
    ZeroMPackEntry e;
    if (!packFromState(code,&e) || e.missing) return NULL;
    return e.name;
}
static ZeroMPacks packDirectory = {
    1, sizeof(ZeroMPacks), submitProject, findPack, identifyPack, packBlock, packFromState, bindPacks
};
