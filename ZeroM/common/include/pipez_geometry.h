#pragma once
#include "pipez_water.h"
#include "reactor_shell.h"

namespace pipez {
static inline bool slim(int data) { return (unsigned)data <= 6 || data == 9; }
static inline bool joins(int data,int code)
{
    int id = code >> 4, other = code & 15;
    if (id == ZM_BLOCK_PIPEZ) {
        if (other == SINK) return data == 3 || data == 5;
        if (other > 13) return false;
        if (other >= 8 || data == 5 || data == 9 || other == 5) return true;
        if (data >= 2 && data <= 4) return data == other;
        return other == 0 || other == 1 || other == 6;
    }
    if (id == ZM_BLOCK_MACHINES || id == ZM_BLOCK_INDUSTRY || id == ZM_BLOCK_WORKSHOP) return true;
    if (coke::part(code) || foundry::part(code)) return data < 2 || data > 4;       // items only, anywhere on the oven
    if (fission::part(code)) return data != 4;               // the reactor has no use for gas
    if (id == 8 || id == 9) return renewableWater(code) && (data == 3 || data == 5);
    if (data >= 2 && data <= 4) return false;
    return id==23 || id==54 || id==61 || id==62 || id==146 || id==154 || id==158 ||
           (id>=219 && id<=234);
}
// Renderer bounds are interleaved min/max pairs in X,Y,Z order.
struct Bounds { float v[6]; };
static inline int bound(int side) {
    const int index[] = {2,3,4,5,0,1};
    return index[side];
}
static inline Bounds span(unsigned connections) {
    Bounds b = {{.25f,.75f,.25f,.75f,.25f,.75f}};
    for (int d=0; d<6; ++d)
        if (connections & (1u<<d)) b.v[bound(d)] = float(d&1);
    return b;
}
// A Waystone is a pillar 80 percent of a block wide and two blocks high. The
// last five texels of the top half step in to a point, one per layer.
template<class Draw> static void pillar(bool top,Draw draw)
{
    const float lo=.1f, hi=.9f;
    draw(Bounds{{lo,hi,0,top ? .6875f : 1.f,lo,hi}});
    for (int i=0; top && i<5; ++i) {
        float in=lo+.07f*float(i+1);
        draw(Bounds{{in,1-in,.0625f*float(11+i),.0625f*float(12+i),in,1-in}});
    }
}
// One box for straight runs. Branches meet the central piece without
// overlapping outer surfaces, including when all six sides are connected.
template<class Draw> static void mesh(unsigned mask,Draw draw)
{
    unsigned through = 0;
    for (unsigned pair=3; pair<=48; pair<<=2) {
        if ((mask&pair)==pair) { through=pair; break; }
        if (mask&pair) through=mask&pair;
    }
    draw(span(through));
    for (int d=0;d<6;++d)
        if ((mask & ~through) & (1u<<d)) {
            Bounds b=span(1u<<d);
            b.v[bound(d^1)] = (d&1) ? .75f : .25f;
            draw(b);
        }
}
}
