// The game holds a shared reference to each loaded terminal while the
// transaction is live. Model level ownership and track releases explicitly.
using persistence::SharedPtr;
static std::map<Cell,Machine *> terminals;
static int heldRefs, saves;
static int typeOfState(void *st)
{
    int code = st ? field<int>(st,8) : 0;
    if ((code>>4)==ZM_BLOCK_WORKSHOP) return (code&15)==V_CLOCHE ? M_CLOCHE : (code&15)==V_DRILL ? M_DRILL : M_OVEN;
    return (code>>4)==ZM_BLOCK_INDUSTRY ? M_GAS + (code&15) : -1;
}
static SharedPtr blockEntityAt(void *, const BlockPos *at)
{
    auto it=terminals.find({at->x,at->y,at->z});
    if (it==terminals.end()) return {};
    ++heldRefs;
    return {it->second};
}
static Upgrades *bindMachine(void *be, void *, int) { return upgradesOf(be,false); }
static void release(SharedPtr &p) { if (p.ptr) --heldRefs; p.ptr=nullptr; }
static void machineChanged(void *be) { assert(be); ++saves; }
#include "../src/drill.h"
#include "../src/local_supply.inc"

namespace supplyChecks {
static const int pipe = ZM_BLOCK_PIPEZ<<4;
static NetEnergy controller;
static int lastChannels, lastSource, lastGas, lastWater;
static bool charged;
static int run(Machine &m, int type, bool preview=false)
{
    void *level = &terrain;
    BlockPos &pos = field<BlockPos>(&m,BE_POS);
    PipePorts ports = {};
    pipez::Routes graph;
    int where[3];
    int mask = graph.find([](int x,int y,int z){ return terrain[{x,y,z}]; },
                          pos.x,pos.y,pos.z,where,m.up.sides,nullptr,&ports);
    supply::Access access = {};
    auto *net = access.open(level,pos,type,(mask & PIPE_ALL) ? &controller : nullptr,
                            mask,ports,testTime,preview);
    lastChannels=access.tx.channels();
    lastSource=access.tx.direct;
    NetEnergy offline = {};
    if (!preview) routedIo(&api,level,type,&m,m.slots,net ? *net : offline,&m.up.tank,m.up,lastChannels);
    if (isCube(type) && !preview && !(mask & PIPE_RF)) supply::Access::evenOut(level,pos,type,m.up,nullptr,ports);
    lastGas=net ? net->maxGas() : 0;
    lastWater=net ? net->water : 0;
    charged=access.tx.charging();
    access.close(!preview);
    assert(!heldRefs);
    return m.up.status;
}
static void place(Machine &m,int type,int x,int y,int z)
{
    field<BlockPos>(&m,BE_POS)={x,y,z};
    terrain[{x,y,z}]=type >= M_OVEN ? (ZM_BLOCK_WORKSHOP<<4) + (type==M_CLOCHE ? V_CLOCHE : type==M_DRILL ? V_DRILL : V_OVEN) :
        ((type>=M_GAS ? ZM_BLOCK_INDUSTRY : ZM_BLOCK_MACHINES)<<4) + (type&15);
    terminals[{x,y,z}]=&m;
}
static void clear()
{
    for (auto &p:terminals) persistence::records->tanks.remove(p.second->up);
    assert(!persistence::records->tanks.head);
    assert(!heldRefs);
    terminals.clear();
    terrain.clear();
    controller={};
    testTime=0;
}
static void realLayout()
{
    Machine m = {}, tank = {};
    place(m,M_SEPARATOR,50,73,269);
    place(tank,M_CHEM_TANK,51,74,269);
    for (int x=50; x<=52; ++x) terrain[{x,73,270}]=pipe+pipez::RF;
    terrain[{52,74,270}]=pipe+13;
    terrain[{53,74,270}]=pipe+8;
    terrain[{49,73,269}]=pipe+pipez::FLUID;
    terrain[{51,73,269}]=terrain[{50,74,269}]=pipe+pipez::GAS;
    controller.energy=399000;
    controller.hydrogen=6712;
    controller.oxygen=8000;
    controller.water=300;
    assert(run(m,M_SEPARATOR)==NEED_WATER);
    assert(lastChannels==(PIPE_GAS|PIPE_RF) && lastSource==PIPE_GAS && lastGas==16000);
    assert(tank.up.tankLink->attached(testTime));
    addToSlot(m.slots,SLOT_IN,itemById(WATER_BUCKET),0,1);
    for (int i=0; i<100; ++i) {
        testTime+=IO_DELAY;
        assert(run(m,M_SEPARATOR)==RUNNING);
        assert(tank.up.reserve.hydrogen==20*(i+1) && tank.up.reserve.oxygen==10*(i+1));
        if (!i) printf("PASS  (50,73,269) RF from controller, gas to (51,74,269), first poll H2 %d O2 %d mB\n",
                        tank.up.reserve.hydrogen,tank.up.reserve.oxygen);
    }
    assert(!m.up.water && controller.energy==299000 && m.slots[SLOT_OUT].item==itemById(BUCKET));
    assert(controller.hydrogen==6712 && controller.oxygen==8000 && controller.water==300);
    assert(run(m,M_SEPARATOR)==NEED_WATER);
    printf("PASS  One bucket, H2 %d O2 %d in tank, controller H2 %d O2 %d unchanged, -40000 FE\n",
           tank.up.reserve.hydrogen,tank.up.reserve.oxygen,controller.hydrogen,controller.oxygen);
    tank.up.sides[0]=tank.up.sides[4]=FACE_OFF;
    terrain[{48,73,269}]=pipe+pipez::SINK;
    assert(run(m,M_SEPARATOR)==NO_GAS && controller.energy==299000);
    assert(field<int>(&m,BE_BURN)==747);
    tank.up.sides[0]=FACE_GAS;
    assert(run(m,M_SEPARATOR)==RUNNING && tank.up.reserve.oxygen==1010);
    terrain[{51,73,269}]=pipe+pipez::FLUID;
    assert(run(m,M_SEPARATOR)==NO_GAS);
    tank.up.sides[4]=FACE_AUTO;
    assert(run(m,M_SEPARATOR)==RUNNING && tank.up.reserve.hydrogen==2040);
    terrain[{50,74,269}]=0;
    assert(run(m,M_SEPARATOR)==NO_GAS);
    assert(tank.up.reserve.oxygen==1020 && controller.oxygen==8000);
    terrain[{51,73,269}]=pipe+pipez::GAS;
    terrain[{52,73,269}]=terrain[{52,74,269}]=pipe+pipez::GAS;
    assert(run(m,M_SEPARATOR)==RUNNING && lastSource==0 && lastGas==GAS_CAPACITY);
    assert(controller.hydrogen==6732 && tank.up.reserve.hydrogen==2040);
    assert(!heldRefs);
    puts("PASS  Blocked inlet, one of two paths, wrong pipe, break, reconnect and controller priority");
    clear();
}

static void isolatedBase()
{
    Machine sep={}, tank={}, water={}, cube={}, generator={}, prc={}, burner={};
    place(sep,M_SEPARATOR,0,65,0);
    place(tank,M_CHEM_TANK,0,66,0);
    place(water,M_FLUID_TANK,0,64,0);
    place(cube,M_CUBE,-2,65,0);
    place(generator,M_GENERATOR,-3,65,0);
    terrain[{-1,65,0}]=pipe+pipez::RF;
    water.up.reserve.water=1000;
    addToSlot(generator.slots,SLOT_SECOND,itemById(COAL),0,1);
    assert(run(sep,M_SEPARATOR)==NO_POWER);
    run(generator,M_GENERATOR);
    assert(charged && !cube.up.work && cube.up.cubeRemainder==2000);
    int before=saves;
    run(sep,M_SEPARATOR,true);
    assert(saves==before && cube.up.cubeRemainder==2000 && water.up.reserve.water==1000);
    assert(!tank.up.reserve.oxygen);
    for (int i=0; i<100; ++i) {
        if (i) run(generator,M_GENERATOR);
        testTime+=IO_DELAY;
        assert(run(sep,M_SEPARATOR)==RUNNING && !charged);
        assert(lastSource==(PIPE_RF|PIPE_GAS|PIPE_FLUID));
        assert(lastWater==water.up.reserve.water && lastWater==990-i*10);
        assert(cube.up.work*PACKET_J+cube.up.cubeRemainder==1000*(i+1));
        assert(tank.up.reserve.hydrogen==20*(i+1) && tank.up.reserve.oxygen==10*(i+1));
    }
    assert(run(sep,M_SEPARATOR)==NEED_WATER);
    terrain[{0,65,1}]=pipe+pipez::SINK;
    assert(run(sep,M_SEPARATOR)==RUNNING && sep.up.source && !water.up.reserve.water);
    assert(lastSource==(PIPE_RF|PIPE_GAS) && controller.energy==0 && !controller.hydrogen);
    place(prc,M_PRC,-1,66,0);
    terrain[{-1,66,1}]=pipe+pipez::SINK;
    addToSlot(prc.slots,SLOT_IN,itemById(BIO_FUEL),0,2);
    assert(run(prc,M_PRC)==RUNNING);
    assert(tank.up.reserve.hydrogen==1920 && tank.up.reserve.ethylene==100);
    assert(prc.slots[SLOT_OUT].item==itemById(SUBSTRATE));
    place(burner,M_GAS,1,66,0);
    terrain[{1,66,-1}]=terrain[{0,66,-1}]=terrain[{-1,66,-1}]=terrain[{-1,65,-1}]=pipe+pipez::RF;
    for (int i=0; i<5; ++i) run(burner,M_GAS);
    assert(!tank.up.reserve.ethylene && tank.up.reserve.hydrogen==1920);
    assert(cube.up.work*PACKET_J+cube.up.cubeRemainder==194000);
    assert(!controller.energy && !lastWater);
    puts("PASS  No controller or disks. Coal to RF cube, water tank to Separator, Sink, PRC, burner and 194000 J conserved");
    clear();
}

static void garden()
{
    Machine cloche={}, cube={}, tank={};
    place(cloche,M_CLOCHE,0,65,0);
    place(cube,M_CUBE,-1,65,0);
    place(tank,M_FLUID_TANK,1,65,0);
    addToSlot(cloche.slots,SLOT_IN,itemById(WHEAT_SEEDS),0,1);
    tank.up.reserve.water=100;
    assert(run(cloche,M_CLOCHE)==NO_POWER);
    cube.up.work=20;
    const int start = cube.up.work * PACKET_J;
    for (int i=0; i<CLOCHE_STEPS; ++i) {
        testTime+=IO_DELAY;
        if (i==CLOCHE_STEPS-1) {
            tank.up.sides[4]=FACE_OFF;
            assert(run(cloche,M_CLOCHE)==NEED_WATER && cloche.up.work==i);
            tank.up.sides[4]=FACE_FLUID;
            run(cloche,M_CLOCHE,true);
            assert(lastWater==100 && cloche.up.work==i);
        }
        assert(run(cloche,M_CLOCHE)==RUNNING && lastSource==(PIPE_RF|PIPE_FLUID));
        assert(cube.up.work*PACKET_J+cube.up.cubeRemainder==start-200*(i+1));
        assert(tank.up.reserve.water==(i==CLOCHE_STEPS-1 ? 0 : 100));
    }
    assert(cloche.slots[SLOT_OUT].count==1 && cloche.slots[SLOT_IN].count==1);
    assert(run(cloche,M_CLOCHE)==NEED_WATER);
    terrain[{0,66,0}]=pipe+pipez::FLUID;
    terrain[{0,67,0}]=pipe+pipez::SINK;
    assert(run(cloche,M_CLOCHE)==RUNNING && cloche.up.source && lastSource==PIPE_RF);
    terrain[{0,67,0}]=WATER<<4|1;
    assert(run(cloche,M_CLOCHE)==NEED_WATER && cloche.up.work==1);
    terrain[{0,67,0}]=WATER<<4;
    assert(run(cloche,M_CLOCHE)==RUNNING && cloche.up.source && cloche.up.work==2);
    terrain[{0,66,0}]=pipe+pipez::SINK;
    assert(run(cloche,M_CLOCHE)==RUNNING && cloche.up.source);
    cloche.up.sides[1]=FACE_OFF;
    assert(run(cloche,M_CLOCHE)==NEED_WATER);
    // A linked tank now feeds the controller via fluid pipe. RF remains local.
    terrain[{0,65,1}]=terrain[{1,65,1}]=pipe+pipez::FLUID;
    terrain[{1,65,2}]=pipe+8;
    tank.up.reserve.water=100;
    run(tank,M_FLUID_TANK);
    assert(controller.water==100 && !tank.up.reserve.water);
    for (int i=3;i<CLOCHE_STEPS;++i) {
        testTime+=IO_DELAY;
        assert(run(cloche,M_CLOCHE)==RUNNING && !cloche.up.source && lastSource==PIPE_RF);
    }
    assert(!controller.energy && !controller.water && cloche.slots[SLOT_OUT].count==2);
    assert(cube.up.work*PACKET_J+cube.up.cubeRemainder==start-24000);
    puts("PASS  Garden Cloche direct cube, direct and linked tanks, Sink, Fluid Pipe, source levels and disabled faces");
    clear();
}

static NetEnergy *opened(supply::Access &access, Machine &m, int type)
{
    BlockPos &pos = field<BlockPos>(&m,BE_POS);
    PipePorts ports = {};
    pipez::Routes graph;
    int where[3];
    int mask = graph.find([](int x,int y,int z){ return terrain[{x,y,z}]; },pos.x,pos.y,pos.z,where,m.up.sides,nullptr,&ports);
    return access.open(&terrain,pos,type,(mask & PIPE_ALL) ? &controller : nullptr,mask,ports,testTime);
}
// The user's base: several cubes on one line, cubes in a row, cubes behind a cube.
static void manyCubes()
{
    Machine heat={}, plain={}, cube[6]={};
    auto stored=[](Machine &m) { return m.up.work*PACKET_J+m.up.cubeRemainder; };
    for (int x=1; x<=12; ++x) terrain[{x,65,0}]=pipe+pipez::RF;
    place(heat,M_GENERATOR,0,65,0);
    addToSlot(heat.slots,SLOT_SECOND,itemById(COAL),0,64);
    for (int i=0; i<6; ++i) place(cube[i],i==5 ? M_ADV_CUBE : M_CUBE,2+2*i,66,0);
    auto all=[&]{ int n=0; for (auto &c:cube) n+=stored(c); return n; };
    int before=0;
    for (int i=0; i<600; ++i) {
        testTime+=IO_DELAY;
        run(heat,M_GENERATOR);
        assert(all()==before+2000);
        before=all();
    }
    int low=cube[0].up.work, high=low;                                 // no cube alone gets it, a big one gets its share
    for (int i=0; i<5; ++i) { if (cube[i].up.work<low) low=cube[i].up.work; if (cube[i].up.work>high) high=cube[i].up.work; }
    assert(high-low<=1 && low>=50 && cube[5].up.work>=4*low-4 && cube[5].up.work<=4*high+4);
    place(plain,M_ENRICH,1,66,0);                                      // a machine takes from the fullest
    cube[3].up.work=120;
    const int full=stored(cube[3]);
    addToSlot(plain.slots,SLOT_IN,itemById(264),0,1);
    { supply::Access a={}; NetEnergy *n=opened(a,plain,M_ENRICH); assert(n && n->energy==full); a.close(true); }
    clear();
    // A row: generator, cube, pipe, cube, cube. Only the first one touches the generator.
    Machine row[3]={}, burner={};
    place(burner,M_GENERATOR,0,65,0);
    addToSlot(burner.slots,SLOT_SECOND,itemById(COAL),0,64);
    place(row[0],M_CUBE,1,65,0);
    terrain[{2,65,0}]=pipe+pipez::RF;
    place(row[1],M_CUBE,3,65,0);
    place(row[2],M_ULT_CUBE,4,65,0);
    row[0].up.work=160;                                                // it is full already: nothing may get stuck
    int sum=160*PACKET_J;
    for (int i=0; i<400; ++i) {
        testTime+=IO_DELAY;
        if (stored(row[0])<160*PACKET_J) sum+=2000;
        run(burner,M_GENERATOR);
        for (int k=0; k<3; ++k) run(row[k],k==2 ? M_ULT_CUBE : M_CUBE);
        assert(stored(row[0])+stored(row[1])+stored(row[2])==sum);
    }
    assert(row[2].up.work>400 && row[0].up.work<=12 && row[1].up.work<=12);
    // Even stays even, a closed side stays closed.
    row[0].up.work=row[1].up.work=80; row[2].up.work=5120;
    for (auto &c:row) c.up.cubeRemainder=0;
    for (int k=0; k<3; ++k) run(row[k],k==2 ? M_ULT_CUBE : M_CUBE);
    assert(row[0].up.work==80 && row[1].up.work==80 && row[2].up.work==5120);
    row[1].up.sides[4]=FACE_OFF;                                       // west, towards the pipe
    row[0].up.work=160;
    for (int i=0; i<20; ++i) for (int k=0; k<2; ++k) run(row[k],M_CUBE);
    assert(row[0].up.work==160);
    puts("PASS  Energy cubes: six on one pipe fill together, a row passes it on, machines use the fullest, closed sides hold");
    clear();
}

// A Space Drill takes from a cube like every machine. Generators fill its own small store, nothing else sees that.
static void drillPower()
{
    testDim=1;
    const beyond::Spot moon=beyond::centre(beyond::MOON);
    const int X=moon.x*16, Z=moon.z*16;
    Machine drill={}, other={}, heat={}, cube={}, plain={};
    place(drill,M_DRILL,X,65,Z);
    place(heat,M_GENERATOR,X+1,65,Z);
    addToSlot(heat.slots,SLOT_SECOND,itemById(COAL),0,8);
    auto stored=[](Machine &m) { return m.up.working*PACKET_J+m.up.cubeRemainder; };
    run(heat,M_GENERATOR);
    assert(stored(drill)==2000 && heat.up.rate==200 && !charged);     // side by side
    { supply::Access a={}; assert(!opened(a,drill,M_DRILL)); a.close(true); }
    terrain[{X+1,65,Z}]=0;
    terrain[{X+1,66,Z}]=pipe+pipez::RF;
    terrain[{X,66,Z}]=pipe+pipez::RF;
    place(heat,M_GENERATOR,X+2,66,Z);
    run(heat,M_GENERATOR);
    assert(stored(drill)==4000);                                      // through a pipe
    place(plain,M_ENRICH,X,67,Z);
    run(plain,M_ENRICH);
    assert(stored(drill)==4000 && !field<int>(&plain,BE_BURN));       // it is no battery
    place(other,M_DRILL,X-1,66,Z);
    for (int i=0;i<10;++i) { testTime+=IO_DELAY; run(heat,M_GENERATOR); }
    assert(stored(drill)==14000 && stored(other)==10000);             // two drills take turns
    drill.up.working=supply::DRILL_STORE;
    drill.up.cubeRemainder=0;
    other.up=drill.up;
    run(heat,M_GENERATOR);
    assert(stored(drill)==100000 && stored(other)==100000 && !heat.up.rate);
    place(cube,M_CUBE,X+1,67,Z);
    run(heat,M_GENERATOR);
    assert(charged && cube.up.cubeRemainder==2000);                   // a cube comes first
    cube.up.work=10;
    { supply::Access a={}; NetEnergy *n=opened(a,drill,M_DRILL); assert(n && n->energy==27000 && (a.tx.direct & PIPE_RF)); assert(drill::take(n->energy,0,10000)==10000); a.close(true); }
    assert(cube.up.work==6 && cube.up.cubeRemainder==2000);
    testDim=0;
    terrain[{X+1,67,Z}]=0;
    drill.up.working=other.up.working=0;
    run(heat,M_GENERATOR);
    assert(!stored(drill) && !stored(other));                         // not at home
    puts("PASS  Space Drill: generator beside it and on a pipe, two take turns, cube first, 10000 J out of a cube, no battery for machines");
    clear();
}

static void all()
{
    persistence::Records records = {};
    persistence::records=&records;
    clear();
    realLayout();
    isolatedBase();
    garden();
    manyCubes();
    drillPower();
    persistence::records=nullptr;
}
}
