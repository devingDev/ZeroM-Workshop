// A 16 x 16 picture of any item, drawn from the sheets the game has loaded.
// Blocks are small boxes seen from above and the front, like in a slot. No
// game calls here: the caller says where the tiles lie.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "../../common/include/workshop_recipes.h"

namespace pictures {
typedef uint16_t Pixel;            // 1 bit there, 5 bits each of blue, green and red
enum { SIDE = 16, SIZE = SIDE*SIDE };

struct Tile {                      // a tile of a sheet of 32-bit pixels
    const uint8_t *pixels;         // the sheet
    int sheetWidth, sheetHeight, x, y, w, h;
    bool bgra;
};
struct Box { uint8_t x0, y0, z0, x1, y1, z1, skin; };   // skin 0: the tiles of the look, 1 and 2: its spare ones
enum Face { TOP, FRONT, RIGHT, FACES };
struct Look {
    Tile tile[FACES];              // a flat picture uses only the first two, one over the other
    uint32_t tint[FACES];          // 0xRRGGBB
    const Box *boxes;              // null for a flat picture
    int nBoxes;
    Tile spare[2];                 // a banner's pole, the eyes of a head, the gap of a shulker box
    bool front;                    // seen straight from the front, a later box covers an earlier one
};

static bool there(const Tile &t)
{
    return t.pixels && t.w > 0 && t.h > 0 && t.x >= 0 && t.y >= 0 && t.x + t.w <= t.sheetWidth && t.y + t.h <= t.sheetHeight;
}
// u and v in sixteenths of the tile. 0 where the tile is clear.
static Pixel sample(const Tile &t, int u, int v, uint32_t tint, int light)
{
    if (!there(t)) return 0;
    u = u < 0 ? 0 : u > 15 ? 15 : u;
    v = v < 0 ? 0 : v > 15 ? 15 : v;
    const uint8_t *p = t.pixels + 4*((t.y + (2*v+1)*t.h/32)*t.sheetWidth + t.x + (2*u+1)*t.w/32);
    if (p[3] < 100) return 0;
    const unsigned r = p[t.bgra ? 2 : 0]*(tint >> 16 & 255)/255*unsigned(light) >> 8;
    const unsigned g = p[1]*(tint >> 8 & 255)/255*unsigned(light) >> 8;
    const unsigned b = p[t.bgra ? 0 : 2]*(tint & 255)/255*unsigned(light) >> 8;
    return Pixel(0x8000 | (b >> 3) << 10 | (g >> 3) << 5 | r >> 3);
}

static int solid(const Tile &t, int u, int v)     // 0..255, the same place as sample
{
    return there(t) ? t.pixels[4*((t.y + (2*v+1)*t.h/32)*t.sheetWidth + t.x + (2*u+1)*t.w/32) + 3] : 0;
}
static Pixel mix(Pixel under, Pixel over, int part)
{
    int sum = 0x8000;
    for (int k = 0; k < 15; k += 5) sum |= ((under >> k & 31)*(255-part) + (over >> k & 31)*part + 127)/255 << k;
    return Pixel(sum);
}

static void draw(const Look &look, Pixel *out)
{
    for (int py = 0; py < SIDE; ++py) for (int px = 0; px < SIDE; ++px, ++out) {
        *out = 0;
        if (!look.boxes) {
            // The second layer lies on the first. Glass lets the potion through.
            const Pixel under = sample(look.tile[0],px,py,look.tint[0],256), over = sample(look.tile[1],px,py,look.tint[1],256);
            *out = !over ? under : under ? mix(under,over,solid(look.tile[1],px,py)) : over;
            continue;
        }
        if (look.front) {
            for (int b = 0; b < look.nBoxes; ++b) {
                const Box &x = look.boxes[b];
                if (px < x.x0 || px >= x.x1 || 15-py < x.y0 || 15-py >= x.y1) continue;
                *out = x.skin ? sample(look.spare[x.skin-1],px,py,0xFFFFFF,256) : sample(look.tile[FRONT],px,py,look.tint[FRONT],256);
            }
            continue;
        }
        // Two across, one down: a ray runs along (1,1,1). Numbers are halves
        // of a sixteenth, taken at the middle of the pixel.
        const int across = 4*px+2 - 32, down = 8*py+4 - 64;
        const int start[3] = {(down+across)/2, 0, (down-across)/2};
        int limit = 1000;
        // The nearest box first. Behind a clear pixel the next one shows.
        for (int tries = 0; tries < look.nBoxes && !*out; ++tries) {
            int best = -1000, face = 0, skin = 0;
            for (int b = 0; b < look.nBoxes; ++b) {
                const Box &x = look.boxes[b];
                const int lo[3] = {2*x.x0,2*x.y0,2*x.z0}, hi[3] = {2*x.x1,2*x.y1,2*x.z1};
                int in = 1000, axis = 0, away = -1000;
                static const uint8_t order[] = {1,2,0};     // on an edge the top wins
                for (int k : order) {
                    if (hi[k]-start[k] < in) { in = hi[k]-start[k]; axis = k; }
                    if (lo[k]-start[k] > away) away = lo[k]-start[k];
                }
                if (in > away && in > best && in < limit) { best = in; face = axis; skin = x.skin; }
            }
            if (best == -1000) break;
            const int x = (start[0]+best) >> 1, y = (start[1]+best) >> 1, z = (start[2]+best) >> 1;
            const Face side = face == 1 ? TOP : face == 2 ? FRONT : RIGHT;
            const Tile &tile = skin ? look.spare[skin-1] : look.tile[side];
            const uint32_t tint = skin ? 0xFFFFFF : look.tint[side];
            *out = side == TOP ? sample(tile,x,z,tint,256)
                 : side == FRONT ? sample(tile,x,15-y,tint,216)
                                 : sample(tile,15-z,15-y,tint,168);
            limit = best;
        }
    }
}

static int apart(Pixel a, Pixel b)
{
    const int r = (a & 31) - (b & 31), g = (a >> 5 & 31) - (b >> 5 & 31), l = (a >> 10 & 31) - (b >> 10 & 31);
    return 3*r*r + 4*g*g + 2*l*l;
}
// Keep the fifteen colours that matter: common ones, and ones far from the rest.
static void pack(const Pixel *from, WorkshopPicture &to)
{
    Pixel color[SIZE];
    int many[SIZE], far[SIZE], n = 0;
    for (int i = 0; i < SIZE; ++i) if (from[i]) {
        int k = 0;
        while (k < n && color[k] != from[i]) ++k;
        if (k == n) { color[n] = from[i]; many[n] = 0; far[n++] = 1 << 14; }
        ++many[k];
    }
    int inks = 1;
    to.ink[0] = 0;
    while (inks < 16) {
        int best = -1;
        for (int k = 0; k < n; ++k) if (far[k] && (best < 0 || many[k]*far[k] > many[best]*far[best])) best = k;
        if (best < 0) break;
        to.ink[inks++] = color[best];
        for (int k = 0; k < n; ++k) { const int d = apart(color[k],color[best]); if (d < far[k]) far[k] = d; }
    }
    for (int k = inks; k < 16; ++k) to.ink[k] = 0;
    for (int i = 0; i < SIZE; ++i) {
        int ink = 0;
        for (int k = 1; from[i] && k < inks; ++k) if (!ink || apart(from[i],to.ink[k]) < apart(from[i],to.ink[ink])) ink = k;
        if (i & 1) to.pixels[i >> 1] = uint8_t(to.pixels[i >> 1] | ink << 4);
        else to.pixels[i >> 1] = uint8_t(ink);
    }
}

// How a block's item looks in the hand, by its render shape and number.
struct Model { const Box *boxes; int n; };
#define ZM_MODEL(name) Model{name,int(sizeof name / sizeof *name)}
static Model modelOf(int id, int shape)
{
    static const Box cube[] = {{0,0,0,16,16,16}}, slab[] = {{0,0,0,16,8,16}}, plate[] = {{1,0,1,15,1,15}}, button[] = {{5,6,6,11,10,10}},
        carpet[] = {{0,0,0,16,1,16}}, sensor[] = {{0,0,0,16,6,16}}, snow[] = {{0,0,0,16,2,16}}, table[] = {{0,0,0,16,12,16}}, frame[] = {{0,0,0,16,13,16}},
        cactus[] = {{1,0,1,15,16,15}}, shulker[] = {{0,8,0,16,16,16},{1,5,1,15,8,15,1},{0,0,0,16,5,16}}, chest[] = {{1,0,1,15,14,15}},
        stairs[] = {{0,0,0,16,8,16},{0,8,0,8,16,16}},
        fence[] = {{6,0,0,10,16,4},{6,0,12,10,16,16},{7,12,4,9,15,12},{7,5,4,9,8,12}},
        gate[] = {{7,5,0,9,16,2},{7,5,14,9,16,16},{7,6,2,9,9,14},{7,12,2,9,15,14},{7,9,6,9,12,10}},
        wall[] = {{4,0,4,12,16,12},{5,0,0,11,13,16}}, trapdoor[] = {{0,0,0,16,3,16}},
        anvil[] = {{3,10,0,13,16,16},{6,5,4,10,10,12},{4,4,5,12,5,11},{2,0,2,14,4,14}};
    switch (shape) {
        case 0: break;
        case 31: case 39: case 42: case 48: case 54: case 34: case 16: return ZM_MODEL(cube);
        case 10: return ZM_MODEL(stairs);
        case 11: return ZM_MODEL(fence);
        case 21: return ZM_MODEL(gate);
        case 22: return id >= 219 && id <= 234 ? ZM_MODEL(shulker) : ZM_MODEL(chest);
        case 32: return ZM_MODEL(wall);
        case 35: return ZM_MODEL(anvil);
        case 43: return ZM_MODEL(trapdoor);
        default: return {nullptr,0};       // a flat picture: torch, rail, pane, flower
    }
    switch (id) {
        case 44: case 126: case 182: case 205: case 1080: return ZM_MODEL(slab);
        case 70: case 72: case 147: case 148: case 1069: case 1070: case 1071: case 1072: case 1073: return ZM_MODEL(plate);
        case 77: case 143: case 1074: case 1075: case 1076: case 1077: case 1078: return ZM_MODEL(button);
        case 171: return ZM_MODEL(carpet);
        case 151: case 178: return ZM_MODEL(sensor);
        case 78: return ZM_MODEL(snow);
        case 116: return ZM_MODEL(table);
        case 120: return ZM_MODEL(frame);
        case 81: return ZM_MODEL(cactus);
        default: return ZM_MODEL(cube);
    }
}

// Things the game draws with a model and a skin of their own, which are on no
// sheet: we build them from the tiles of blocks. The colour is the wool's.
enum { BANNER = 425, HEAD = 397, BED = 355, CONDUIT = 1024, HEADS = 6 };
static uint32_t dye(int color)
{
    static const uint32_t dyes[16] = {0xF9FFFE,0xF9801D,0xC74EBD,0x3AB3DA,0xFED83D,0x80C71F,0xF38BAA,0x474F52,
                                      0x9D9D97,0x169C9C,0x8932B8,0x3C44AA,0x835432,0x5E7C16,0xB02E26,0x1D1D21};
    return dyes[color & 15];
}
struct Build { Model model; struct { short id, aux; } of[3]; };     // the block of each skin
static Build buildOf(int id, int aux)
{
    static const Box banner[] = {{7,0,0,9,16,1,1},{2,14,0,14,15,1,1},{3,2,0,13,14,1}},
        skull[] = {{2,0,2,14,12,14},{4,5,14,7,8,15,1},{9,5,14,12,8,15,1},{4,1,14,12,3,15,2}},
        face[] = {{2,0,2,14,12,14},{4,5,14,7,8,15,1},{9,5,14,12,8,15,1}},
        steve[] = {{2,0,2,14,9,14},{4,4,14,6,6,15,1},{10,4,14,12,6,15,1},{2,9,2,14,12,14,2}},
        creeper[] = {{2,0,2,14,12,14},{4,6,14,7,9,15,1},{9,6,14,12,9,15,1},{6,2,14,10,6,15,1},{5,1,14,7,4,15,1},{9,1,14,11,4,15,1}},
        dragon[] = {{3,1,1,13,11,10},{4,1,10,12,6,16},{4,7,10,6,9,11,1},{10,7,10,12,9,11,1},{4,11,2,6,14,5,2},{10,11,2,12,14,5,2}};
    static const Box conduit[] = {{4,4,4,12,12,12},{6,6,12,10,10,13,1},{12,6,6,13,10,10,1},{6,12,6,10,13,10,1}};
    const short paint = 251, clay = 159;
    if (id == CONDUIT) return Build{ZM_MODEL(conduit),{{24,0},{168,2},{168,2}}};
    if (id == BANNER) return Build{ZM_MODEL(banner),{{35,short(15-(aux & 15))},{5,0},{5,0}}};
    if (id == HEAD) switch (aux) {
        case 0: return Build{ZM_MODEL(skull),{{paint,8},{paint,15},{paint,7}}};
        case 1: return Build{ZM_MODEL(skull),{{paint,7},{paint,15},{paint,15}}};
        case 2: return Build{ZM_MODEL(face),{{paint,13},{paint,15},{paint,15}}};
        case 3: return Build{ZM_MODEL(steve),{{clay,0},{paint,11},{paint,12}}};
        case 4: return Build{ZM_MODEL(creeper),{{paint,5},{paint,15},{paint,15}}};
        case 5: return Build{ZM_MODEL(dragon),{{paint,15},{paint,2},{paint,7}}};
    }
    return Build{{nullptr,0},{{0,0},{0,0},{0,0}}};
}
#undef ZM_MODEL
} // namespace pictures
