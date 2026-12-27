#define BLOCK_STATUS_TEST
#include "../src/format.h"
#include "../src/block_status.inc"

static void testBlockStatus()
{
    using namespace blockStatus;
    int lines = 0;
    std::string last;
    Slot slots[3] = {};
    auto line = [&](int type, const Upgrades &u, View v) {
        char out[BLOCK_STATUS_SIZE + 8];
        memset(out,'#',sizeof out);
        int tone = describe(type,u,v,out,BLOCK_STATUS_SIZE);
        assert(tone > STATUS_NONE && tone <= STATUS_WAIT);
        assert(out[BLOCK_STATUS_SIZE] == '#' && memchr(out,0,BLOCK_STATUS_SIZE));
        last = out;
        assert(!last.empty() && last.size() < BLOCK_STATUS_SIZE - 1);  // never cut short
        for (char ch : last) assert(ch >= ' ' && ch <= '~');
        ++lines;
        return tone;
    };
    // Every type, status, route and the largest balances fit in the line.
    for (int type = 0; type < NUM_MACHINES; ++type)
        for (int status = 0; status < STATUS_COUNT; ++status)
            for (int routes : {0, int(PIPE_RF), int(PIPE_GAS), int(PIPE_ALL)})
                for (int big : {0,1}) {
                    Upgrades u = {};
                    u.status = status;
                    u.channels = routes;
                    if (big) {
                        u.rate = 1000000;
                        u.work = isCube(type) ? cubeCapacity(type) : 3;
                        u.working = lanesOf(type);
                        u.n[UP_SPEED] = 8;
                        u.reserve = {RESERVE_CAP,RESERVE_CAP,RESERVE_CAP,RESERVE_CAP};
                    }
                    int linked = cubeCapacity(M_ULT_CUBE);
                    View v = {slots,0,99,100,255,type == M_ULT_CUBE && big ? &linked : nullptr};
                    line(type,u,v);
                }

    Upgrades u = {};
    View v = {slots,100,45,100,64,nullptr};
    u.status = RUNNING;
    assert(line(M_CRUSH,u,v) == STATUS_GOOD && last == "Working 45%   20 FE/t");
    u.status = BLOCKED;
    assert(line(M_CRUSH,u,v) == STATUS_WAIT && last == "Output blocked");
    u.status = NEED_INPUT;
    assert(line(M_CRUSH,u,v) == STATUS_INFO);
    u.status = NO_POWER;
    assert(line(M_CRUSH,u,v) == STATUS_WAIT && last == "Add fuel or RF");
    u.status = RUNNING;
    u.working = 2;
    assert(line(M_FACTORY,u,v) == STATUS_GOOD && last == "2/3 lanes   40 FE/t");
    u = {};
    u.work = 88;
    assert(line(M_CUBE,u,v) == STATUS_INFO && last == "88 / 160 kFE");
    int remote = 1240;
    v.wireless = &remote;
    assert(line(M_ULT_CUBE,u,v) == STATUS_INFO && last == "1,240 / 10,240 kFE Linked");
    v.wireless = nullptr;
    u.reserve = {3000,2013,1006,0};
    line(M_FLUID_TANK,u,v);
    assert(last == "Water 3,000 / 16,000 mB");
    line(M_CHEM_TANK,u,v);
    assert(last == "H2 2013  O2 1006  C2H4 0");
    u = {};
    v.buffer = 0;
    assert(line(M_GENERATOR,u,v) == STATUS_WAIT && last == "Connect RF");
    u.channels = PIPE_RF;
    assert(line(M_GENERATOR,u,v) == STATUS_WAIT && last == "Add fuel or lava");
    u.rate = GEN_JOULES_PER_TICK;
    assert(line(M_GENERATOR,u,v) == STATUS_GOOD && last == "Making 80 FE/t");
    u = {};
    u.status = RUNNING;
    u.work = 8;
    slots[SLOT_IN] = {itemById(COAL),0,1,false};
    assert(line(M_OVEN,u,v) == STATUS_GOOD && last == "Coal Coke x1 in 4s");
    v.slow = true;
    slots[SLOT_IN].count = 6;
    assert(line(M_OVEN,u,v) == STATUS_GOOD && last == "Coal Coke x3 in 86s");
    slots[SLOT_IN] = {itemById(IRON_INGOT),0,3,false};
    slots[SLOT_SECOND] = {ourItem(COAL_COKE),0,2,false};
    u.work = SLOW_STEEL_STEPS - 1;
    assert(line(M_OVEN,u,v) == STATUS_GOOD && last == "Steel x2 in 1s");
    slots[SLOT_SECOND] = {};
    v.slow = false;
    slots[SLOT_IN] = {};
    slots[SLOT_OUT] = {ourItem(STEEL_INGOT),0,1,false};
    assert(line(M_OVEN,u,v) == STATUS_GOOD && last == "Steel ready");
    slots[SLOT_OUT] = {};
    u.work = QUARRY_LAYER;
    assert(line(M_BUILDER,u,v) == STATUS_GOOD && last == "Mining at Y 61");
    printf("PASS  %d status lines for %d machines within %d characters\n",lines,int(NUM_MACHINES),BLOCK_STATUS_SIZE-2);
}
