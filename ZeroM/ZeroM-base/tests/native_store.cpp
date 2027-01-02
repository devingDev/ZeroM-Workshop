#include "../include/native_store.h"
#include <cassert>
#include <cstdio>
#include <string>

static NativeFiles files;
static NativePlan plan;
static NativeBook disk[2];
static int sizes[]={-1,-1}, failAt, writes;
static int fetch(int i,NativeBook *out)
{
    if (sizes[i]>0) memcpy(out,&disk[i],size_t(sizes[i]));
    return sizes[i];
}
static int store(int i,const NativeBook *b,size_t size)
{
    if (++writes==failAt) size/=2;
    sizes[i]=int(size);
    memcpy(&disk[i],b,size);
    return 1;
}
static void checkStudio(const std::string &data,bool valid,bool conflict)
{
    for (size_t stride=1;stride<=data.size();++stride) {
        NativeStudioCheck s={};
        for (size_t i=0;i<data.size();i+=stride)
            nativeScanStudio(&plan,&s,data.data()+i,(i+stride>data.size()?data.size()-i:stride));
        assert((s.done && !s.broken)==valid);
        if(valid) assert(!!s.conflict==conflict);
    }
}
static std::string studio(const std::string &data)
{
    uint32_t hash=2166136261u;
    for(char c:data) hash=(hash^(uint8_t)c)*16777619u;
    char footer[13];
    snprintf(footer,sizeof footer,"#%08x\n",hash);
    return data+footer;
}
int main()
{
    const ZeroMNativeClaim fields[]={{"rose","Rose",nullptr,nullptr,ZEROM_NATIVE_ITEM,0},
                                      {"cherry","Cherry",nullptr,nullptr,ZEROM_NATIVE_BLOCK,0}};
    ZeroMNativeManifest m={1,sizeof m,fields,1};
    assert(!nativeRestore(&files,&plan,fetch));
    assert(!nativeCollect(&plan,&m)&&!nativeAssign(&plan));
    assert(nativeCommit(&files,&plan.book,fetch,store)&&writes==2);
    assert(!nativeRestore(&files,&plan,fetch));
    assert(nativeCommit(&files,&plan.book,fetch,store)&&writes==2);
    disk[1].checksum++;
    assert(!nativeRestore(&files,&plan,fetch)&&files.current==0);
    assert(nativeCommit(&files,&plan.book,fetch,store)&&writes==3);
    m.count=2;
    assert(!nativeRestore(&files,&plan,fetch));
    assert(!nativeCollect(&plan,&m)&&!nativeAssign(&plan));
    failAt=4;
    assert(!nativeCommit(&files,&plan.book,fetch,store));
    assert(!nativeRestore(&files,&plan,fetch)&&plan.book.count==1);
    assert(!nativeCollect(&plan,&m)&&!nativeAssign(&plan));
    failAt=6;
    assert(!nativeCommit(&files,&plan.book,fetch,store));
    assert(!nativeRestore(&files,&plan,fetch)&&plan.book.count==2);
    assert(nativeCommit(&files,&plan.book,fetch,store));
    assert(!memcmp(disk,disk+1,nativeBytes(2)));
    sizes[0]=-2; assert(nativeRestore(&files,&plan,fetch));
    sizes[0]=sizes[1];
    disk[1].rows[0].key[0]='n';
    disk[1].checksum=nativeChecksum(&disk[1]);
    assert(nativeRestore(&files,&plan,fetch));
    disk[1].checksum++;disk[0].checksum++;
    assert(nativeRestore(&files,&plan,fetch));
    sizes[0]=-1;assert(nativeRestore(&files,&plan,fetch));
    sizes[1]=-1;
    assert(!nativeRestore(&files,&plan,fetch));
    assert(!nativeCollect(&plan,&m)&&!nativeAssign(&plan));
    checkStudio(studio("ZBK1\n00=0:cherry\n"),true,true);
    checkStudio(studio("ZBK2\nP00=1029\nB000=0:rosebud\nI3072=00:daisy\n"),true,false);
    checkStudio(studio("ZBK3\nP312=2550\nB5007=8:stone\nI3072=00:rose\n"),true,true);
    checkStudio(studio("ZBK3\nI3072=00:rose\n")+"!",false,false);
    checkStudio("ZBK3\n#12345678\n",false,false);
    checkStudio(studio("ZBK4\nC4992=0:cherry\nI3072=00:petal\n"),true,true);
    checkStudio(studio("ZBK4\nC4992=0:fern\nI3072=00:petal\n"),true,false);
    checkStudio(studio("ZBK5\nC4992=0:fern\n"),false,false);
    puts("Native persistence: mirrored writes, interruption, divergent histories, no-op, ZBK1/2/3/4 passed");
}
