/* Native code providers publish their declarations via getGameMod.
 * Nothing is registered with Minecraft while this file is planning.
 * On any conflict or broken history, return an error before start(). */
#include "native_store.h"
#include "workshop_bindings.h"

static const char *const nativePaths[] = {"ux0:/zerom/nativekeys.a","ux0:/zerom/nativekeys.b"};
typedef struct NativeRuntime {
    NativeBook book;
    ZeroMFixed names[NATIVE_CAPACITY];
    uint8_t missing[NATIVE_CAPACITY], paired[NATIVE_FAMILY_END];
    uint16_t byKey[PACK_BUCKETS];
    unsigned entries, extra;
} NativeRuntime;
static NativeRuntime *nativeLive;
WorkshopIds workshopIds;
static int nativeFailed;

static int readNativeFile(int i, NativeBook *b)
{
    SceUID fd = sceIoOpen(nativePaths[i],SCE_O_RDONLY,0);
    if (fd < 0) return (uint32_t)fd == 0x80010002u ? -1 : -2;
    size_t used = 0;
    int n = 0;
    while (used < sizeof *b) {
        n = sceIoRead(fd,(char *)b+used,sizeof *b-used);
        if (n <= 0) break;
        used += n;
    }
    char more;
    if (used == sizeof *b) n=sceIoRead(fd,&more,1);
    if (sceIoClose(fd) < 0 || n < 0) return -2;
    return n ? 0 : (int)used;
}
static int writeNativeFile(int i, const NativeBook *b, size_t n)
{
    SceUID fd = sceIoOpen(nativePaths[i],SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,0666);
    if (fd < 0) return 0;
    size_t at = 0;
    while (at < n) {
        int w = sceIoWrite(fd,(const char *)b+at,n-at);
        if (w <= 0) break;
        at += w;
    }
    return sceIoClose(fd) >= 0 && at == n;
}
static const char *studioCollision(NativePlan *p)
{
    static const char *const paths[] = {"ux0:/zerom/blockkeys.a","ux0:/zerom/blockkeys.b"};
    int valid=0, present=0;
    for (int i=0;i<2;++i) {
        SceUID fd=sceIoOpen(paths[i],SCE_O_RDONLY,0);
        if (fd < 0) {
            if ((uint32_t)fd == 0x80010002u) continue;
            return "Cannot read Studio keys";
        }
        ++present;
        NativeStudioCheck check={0};
        char data[1024];
        int n=0;
        unsigned total=0;
        while (!check.broken && (n=sceIoRead(fd,data,sizeof data)) > 0) {
            total+=n;
            if (total > 192u*1024u) {check.broken=1;break;}
            nativeScanStudio(p,&check,data,n);
        }
        if (sceIoClose(fd)<0 || n<0) return "Cannot read Studio keys";
        if (!check.done || check.broken) continue;
        ++valid;
        if (check.conflict) {
            p->problem=check.conflict;
            return "Key belongs to a Studio pack";
        }
    }
    return present && !valid ? "Restore Studio key backups" : NULL;
}
/* Only this loader owns these records. Keep reserved names for temporarily
 * removed mods. A missing variant is distinct from an absent whole item. */
static int nativeEntryIndex(const ZeroMFixed *entry)
{
    uintptr_t addr=(uintptr_t)entry;
    if (!nativeLive || addr < (uintptr_t)nativeLive->names ||
        addr >= (uintptr_t)(nativeLive->names+nativeLive->entries)) return -1;
    return (int)(entry-nativeLive->names);
}
static const NativeRecord *nativeRecord(const char *key)
{
    if (!nativeLive || !packKeyValid(key)) return NULL;
    unsigned h=0;
    for (const char *s=key;*s;++s) h=h*31u+(unsigned char)*s;
    unsigned i=(h^(h>>16)) & (PACK_BUCKETS-1);
    while (nativeLive->byKey[i]) {
        const NativeRecord *r=&nativeLive->book.rows[nativeLive->byKey[i]-1];
        if (!strcmp(r->key,key)) return r;
        i=(i+1)&(PACK_BUCKETS-1);
    }
    return NULL;
}
static int nativeLimit=CONTENT_NATIVE;
static int activeNativeLimit(void) {return nativeLimit;}
static const ZeroMNativeStatus nativeStatus={ZEROM_NATIVE_ABI,sizeof(ZeroMNativeStatus),activeNativeLimit};

static const char *nativePublish(NativePlan *p,NativeFiles *f)
{
    const char *failure=nativeAssign(p);
    if (failure) return failure;
    if (f->current<0 || p->book.count!=f->copies[f->current].count) {
        failure=studioCollision(p);
        if (failure) return failure;
    }
    if (!wsBind(&workshopIds,p)) return "Workshop key changed kind";
    NativeRuntime *rt=(NativeRuntime *)contentAllocate(sizeof *rt);
    if (!rt) return "Native key memory full";
    memset(rt,0,sizeof *rt);
    nativeLive=rt;
    memcpy(&rt->book,&p->book,nativeBytes(p->book.count));
    memcpy(rt->byKey,p->keys,sizeof rt->byKey);
    for (unsigned i=0;i<p->book.count;++i) {
        NativeRecord *r=rt->book.rows+i;
        ZeroMNativeId id=nativeId(r);
        const ZeroMNativeClaim *c=p->active[i].claim;
        if (c && id.block>=CONTENT_NATIVE) ++rt->extra;
        if (r->kind == ZEROM_NATIVE_FAMILY) continue;
        unsigned index=rt->entries++;
        rt->missing[index]=!c;
        if (c && id.block) rt->paired[id.block]=1;
        rt->names[index]=(ZeroMFixed){r->key,c ? c->name : r->key,
                                     (uint16_t)id.item,(uint16_t)id.block,(uint8_t)id.variant};
    }
    if (rt->extra && itemsReady) return "Restart to extend native blocks";
    if (rt->entries && packRegisterGroup(&nativePacks,rt->names,rt->entries))
        return "Conflicting native bindings";
    if (!nativeCommit(f,&p->book,readNativeFile,writeNativeFile))
        return "Cannot save native keys";
    for (unsigned i=0;i<p->book.count;++i) {
        const ZeroMNativeClaim *c=p->active[i].claim;
        if (c && c->assigned) *c->assigned=nativeId(p->book.rows+i);
    }
    logInfo("Native keys: %u live claims, %u saved, %u public entries",p->count,p->book.count,rt->entries);
    return NULL;
}

static void nativeError(const char *reason,const char *key)
{
    static char what[80], where[48];
    static Entry entries[]={{what,NULL,NULL,false,false},{where,NULL,NULL,false,false},
        {"Restore matching mods and key backups",NULL,NULL,false,false}};
    static Tab tab={"Native registration",entries,3,0};
    static GameModInfo meta={1,"STOP - check mods","ZeroM",NULL};
    static GameMod error={&tab,1,0,&meta,NULL};
    if (nativeFailed) return;
    nativeFailed=1;
    sceClibSnprintf(what,sizeof what,"%s",reason);
    sceClibSnprintf(where,sizeof where,"%s",key ? key : "Do not open a saved world");
    logInfo("Native registration stopped: %s (%s)",what,where);
    add_mod_entry(&error);
}
