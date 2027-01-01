#include "pack_index.h"

// Fixed native groups are registered in start() and sealed before Studio
// assigns its first ID. A lookup on the render/server threads never scans
// the disk or a plugin list, even when the reader is absent.
static PackIndex nativePacks;
static const ZeroMPacks *projects;
static unsigned char fixedMissing[4096 / 8];
static int directorySealed;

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
    *out = (ZeroMPackEntry){ e->key, e->name, e->item, e->variant, e->block, missing, ZEROM_PACK_FIXED };
    return 1;
}
static int findPack(const char *name, ZeroMPackEntry *out) {
    if (!out || !directorySealed || !packKeyValid(name)) return 0;
    const ZeroMFixed *e = *packNamedSlot(&nativePacks,name);
    return e ? describeFixed(e,out) : projects && projects->find(name,out);
}
static int identifyPack(int id,int variant,ZeroMPackEntry *out) {
    if (!out || !directorySealed || id <= 0 || variant < 0) return 0;
    const ZeroMFixed *e = packNativeItem(&nativePacks,id,variant);
    return e ? describeFixed(e,out) : projects && projects->identify(id,variant,out);
}
static void *packBlock(int id,const void *object) {
    return projects && object ? projects->blockFor(id,object) : NULL;
}
static int packFromState(int code,ZeroMPackEntry *out) {
    if (!out || !directorySealed || code <= 0) return 0;
    const ZeroMFixed *e = *packNumberSlot(nativePacks.states,code >> 4,code & 15,1);
    return e ? describeFixed(e,out) : projects && projects->fromState(code,out);
}
const char *packBlockLabel(int code) {
    ZeroMPackEntry e;
    return projects && projects->fromState(code,&e) ? e.name : NULL;
}
static ZeroMPacks packDirectory = {
    1, sizeof(ZeroMPacks), submitProject, findPack, identifyPack, packBlock, packFromState, bindPacks
};
