// The reactor as one machine: whole shells only, finding it from every part, pictures, and pipes on every outer place.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <initializer_list>
#include <tuple>
#include "../../common/include/pipez_routes.h"
#include "../../common/include/pipez_geometry.h"
#include "../../common/include/block_labels.h"
#include "../../PipezMod/src/pipe_sides.h"
#include "../../ZeroM-base/include/devlook.h"
using P = std::tuple<int,int,int>;
static std::map<P,int> world;
static int read(int x, int y, int z) { auto i = world.find(P(x,y,z)); return i == world.end() ? 0 : i->second; }
static void build(const coke::Spot &m, int code)
{
    fission::box(m,[&](int x, int y, int z) { world[P(x,y,z)] = code; return true; });
    world[P(m.x,m.y,m.z)] = fission::CORE;
}
int main()
{
    static pipez::Routes graph;
    int tried = 0, pipes = 0;
    for (int face = 2; face < 6; ++face) {
        const coke::Spot m = {-1,40,-16,face};
        world.clear();
        build(m,fission::CASING);
        const auto shell = world;
        assert(shell.size() == 34);
        bool wet = true;
        assert(fission::whole(read,m.x,m.y,m.z,&wet) == face && !wet && !fission::facing(read,m.x,m.y,m.z) && !bigMachine::outline(read,m.x,m.y,m.z).high);
        const int cx = m.x - coke::EAST[face], cz = m.z - coke::SOUTH[face];
        world[P(cx,m.y + 1,cz)] = 9 << 4;
        assert(fission::whole(read,m.x,m.y,m.z,&wet) == face && wet);
        for (const auto &cell : shell) {                        // any block missing or wrong: no shell
            if (cell.first == P(m.x,m.y,m.z)) continue;
            for (int bad : {0,1 << 4,-1}) { world[cell.first] = bad; assert(!fission::whole(read,m.x,m.y,m.z)); ++tried; }
            world[cell.first] = cell.second;
        }
        for (int code : {ZM_BLOCK_PIPEZ << 4 | 5,ZM_BLOCK_PIPEZ << 4 | 9}) { world[P(m.x,m.y - 1,m.z)] = code; assert(fission::whole(read,m.x,m.y,m.z) == face); }
        world.clear();
        build(m,fission::PART);
        assert(fission::whole(read,m.x,m.y,m.z) == face && fission::facing(read,m.x,m.y,m.z) == face);
        int windows = 0;
        fission::box(m,[&](int x, int y, int z) {
            coke::Spot f = {};
            assert(fission::find(read,x,y,z,f) && f.x == m.x && f.y == m.y && f.z == m.z && f.face == face);
            int hx = x, hy = y, hz = z;
            assert(bigMachine::heart(read,hx,hy,hz) && P(hx,hy,hz) == P(m.x,m.y,m.z));
            windows += fission::window(m,x,y,z);
            return true;
        });
        assert(windows == 8);
        for (int lit = 0; lit < 2; ++lit) for (int side = 1; side < 6; ++side) {        // each side is one whole picture
            std::set<int> tiles;
            int cells = 0;
            for (const auto &cell : world) {
                const int x = std::get<0>(cell.first), y = std::get<1>(cell.first), z = std::get<2>(cell.first);
                const bool outer = side == 1 ? y == m.y + 2 : side < 4 ? z == cz + coke::SOUTH[side] : x == cx + coke::EAST[side];
                const int t = fission::tile(m,x,y,z,side,lit);
                assert(outer ? t >= 0 && t < fission::TILES : t == fission::PLAIN);
                cells += outer;
                if (outer) tiles.insert(t);
            }
            assert(int(tiles.size()) == cells && cells == (side == 1 ? 9 : 12));
            assert(bool(tiles.count(lit ? fission::FRONT_LIT : fission::FRONT)) == (side == face));
            int x, y, z;
            fission::signal(m,side,x,y,z);
            assert(fission::window(m,x,y,z));
        }
        const bigMachine::Outline o = bigMachine::outline(read,m.x,m.y,m.z);
        assert(bigMachine::places(o) == 66);
        std::set<P> seen;
        for (int at = 0; at < 66; ++at) {
            static const int DX[] = {0,0,0,0,-1,1}, DY[] = {-1,1,0,0,0,0}, DZ[] = {0,0,-1,1,0,0};
            int side, x, y, z, ctrl[3] = {};
            bigMachine::place(o,at,side,x,y,z);
            const P pipe(x,y,z), far(x + DX[side],y + DY[side],z + DZ[side]);
            assert(seen.insert(pipe).second && !world.count(pipe) && world.count(P(x - DX[side],y - DY[side],z - DZ[side])));
            world[pipe] = ZM_BLOCK_PIPEZ << 4 | 2;              // an RF pipe is enough for power
            world[far] = ZM_BLOCK_PIPEZ << 4 | 8;
            assert(graph.find(read,m.x,m.y,m.z,ctrl) & PIPE_RF);
            assert(P(ctrl[0],ctrl[1],ctrl[2]) == far);
            world.erase(far);
            world[far] = ZM_BLOCK_INDUSTRY << 4 | 4;            // or straight into a cube, without a controller
            PipePorts ports = {};
            graph.find(read,m.x,m.y,m.z,ctrl,nullptr,nullptr,&ports);
            assert(ports.power[0].faces && !ports.power[1].faces && m.x + ports.power[0].dx == std::get<0>(far) && ports.power[0].y == std::get<1>(far));
            world.erase(pipe); world.erase(far);
            ++pipes;
        }
        world[P(m.x,m.y - 1,m.z)] = ZM_BLOCK_PIPEZ << 4 | 5;    // the old way: a pipe built into the floor below the reactor
        world[P(m.x,m.y - 2,m.z)] = ZM_BLOCK_PIPEZ << 4 | 8;
        int ctrl[3] = {};
        assert(fission::facing(read,m.x,m.y,m.z) == face && graph.find(read,m.x,m.y,m.z,ctrl) & PIPE_RF);
    }
    // Two that share a wall are both whole, and every part finds one of them.
    world.clear();
    const coke::Spot a = {1,10,2,3}, b = {3,10,0,2};
    build(a,fission::PART);
    build(b,fission::PART);
    world[P(1,10,2)] = fission::CORE;
    assert(fission::whole(read,1,10,2) == 3 && fission::whole(read,3,10,0) == 2);
    for (int data = 0; data < 7; ++data) assert(pipez::joins(data,fission::PART) == (data != 4) && !pipez::joins(data,fission::CASING));
    assert(!strcmp(blockLabel(fission::CASING),"Reactor Casing") && !strcmp(blockLabel(fission::PART),"Fission Reactor") && !strcmp(blockLabel(fission::GLOW),"Fission Reactor") && strcmp(blockLabel(fission::GLOW + 1),"Fission Reactor"));
    assert(devlook::described(fission::GLOW) && !devlook::described(fission::CASING));
    int aux;
    assert(pictureItem(fission::PART,true,&aux) == ZM_BLOCK_INDUSTRY + 0x300 && aux == 1);
    printf("PASS  Fission Reactor as one machine: %d broken shells, both picture sets, %d places for pipes and cubes, a shared wall\n",tried,pipes);
}
