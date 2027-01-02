// One line under the block name for the machine the player is looking at.
// Server thread only. Use the status the machine published on its last tick,
// the same one its own screen shows. Never run a job or open a supply here.
#include "../../common/include/block_status.h"

namespace blockStatus {
static int say(char *out, int size, int tone, const char *text)
{
    sceClibSnprintf(out,size,"%s",text);
    return tone;
}

static int percent(int n, int total)
{
    if (total <= 0 || n <= 0) return 0;
    return n >= total ? 100 : (int)((int64_t)n * 100 / total);
}

// Waiting for work is normal. Amber is for a job the player can unblock.
static int toneOf(int status)
{
    switch (status) {
    case IDLE: case FULL_POWER: case SCANNING: case NO_WASTE: case NEED_INPUT: case BUFFERING:
    case WAIT_GAS_JOB: case H2_FULL: case LOCAL_TANK: case DIRECT_TANK: case CUBE_FULL:
    case CROP_STOCKED: case BIO_STOCKED: case DISCHARGING: return STATUS_INFO;
    case RUNNING: case FINISHED: case CHARGING: return STATUS_GOOD;
    default: return STATUS_WAIT;
    }
}

static int power(char *out, int size, const char *verb, int joules)
{
    char n[16];
    fmtThousands(n,toFE(joules));
    sceClibSnprintf(out,size,"%s%s FE/t",verb,n);
    return STATUS_GOOD;
}

struct View {
    void *container;
    int buffer, cook, cookMax, y;
    const int *wireless;  // kFE of a linked Ultimate Cube, null otherwise
    bool slow;            // the big Coke Oven
};

static int generator(int type, const Upgrades &u, const View &v, char *out, int size)
{
    if (type == M_GAS) {
        if (const char *action = feedback::gasLink(u.channels).action) return say(out,size,STATUS_WAIT,action);
        if (u.rate > 0) return power(out,size,"Making ",u.rate);
        return say(out,size,STATUS_INFO,"Waiting for gas or room");
    }
    if (const char *hint = feedback::powerHint(u.channels)) return say(out,size,STATUS_WAIT,hint);
    if (u.rate > 0) return power(out,size,"Making ",u.rate);
    Slot fuel = readSlot(v.container,SLOT_SECOND);
    if (v.buffer > 0 || (fuel.item && menuInputs::second(type,fuel))) return say(out,size,STATUS_INFO,"Power storage full");
    return say(out,size,STATUS_WAIT,feedback::fuelHint(type,fuel,u.source));
}

static int processor(int type, const Upgrades &u, const View &v, char *out, int size)
{
    if (isFactory(type)) {
        if (u.working > 0) {
            char n[16];
            fmtThousands(n,(int)(toFE(J_PER_TICK) * usageOf(&u) * u.working + 0.5f));
            sceClibSnprintf(out,size,"%d/%d lanes   %s FE/t",u.working,lanesOf(type),n);
            return STATUS_GOOD;
        }
    } else if (u.status == RUNNING) {
        char n[16];
        fmtThousands(n,(int)(toFE(J_PER_TICK) * usageOf(&u) + 0.5f));
        sceClibSnprintf(out,size,"Working %d%%   %s FE/t",percent(v.cook,v.cookMax),n);
        return STATUS_GOOD;
    } else if (type == M_INFUSE && u.status != BLOCKED && u.status != NO_POWER) {
        if (const char *tip = feedback::infusionTip(v.container,u.tank,v.buffer > 0))
            return say(out,size,u.status == NEED_INPUT ? STATUS_INFO : STATUS_WAIT,tip);
    }
    if (u.status == NO_POWER) return say(out,size,STATUS_WAIT,isFactory(type) ? "Needs RF" : "Add fuel or RF");
    return say(out,size,toneOf(u.status),workText(u.status));
}

static int describe(int type, const Upgrades &u, const View &v, char *out, int size)
{
    char a[16], b[16];
    if (isCube(type)) {
        fmtThousands(a,v.wireless ? *v.wireless : u.work);
        fmtThousands(b,cubeCapacity(type));
        sceClibSnprintf(out,size,"%s / %s kFE%s",a,b,v.wireless ? " Linked" : "");
        return STATUS_INFO;
    }
    switch (type) {
    case M_FLUID_TANK:
        fmtThousands(a,u.reserve.water);
        fmtThousands(b,RESERVE_CAP);
        sceClibSnprintf(out,size,"Water %s / %s mB",a,b);
        return STATUS_INFO;
    case M_CHEM_TANK:
        sceClibSnprintf(out,size,"H2 %d  O2 %d  C2H4 %d",u.reserve.hydrogen,u.reserve.oxygen,u.reserve.ethylene);
        return STATUS_INFO;
    case M_OVEN: {
        OvenStep step = ovenPrompt(v.container,u.status);
        if (u.status == RUNNING && (step == MAKING_COKE || step == MAKING_STEEL)) {
            const bool steel = step == MAKING_STEEL;
            sceClibSnprintf(out,size,"%s x%d in %ds",steel ? "Steel" : "Coal Coke",
                            ovenLoad(v.container,v.slow,steel),ovenSeconds(ovenSteps(v.container,v.slow),u.work));
            return STATUS_GOOD;
        }
        if (step == BAKE_COAL && v.slow) return say(out,size,STATUS_INFO,"Add up to 3 coal in the centre");
        static const char *const next[] = {
            "Add coal", "Baking Coal Coke", "Coal Coke ready", "Add Coal Coke on the left",
            "Add iron", "Making Steel", "Steel ready", "Output blocked", "Check input"
        };
        static_assert(sizeof next / sizeof *next == OVEN_WRONG + 1, "missing oven step");
        return say(out,size,step == MOVE_COKE || step == TAKE_STEEL ? STATUS_GOOD :
                   step == OVEN_BLOCKED || step == OVEN_WRONG ? STATUS_WAIT : STATUS_INFO,next[step]);
    }
    default: break;
    }
    if (isGenerator(type)) return generator(type,u,v,out,size);
    if (!networkBar(type)) return processor(type,u,v,out,size);
    if (u.status != RUNNING) return say(out,size,toneOf(u.status),workText(u.status));
    switch (type) {
    case M_CLOCHE: {
        Crop other{};
        const Crop *crop = cropOf(readSlot(v.container,SLOT_IN),&other);
        sceClibSnprintf(out,size,"Growing %s %d%%",crop ? crop->name : "crops",percent(u.work,CLOCHE_STEPS));
        return STATUS_GOOD;
    }
    case M_FARM: {
        const FarmPlan p = farmPlan(readSlot(v.container,SLOT_IN),u.extra ? readExtraSlot(u.extra,FILTER_FIRST) : Slot{});
        sceClibSnprintf(out,size,"%s %d%%",p.aim ? p.aim->name : p.card.mob < 0 ? "Farm" : mobs::MOBS[p.card.mob].name,
                        percent(u.work,farmSteps(u,p.card.rank())));
        return STATUS_GOOD;
    }
    case M_REACTOR:
        fmtThousands(a,toFE(u.rate));
        sceClibSnprintf(out,size,"Fuel %d%%   +%s FE/t",percent(u.work,REACTOR_CYCLES),a);
        return STATUS_GOOD;
    case M_BUILDER: {
        int y = v.y - 2 - u.work / QUARRY_LAYER;
        sceClibSnprintf(out,size,"Mining at Y %d",y > 0 ? y : 0);
        return STATUS_GOOD;
    }
    case M_BARREL:
        sceClibSnprintf(out,size,"Decay in %d s",(DECAY_CYCLES - u.work + 1) / 2);
        return STATUS_GOOD;
    default: return power(out,size,"Using ",u.rate);
    }
}

#ifndef BLOCK_STATUS_TEST
} // namespace blockStatus
namespace cokeOven { static bool find(void *level, int x, int y, int z, coke::Spot &m); }
namespace reactorShell { static bool find(void *level, int x, int y, int z, coke::Spot &m); }
namespace foundryBlock {
static bool find(void *level, int x, int y, int z, coke::Spot &m);
static int say(void *level, int x, int y, int z, const Upgrades &u, char *out, int size);
}
namespace machineLoad { static void look(void *level, const BlockPos &at, int type, void *be); }
namespace blockStatus {
static int query(void *level, int x, int y, int z, int code, char *out, int size)
{
    code = wsids::localState(code);
    if (!level || !out || size < BLOCK_STATUS_SIZE || isClient(level) || !persistence::ready) return STATUS_NONE;
    void *state = stateAt(level,x,y,z);
    if (!state || wsids::localState(field<int>(state,8)) != code) return STATUS_NONE;
    if (bigMachine::part(code)) {           // any block of a Coke Oven or reactor speaks for its heart
        coke::Spot m;
        if (coke::part(code) ? !cokeOven::find(level,x,y,z,m) : foundry::part(code) ? !foundryBlock::find(level,x,y,z,m) : !reactorShell::find(level,x,y,z,m)) return STATUS_NONE;
        x = m.x, y = m.y, z = m.z;
        state = stateAt(level,x,y,z);
    }
    if (code == (ZM_BLOCK_PIPEZ << 4 | 8)) {
        // The controller's own balance. Never walk its network for a label.
        WorkshopResources r = {};
        if (!describeResources(level,x,y,z,&r)) return STATUS_NONE;
        char a[16], b[16];
        fmtThousands(a,r.energyFE);
        fmtThousands(b,toFE(NET_CAPACITY));
        sceClibSnprintf(out,size,"Power %s / %s FE",a,b);
        return STATUS_INFO;
    }
    if (code == (ZM_BLOCK_PIPEZ << 4 | waystone::DATA) || code == (ZM_BLOCK_PIPEZ << 4 | waystone::TOP)) {
        int dim, i = -1;
        if ((code & 15) == waystone::TOP) --y;
        const waystone::Table *t = waystoneTable(level,&dim);
        if (t) i = t->find(dim,x,y,z);
        if (i < 0) return say(out,size,STATUS_WAIT,"Use it once to list it");
        int name = t->stones[i].name, copy = waystone::copyOf(name);
        const char *word = waystone::NAMES[waystone::word(name)];
        if (copy) sceClibSnprintf(out,size,"%s %d",word,copy+1);
        else sceClibSnprintf(out,size,"%s",word);
        return STATUS_INFO;
    }
    int type = typeOfState(state);
    if (type < 0 || type == M_GRAVE) return STATUS_NONE;
    BlockPos at = {x,y,z};
    SharedPtr be = blockEntityAt(level,&at);
    int tone = STATUS_NONE;
    // Only a block entity wearing our vtable has ticked and owns a record.
    if (be.ptr && beVtable && field<void **>(be.ptr,0) == beVtable) {
        if (const Upgrades *u = type >= M_SOLAR ? upgradesOf(be.ptr,false) : nullptr) tone = type == M_FOUNDRY ? foundryBlock::say(level,x,y,z,*u,out,size) : type == M_DRILL ? drill::say(*u,out,size) : solar::say(level,x,y,z,*u,out,size);
        else if (const Upgrades *u = upgradesOf(be.ptr,false)) {
            useWorld(level);
            View v = {containerOf(be.ptr),field<int>(be.ptr,BE_BURN),field<int>(be.ptr,BE_COOK),
                      field<int>(be.ptr,BE_COOK_MAX),y,
                      type == M_ULT_CUBE ? wirelessBalance(level,be.ptr) : nullptr,type == M_OVEN && slowOven(level,be.ptr)};
            tone = describe(type,*u,v,out,size);
            machineLoad::look(level,at,type,be.ptr);
        }
    }
    release(be);
    return tone;
}
#endif
} // namespace blockStatus
