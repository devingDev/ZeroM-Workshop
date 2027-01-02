// EU 1.84 BlockRenderer. Read the neighbourhood through the supplied
// LevelSource (a render-region snapshot), never the live server level.
#include "../../common/include/pipez_geometry.h"

// EU 1.84 ColoredBlock::getTexture. World draws delegate to slot 134 too.
// The unused red clay sprite is the basin. Read it from the block on each
// lookup so resource-pack changes cannot leave a stale atlas pointer.
static const int SLOT_FACE_TEXTURE = 134, SINK_BASIN_SPRITE = 14;
using TextureFn = void *(*)(void *, void *, void *);
static TextureFn originalTexture;
static bool sinkTopReady;
static void *pipeTexture(void *self, void *face, void *state)
{
    // Both halves of a Waystone wear its own sprite.
    if (state && wsids::localState(field<int>(state, 8)) == ((PIPE_ID << 4) | V_WAYTOP))
        if (void *stone = field<void *>(self, 0x8C + 4 * V_WAYSTONE)) return stone;
    if (sinkTopReady && state && wsids::localState(field<int>(state, 8)) == ((PIPE_ID << 4) | V_SINK) && face && face == direction(1)) {
        if (void *basin = field<void *>(self, 0x8C + 4 * SINK_BASIN_SPRITE))
            return basin;
    }
    return originalTexture(self, face, state);
}

static void *worldRenderRef;
static int links(void *source,const BlockPos *p,int data)
{
    int mask=0;
    if (!source || !p) return 0;
    auto read=vslot<void *(*)(void *,const BlockPos *)>(source,7);
    for (int d=0;d<6;++d) {
        BlockPos q={p->x+DX[d],p->y+DY[d],p->z+DZ[d]};
        if (q.y<0 || q.y>255) continue;
        void *state=read(source,&q);
        if (state && pipez::joins(data,wsids::localState(field<int>(state,8)))) mask |= 1<<d;
    }
    return mask;
}
static bool renderInWorld(void *r,void *state,const BlockPos *pos,void *actual,void *entity)
{
    int code=state ? wsids::localState(field<int>(state,8)) : -1;
    bool stone=code==(PIPE_ID<<4|V_WAYSTONE) || code==(PIPE_ID<<4|V_WAYTOP);
    if ((code>>4)!=PIPE_ID || !(stone || pipez::slim(code&15)) || !field<void *>(r,4) || field<bool>(r,0x2C))
        return ZEROM_NEXT(renderInWorld,worldRenderRef,r,state,pos,actual,entity);
    int mask=stone ? 0 : links(field<void *>(r,4),pos,code&15);
    // Match the native fence renderer's shape fields and simple lit box
    // draw. Restore every flag, including face culling, for the next block.
    auto &shape=field<pipez::Bounds>(r,0x14);
    auto saved=shape;
    bool outside=field<bool>(r,0x2D), all=field<bool>(r,0x11);
    field<bool>(r,0x11)=true;
    field<bool>(r,0x2D)=true;
    auto box=gameFn<bool (*)(void *,void *,const BlockPos *)>(0x816E49EE);
    bool rendered=false;
    auto draw=[&](const pipez::Bounds &b) {
        shape=b;
        rendered |= box(r,state,pos);
    };
    if (stone) pipez::pillar((code&15)==V_WAYTOP,draw);
    else pipez::mesh(mask,draw);
    shape=saved;
    field<bool>(r,0x11)=all;
    field<bool>(r,0x2D)=outside;
    return rendered;
}

// One selection box per connection mask. Stable addresses are required by
// the native shape getter. No render-thread allocation or mutable cache.
struct PipeShape { double x0,y0,z0,x1,y1,z1; };
static PipeShape shapes[64];
static PipeShape stoneShape={.1,0,.1,.9,1,.9};
static void *pipeShape(void *self,void *state,void *source,const BlockPos *pos)
{
    int data=state ? field<int>(state,8)&15 : -1;
    if (data==V_WAYSTONE || data==V_WAYTOP) return &stoneShape;
    if (!pipez::slim(data)) return gameFn<void *(*)(void *,void *,void *,const BlockPos *)>(0x8105FA74)(self,state,source,pos);
    return &shapes[links(source,pos,data)];
}
static bool pipeSolid(void *,void *state)
{
    int data=state ? field<int>(state,8)&15 : 0;
    return state && !pipez::slim(data) && data!=V_WAYSTONE && data!=V_WAYTOP;
}
static void setupMesh()
{
    for (int i=0;i<64;++i) {
        auto b=pipez::span(i);
        shapes[i]={b.v[0],b.v[2],b.v[4],b.v[1],b.v[3],b.v[5]};
    }
    worldRenderRef=zm->hookGameFunction(0x8171E954,reinterpret_cast<void *>(renderInWorld));
}
