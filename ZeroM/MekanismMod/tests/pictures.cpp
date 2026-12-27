// Pictures drawn from the game's sheets, without the game.
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "../src/pictures.h"
using namespace pictures;

static uint8_t sheet[64*64*4];
static void fill(int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    for (int v = 0; v < 16; ++v) for (int u = 0; u < 16; ++u) {
        uint8_t *p = sheet + 4*((y+v)*64 + x+u);
        p[0] = r; p[1] = g; p[2] = b; p[3] = a;
    }
}
static Tile tile(int x, int y) { return {sheet,64,64,x,y,16,16,false}; }
static int red(Pixel p) { return p & 31; }
static int blue(Pixel p) { return p >> 10 & 31; }

int main()
{
    fill(0,0,255,0,0,255);
    fill(16,0,0,0,255,255);
    fill(32,0,255,255,255,0);
    Pixel out[SIZE];
    // Flat: the first layer shows where the second is clear.
    Look flat = {{tile(0,0),tile(32,0),{}},{0xFFFFFF,0xFFFFFF,0xFFFFFF},nullptr,0};
    draw(flat,out);
    for (Pixel p : out) assert(red(p) == 31 && !blue(p));
    flat.tile[1] = tile(16,0);
    draw(flat,out);
    for (Pixel p : out) assert(blue(p) == 31 && !red(p));
    // Glass at half strength over a potion lets it through, over nothing it stays glass.
    fill(48,0,0,0,255,128);
    flat.tile[1] = tile(48,0);
    draw(flat,out);
    for (Pixel p : out) assert(red(p) > 13 && red(p) < 18 && blue(p) > 13 && blue(p) < 18);
    flat.tile[0] = tile(32,0);
    draw(flat,out);
    for (Pixel p : out) assert(!red(p) && blue(p) == 31);
    flat.tile[0] = tile(0,0);
    flat.tile[1] = tile(16,0);
    flat.tint[1] = 0x000080;                         // a dye
    draw(flat,out);
    assert(blue(out[0]) > 13 && blue(out[0]) < 18);
    flat.tile[1].bgra = true;
    draw(flat,out);
    assert(!blue(out[0]));
    // A cube: light on top, the right side darkest, clear corners, both halves alike in shape.
    Look cube = {{tile(0,0),tile(0,0),tile(0,0)},{0xFFFFFF,0xFFFFFF,0xFFFFFF},modelOf(1,0).boxes,1};
    draw(cube,out);
    assert(red(out[3*16+8]) == 31 && red(out[10*16+4]) < 31 && red(out[10*16+11]) < red(out[10*16+4]));
    assert(!out[0] && !out[15] && !out[15*16] && !out[SIZE-1]);
    int filled = 0;
    for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) {
        assert(!out[y*16+x] == !out[y*16+15-x]);
        filled += out[y*16+x] != 0;
    }
    assert(filled > 170 && filled < 210);
    // A slab stands lower than a cube, and every shape shows something inside the picture.
    int seen = 0;
    for (int shape = -1; shape < 64; ++shape) for (int id = 1; id < 1100; ++id) {
        const Model m = modelOf(id,shape);
        if (!m.boxes) continue;
        for (int b = 0; b < m.n; ++b) {
            const Box &x = m.boxes[b];
            assert(x.x0 < x.x1 && x.y0 < x.y1 && x.z0 < x.z1 && x.x1 <= 16 && x.y1 <= 16 && x.z1 <= 16);
        }
        cube.boxes = m.boxes;
        cube.nBoxes = m.n;
        draw(cube,out);
        int n = 0;
        for (Pixel p : out) n += p != 0;
        assert(n >= 4);
        ++seen;
    }
    cube.boxes = modelOf(44,0).boxes;
    draw(cube,out);
    assert(!out[2*16+8] && out[8*16+8]);
    // Banners, heads and shulker boxes: a pole or eyes in another tile, the colour of the wool.
    int built = 0;
    for (int id : {int(BANNER),int(HEAD),int(CONDUIT)}) for (int aux = 0; aux < (id == HEAD ? int(HEADS) : id == BANNER ? 16 : 1); ++aux, ++built) {
        const Build b = buildOf(id,aux);
        assert(b.model.n && b.of[0].id && b.of[1].id && b.of[2].id);
        if (id == BANNER) assert(b.of[0].id == 35 && b.of[0].aux == 15-aux);
        for (int k = 0; k < b.model.n; ++k) {
            const Box &x = b.model.boxes[k];
            assert(x.x0 < x.x1 && x.y0 < x.y1 && x.z0 < x.z1 && x.x1 <= 16 && x.y1 <= 16 && x.z1 <= 16 && x.skin <= 2);
        }
        Look thing = {{tile(0,0),tile(0,0),tile(0,0)},{0xFFFFFF,0xFFFFFF,0xFFFFFF},b.model.boxes,b.model.n,{tile(16,0),tile(16,0)},id == BANNER};
        draw(thing,out);
        int first = 0, spare = 0;
        for (Pixel p : out) { first += red(p) > 0; spare += blue(p) > 0; }
        assert(first > (id == CONDUIT ? 20 : 40) && spare >= 3);
    }
    assert(built == 23 && !buildOf(HEAD,6).model.n && !buildOf(1,0).model.n);
    for (int a = 0; a < 16; ++a) for (int b = 0; b < a; ++b) assert(dye(a) != dye(b));
    // Tiles off the sheet, empty or without pixels draw nothing and read nothing.
    for (Tile bad : {Tile{nullptr,64,64,0,0,16,16,false},Tile{sheet,64,64,56,0,16,16,false},Tile{sheet,64,64,0,-1,16,16,false},Tile{sheet,64,64,0,0,0,16,false}}) {
        Look none = {{bad,bad,bad},{0xFFFFFF,0xFFFFFF,0xFFFFFF},nullptr,0};
        draw(none,out);
        for (Pixel p : out) assert(!p);
    }
    // Packing: up to fifteen colours come back exactly, more come back close.
    srand(1);
    for (int colors : {1,2,15,16,60,256}) for (int round = 0; round < 200; ++round) {
        std::vector<Pixel> palette(colors);
        for (auto &p : palette) p = Pixel(0x8000 | rand() % 0x8000);
        for (Pixel &p : out) p = rand() % 5 ? palette[rand() % colors] : 0;
        WorkshopPicture packed;
        memset(&packed,0xEE,sizeof packed);
        pack(out,packed);
        assert(!packed.ink[0]);
        long error = 0;
        for (int i = 0; i < SIZE; ++i) {
            const int ink = packed.pixels[i >> 1] >> (i & 1 ? 4 : 0) & 15;
            assert(!ink == !out[i]);
            if (colors <= 15) assert(packed.ink[ink] == out[i]);
            else if (ink) error += apart(packed.ink[ink],out[i]);
        }
        assert(error < 256L*900);
    }
    static_assert(sizeof(WorkshopPicture) == 160,"the loader reads the same bytes");
    printf("PASS  Item pictures: layers, dyes, %d block shapes, broken tiles, packing into 15 colours\n",seen);
    return 0;
}
