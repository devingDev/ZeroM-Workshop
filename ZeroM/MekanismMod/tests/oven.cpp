// The big Coke Oven: forming, finding the mouth, pictures, and pipes on every one of its 54 outer places.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <tuple>
#include "../../common/include/pipez_routes.h"
#include "../../common/include/pipez_geometry.h"
#include "../../common/include/block_labels.h"
#include "../../PipezMod/src/pipe_sides.h"
#include "../../ZeroM-base/include/devlook.h"
using P = std::tuple<int,int,int>;
static std::map<P,int> world;
static int read(int x, int y, int z) { auto i = world.find(P(x,y,z)); return i == world.end() ? 0 : i->second; }
static void fill(int x, int y, int z, int code) { for (int a = 0; a < 27; ++a) world[P(x + a % 3,y + a / 9,z + a / 3 % 3)] = code; }
static void build(const coke::Spot &m)
{
    world[P(m.x,m.y,m.z)] = coke::mouth(m.face);
    coke::cube(m,[](int x, int y, int z) { world[P(x,y,z)] = coke::PART; return true; });
}

int main()
{
    int formed = 0;
    for (int face = 2; face < 6; ++face) for (int last = 0; last < 27; ++last) {       // whichever brick comes last
        world.clear();
        fill(-2,60,-5,coke::BRICK);
        const P p(-2 + last % 3,60 + last / 9,-5 + last / 3 % 3);
        coke::Spot m;
        world.erase(p);
        assert(!coke::plan(read,std::get<0>(p),std::get<1>(p),std::get<2>(p),face,m));
        world[p] = coke::BRICK;
        assert(coke::plan(read,std::get<0>(p),std::get<1>(p),std::get<2>(p),face,m));
        assert(m.x == -1 + coke::EAST[face] && m.y == 61 && m.z == -4 + coke::SOUTH[face] && m.face == face && coke::facing(coke::mouth(face)) == face);
        assert(!coke::whole(read,m));
        build(m);
        assert(coke::whole(read,m));
        std::set<P> shown;
        for (int a = 0; a < 27; ++a) {
            const int x = -2 + a % 3, y = 60 + a / 9, z = -5 + a / 3 % 3;
            coke::Spot f = {};
            if (x != m.x || y != m.y || z != m.z) assert(coke::find(read,x,y,z,f) && f.x == m.x && f.y == m.y && f.z == m.z && f.face == face);
            assert(!coke::plan(read,x,y,z,face,f));                    // never twice
        }
        // Each side is its own whole picture, and the mouth is in the middle of the front only.
        for (int side = 1; side < 6; ++side) {
            std::set<int> tiles;
            for (int a = 0; a < 27; ++a) {
                const int x = -2 + a % 3, y = 60 + a / 9, z = -5 + a / 3 % 3;
                if (side == 1 ? y != 62 : side < 4 ? z != (side == 2 ? -5 : -3) : x != (side == 4 ? -2 : 0)) continue;
                const int cold = coke::tile(m,x,y,z,side,false), hot = coke::tile(m,x,y,z,side,true);
                tiles.insert(cold);
                assert(cold >= 0 && cold < coke::PLAIN && (cold == hot || (side == face && hot == cold + 2 && cold >= coke::FRONT)));
                if (x == m.x && y == m.y && z == m.z && side == face) assert(cold == coke::FRONT);
            }
            assert(tiles.size() == 9 && (side == face) == bool(tiles.count(coke::FRONT + 1)));
        }
        // Looking at a side, the left column is on the left. North of the oven, east is left.
        assert(coke::tile(m,0,62,-5,2,false) == coke::SIDE && coke::tile(m,-2,62,-3,3,false) == coke::SIDE);
        assert(coke::tile(m,-2,62,-5,4,false) == coke::SIDE && coke::tile(m,0,62,-3,5,false) == coke::SIDE && coke::tile(m,-2,62,-5,1,false) == coke::TOP);
        // One pipe line with a controller at any outer place reaches it, as the side it is on.
        for (int side = 0; side < 6; ++side) for (int a = 0; a < 9; ++a) {
            static const int DX[] = {0,0,0,0,-1,1}, DY[] = {-1,1,0,0,0,0}, DZ[] = {0,0,-1,1,0,0};
            const int u = a % 3 - 1, v = a / 3 - 1;
            const int x = -1 + 2 * DX[side] + (DX[side] ? 0 : u), y = 61 + 2 * DY[side] + (DY[side] ? 0 : v), z = -4 + 2 * DZ[side] + (DZ[side] ? 0 : DY[side] ? v : u);
            const P pipe(x,y,z), box(x + DX[side],y + DY[side],z + DZ[side]);
            world[pipe] = ZM_BLOCK_PIPEZ << 4 | 5;
            world[box] = ZM_BLOCK_PIPEZ << 4 | 8;
            static pipez::Routes graph;
            int ctrl[3] = {};
            assert(graph.find(read,m.x,m.y,m.z,ctrl) & PIPE_ITEMS);
            assert(P(ctrl[0],ctrl[1],ctrl[2]) == box);
            int8_t sides[6] = {};
            sides[side] = FACE_OFF;
            assert(!graph.find(read,m.x,m.y,m.z,ctrl,sides));
            world.erase(pipe); world.erase(box);
            ++formed;
        }
        // A brick is gone: not whole. What is left may build the next one.
        const P gone(-2,60,-5);
        if (gone != P(m.x,m.y,m.z)) {
            world.erase(gone);
            assert(!coke::whole(read,m));
        }
        world[P(m.x,m.y,m.z)] = coke::BRICK;
        world[gone] = coke::BRICK;
        coke::Spot again;
        assert(coke::plan(read,-2,60,-5,face,again) && again.x == m.x && again.z == m.z);
    }
    assert(formed == 4 * 27 * 54);
    // Two side by side keep their own bricks. The second needs all of its own.
    world.clear();
    fill(0,10,0,coke::BRICK);
    coke::Spot a, b;
    assert(coke::plan(read,2,12,2,3,a));
    build(a);
    fill(3,10,0,coke::BRICK);
    world.erase(P(5,10,0));
    assert(!coke::plan(read,3,10,0,3,b));
    world[P(5,10,0)] = coke::BRICK;
    assert(coke::plan(read,5,10,0,3,b) && b.x == 4);
    build(b);
    assert(coke::whole(read,a) && coke::whole(read,b));
    coke::Spot f;
    assert(coke::find(read,2,11,0,f) && f.x == 1 && coke::find(read,3,11,0,f) && f.x == 4);
    // Items only, on every brick. Names and pictures.
    for (int data = 0; data < 7; ++data) assert(pipez::joins(data,coke::PART) == (data < 2 || data > 4) && !pipez::joins(data,coke::BRICK));
    assert(!strcmp(blockLabel(coke::BRICK),"Coke Oven Bricks") && !strcmp(blockLabel(coke::PART),"Coke Oven") && !strcmp(blockLabel(coke::GLOW),"Coke Oven"));
    assert(!strcmp(blockLabel(coke::COMPACT),"Compact Coke Oven") && !strcmp(blockLabel(coke::mouth(4)),"Coke Oven") && !strcmp(blockLabel(coke::GLOW + 1),"Fission Reactor"));
    assert(devlook::described(coke::PART) && !devlook::described(coke::BRICK));
    int aux;
    assert(pictureItem(coke::PART,true,&aux) == 1051 && aux == 1 && pictureItem(coke::mouth(3),true,&aux) == 1051 && aux == 1 && pictureItem(coke::COMPACT,true,&aux) == 1051 && !aux);
    puts("PASS  Coke Oven from any last brick and side, its pictures, 54 places for pipes, two side by side");
    return 0;
}
