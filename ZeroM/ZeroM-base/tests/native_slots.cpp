#include "../include/native_slots.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <random>
#include <vector>

static NativePlan a,b;
static ZeroMNativeManifest owner(const ZeroMNativeClaim *list, unsigned n)
{
    ZeroMNativeManifest m = {ZEROM_NATIVE_ABI,sizeof(ZeroMNativeManifest),list,n};
    return m;
}
static const NativeRecord &find(NativePlan &p,const char *key)
{
    auto slot=*nativeSlot(&p,key);
    assert(slot && slot<=p.book.count);
    return p.book.rows[slot-1];
}
static void valid(NativePlan &p, const NativeBook &n)
{
    assert(nativeRead(&p,&n,nativeBytes(n.count)));
}
int main()
{
    static_assert(sizeof(NativeRecord)==32,"Vita allocation file layout");
    ZeroMNativeClaim world[] = {
        {"fridge","Fridge",nullptr,"appliances",ZEROM_NATIVE_VARIANT,15},
        {"boots","Boots",nullptr,nullptr,ZEROM_NATIVE_ITEM,0},
        {"appliances","Appliances",nullptr,nullptr,ZEROM_NATIVE_FAMILY,0},
        {"stove","Stove",nullptr,"appliances",ZEROM_NATIVE_VARIANT,0}
    };
    ZeroMNativeClaim other[] = {
        {"teacup","Teacup",nullptr,nullptr,ZEROM_NATIVE_ITEM,0},
        {"oak_bench","Bench",nullptr,nullptr,ZEROM_NATIVE_BLOCK,0},
    };
    auto m=owner(world,4),n=owner(other,2);
    ZeroMNativeId result = {};
    other[0].assigned = other[1].assigned = &result;
    assert(nativeCollect(&b,&n) && !strcmp(b.problem,"oak_bench"));
    assert(!b.book.count && !result.item);
    other[0].assigned = other[1].assigned = nullptr;
    assert(!nativeCollect(&a,&n) && !nativeCollect(&a,&m) && !nativeAssign(&a));
    assert(find(a,"boots").number!=find(a,"teacup").number);
    assert(find(a,"fridge").number==find(a,"stove").number);
    assert(nativeId(&find(a,"fridge")).item==nativeCompanion(find(a,"appliances").number));
    assert(find(a,"fridge").number!=find(a,"oak_bench").number);
    std::mt19937 rand(354);
    for(int round=0;round<300;++round) {
        std::shuffle(world,world+4,rand);
        if (round%2) std::swap(other[0],other[1]);
        memset(&b,0,sizeof b);
        assert(!nativeCollect(&b,&m) && !nativeCollect(&b,&n) && !nativeAssign(&b));
        assert(!memcmp(&a.book,&b.book,sizeof a.book));
    }
    NativeBook original=a.book;
    valid(b,original);
    other[0].name="An updated name";
    assert(!nativeCollect(&b,&n) && !nativeAssign(&b));
    assert(!memcmp(&b.book,&original,sizeof original));
    assert(!b.active[*nativeSlot(&b,"boots")-1].claim);
    ZeroMNativeClaim plus[] = {
        {"aa","First in alphabet",nullptr,nullptr,ZEROM_NATIVE_ITEM,0},
        {"aaa","Another family",nullptr,nullptr,ZEROM_NATIVE_BLOCK,0}
    };
    auto extra=owner(plus,2);
    valid(b,original);
    assert(!nativeCollect(&b,&extra) && !nativeAssign(&b));
    assert(find(b,"aa").number!=find(b,"boots").number && find(b,"aaa").number!=find(b,"oak_bench").number);
    assert(nativeExtends(&b.book,&original) && !nativeExtends(&original,&b.book));
    valid(a,b.book);
    assert(!nativeCollect(&a,&n) && !nativeCollect(&a,&m) && !nativeCollect(&a,&extra) && !nativeAssign(&a));
    assert(!memcmp(&a.book,&b.book,sizeof a.book));
    for (size_t i=0;i<nativeBytes(original.count);++i) {
        NativeBook damaged=original;
        ((unsigned char *)&damaged)[i]^=0x40;
        assert(!nativeRead(&b,&damaged,nativeBytes(original.count)));
        assert(!nativeRead(&b,&original,i));
    }
    assert(!nativeRead(&b,&original,nativeBytes(original.count)+1));
    NativeBook forged=original;
    forged.rows[0].number=1;
    forged.checksum=nativeChecksum(&forged);
    assert(!nativeRead(&b,&forged,nativeBytes(original.count)));
    for(auto modification : {
        ZeroMNativeClaim{"fridge","Changed state",nullptr,"appliances",ZEROM_NATIVE_VARIANT,13},
        ZeroMNativeClaim{"boots","Block",nullptr,nullptr,ZEROM_NATIVE_BLOCK,0},
        ZeroMNativeClaim{"stolen","Foreign",nullptr,"appliances",ZEROM_NATIVE_VARIANT,9}}) {
        valid(b,original);
        auto tmp=owner(&modification,1);
        assert(!nativeCollect(&b,&tmp) && nativeAssign(&b));
    }
    valid(b,original);
    assert(!nativeCollect(&b,&m)&&!nativeCollect(&b,&m)&&nativeAssign(&b));
    ZeroMNativeClaim invalid = {"also_stove","Other",nullptr,"appliances",ZEROM_NATIVE_VARIANT,0};
    ZeroMNativeClaim rejects[]={invalid,{"appliances","Appliances",nullptr,nullptr,ZEROM_NATIVE_FAMILY,0}};
    auto dup=owner(rejects,2);valid(b,original);
    assert(!nativeCollect(&b,&dup)&&nativeAssign(&b));
    invalid.key="Wrong";
    auto bad=owner(&invalid,1);valid(b,original);assert(nativeCollect(&b,&bad));
    invalid.key="ok";invalid.variant=16;assert(nativeCollect(&b,&bad));
    bad.count=NATIVE_CAPACITY+1u;assert(nativeCollect(&b,&bad));
    unsigned families=0;
    while(nativeFamilyAt(families)) {
        int nr=nativeFamilyAt(families++);
        assert(nativeFamilyNumber(nr)&&!nativeItemNumber(nativeCompanion(nr)));
    }
    assert(families==57);
    static char keys[NATIVE_CAPACITY][24];
    static ZeroMNativeClaim rows[NATIVE_CAPACITY];
    for(unsigned i=0;i<NATIVE_CAPACITY;++i) {
        snprintf(keys[i],sizeof keys[i],"mod_%04u",i);
        rows[i].key=rows[i].name=keys[i];
        rows[i].kind=i<families ? ZEROM_NATIVE_BLOCK : ZEROM_NATIVE_ITEM;
    }
    memset(&b,0,sizeof b);
    auto full=owner(rows,NATIVE_CAPACITY);
    assert(!nativeCollect(&b,&full) && !nativeAssign(&b));
    valid(a,b.book);
    assert(!nativeCollect(&a,&extra)&&nativeAssign(&a));
    memset(&b,0,sizeof b);
    rows[families].kind=ZEROM_NATIVE_BLOCK;
    assert(!nativeCollect(&b,&full)&&nativeAssign(&b));
    assert(!nativeItemNumber(1760)&&!nativeItemNumber(2255)&&!nativeItemNumber(2267));
    puts("Native keys: 300 permutations, 57 families, capacity, damage, missing keys, conflicts and restore passed");
}
