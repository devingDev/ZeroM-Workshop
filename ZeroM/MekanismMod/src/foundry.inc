// The Big Smeltery, a variant of the workshop block with a page of the loader instead of a screen. Its shape is in
// common/include/foundry_shell.h, what happens in the tank in melt.h. Included by coke_oven.inc, which owns the bricks.
// Saved in the numbers every block entity of ours has: reserve.* and water (the five layers of the tank), lane 0 to 3 (metal,
// shape, how often, progress of the cast), work (stirring). The furnace slots are the way in (0 and 1) and out (2) for pipes
// and hoppers, the first slots of the extra container hold what was put in by hand and has not melted yet.
#include "melt.h"
namespace foundryBlock {
using cokeOven::codeAt; using cokeOven::codeOf; using cokeOven::put;
enum { QUEUE = 8, WARM = 13, PLAYER_BAG = 0x60C, BAG = 36, KEEP_NOTE = 5 };
static void *sprites[foundry::TILES];

// ---- one look ----
// The colours of the windows. The section builder reads them from its own thread, a changed one gets a new part code.
static struct Glow { int x, y, z, color; } glows[8];
static Glow *glowAt(int x, int y, int z)
{
    for (Glow &g : glows) if (g.color && g.x == x && g.y == y && g.z == z) return &g;
    return nullptr;
}
static bool find(void *level, int x, int y, int z, coke::Spot &m)
{
    return foundry::find([&](int a, int b, int c) { return codeAt(level,a,b,c); },x,y,z,m);
}
template<class Read> static bool shared(Read read, int x, int y, int z, int a, int b, int c)     // two may share a wall
{
    return foundry::hearts(read,a,b,c,[&](int cx, int cy, int cz) {
        if (cx == x && cy == y && cz == z) return false;
        const coke::Spot other = {cx,cy,cz,foundry::whole(read,cx,cy,cz)};
        return other.face && coke::covers(other,a,b,c);
    });
}
static void loosen(void *level, int x, int y, int z)
{
    auto read = [&](int a, int b, int c) { return codeAt(level,a,b,c); };
    for (int face = 2; face < 6; ++face)
        coke::cube({x,y,z,face},[&](int a, int b, int c) {
            if (foundry::part(read(a,b,c)) && !shared(read,x,y,z,a,b,c)) put(level,a,b,c,foundry::BRICK);
            return true;
        });
}
static void look(void *level, const coke::Spot &m, int color)   // color -1: cold
{
    static int next;
    auto read = [&](int a, int b, int c) { return codeAt(level,a,b,c); };
    Glow *g = glowAt(m.x,m.y,m.z);
    const int roof = read(m.x - coke::EAST[m.face],m.y + 1,m.z - coke::SOUTH[m.face]);
    int want = foundry::PART;
    if (color >= 0) {
        const bool changed = !g || g->color != color + 1;
        if (!g) g = &glows[next++ % 8];
        *g = {m.x,m.y,m.z,color + 1};
        want = roof == foundry::GLOW ? changed ? foundry::GLOW_TOO : foundry::GLOW : roof == foundry::GLOW_TOO && !changed ? foundry::GLOW_TOO : foundry::GLOW;
    }
    coke::cube(m,[&](int a, int b, int c) {
        const int now = read(a,b,c), code = foundry::window(m,a,b,c) ? want : int(foundry::PART);
        if (now != code && foundry::wall(now) && !(foundry::lit(now) && shared(read,m.x,m.y,m.z,a,b,c))) put(level,a,b,c,code);
        return true;
    });
}

// ---- the works ----
static bool hot(void *level, const coke::Spot &m)               // lava or magma anywhere under the floor
{
    for (int i = 0; i < 9; ++i) {
        const int id = codeAt(level,m.x - coke::EAST[m.face] + i % 3 - 1,m.y - 2,m.z - coke::SOUTH[m.face] + i / 3 - 1) >> 4;
        if (id == FLOWING_LAVA || id == LAVA || id == 213) return true;
    }
    return false;
}
static melt::Works load(const Upgrades &u)
{
    melt::Works w = {};
    const int packed[melt::LAYERS] = {u.reserve.water,u.reserve.hydrogen,u.reserve.oxygen,u.reserve.ethylene,u.water};
    int n = 0;
    for (int p : packed) {
        const melt::Layer l = melt::unpack(p);
        if (l.count) w.pool.layer[n++] = l;
    }
    if (u.lane[2] > 0) w.cast.kind = u.lane[0], w.cast.shape = u.lane[1], w.cast.left = u.lane[2], w.cast.beat = u.lane[3];
    if (!melt::metal(w.cast.kind) || w.cast.shape < 0 || w.cast.shape >= melt::SHAPES) w.cast = {};
    w.stir = u.work;
    return w;
}
static void store(Upgrades &u, const melt::Works &w)
{
    const melt::Layer *l = w.pool.layer;
    u.reserve = {melt::pack(l[0]),melt::pack(l[1]),melt::pack(l[2]),melt::pack(l[3])};
    u.water = melt::pack(l[4]);
    const int cast[] = {w.cast.kind,w.cast.shape,w.cast.left,w.cast.beat};
    for (int i = 0; i < 4; ++i) u.lane[i] = int16_t(cast[i]);
    u.work = w.stir;
}
static int kindIn(const Slot &s) { return s.item && s.count > 0 && !s.tagged && !s.aux ? melt::kindOf(itemIdOf(s.item)) : int(melt::NOTHING); }
struct Input { void *box; int slot; };
static Input input(void *c, const Upgrades &u, int &kind)      // the next thing to melt
{
    for (int i = 0; u.extra && i < QUEUE; ++i) if ((kind = kindIn(readExtraSlot(u.extra,i))) != melt::NOTHING) return {u.extra,i};
    for (int slot = SLOT_IN; slot <= SLOT_SECOND; ++slot) if ((kind = kindIn(readSlot(c,slot))) != melt::NOTHING) return {c,slot};
    kind = melt::NOTHING;
    return {};
}
static int roomFor(void *c, int item)
{
    const Slot s = readSlot(c,SLOT_OUT);
    void *made = itemById(item);
    if (!made) return 0;
    return !s.item || s.count <= 0 ? maxStackOf(made) : s.item == made && !s.aux && !s.tagged ? maxStackOf(made) - s.count : 0;
}
static void pourOut(Upgrades &u)                                // the block goes: its metal falls out with the rest
{
    const melt::Works w = load(u);
    if (w.pool.total() && !extrasOf(&u)) return;
    int slot = QUEUE;
    for (const melt::Layer &l : w.pool.layer)
        if (void *item = l.count ? itemById(melt::itemOf(l.kind)) : nullptr) addToSlot(u.extra,slot++,item,0,l.count);
    store(u,{});
}
static void refresh(void *level, const BlockPos &at, void *c, const Upgrades &u);
enum { NOT_WHOLE = 100, NOT_LIT };                              // status beside those of melt::Say
static void tick(void *be, void *level)
{
    const BlockPos at = field<BlockPos>(be,BE_POS);
    const int64_t now = gameTime(level);
    if ((now + at.x * 7 + at.z * 13 + at.y) % IO_DELAY || !reactorShell::loaded(level,at.x,at.z)) return;
    Upgrades *u = bindMachine(be,level,M_FOUNDRY);
    if (!u) return;
    void *c = containerOf(be);
    auto read = [&](int a, int b, int d) { return codeAt(level,a,b,d); };
    const coke::Spot m = {at.x,at.y,at.z,foundry::whole(read,at.x,at.y,at.z)};
    if (!m.face) {
        loosen(level,at.x,at.y,at.z);
        u->status = NOT_WHOLE;
        refresh(level,at,c,*u);
        return;
    }
    // Pipes into storage take what is ready.
    const Slot ready = readSlot(c,SLOT_OUT);
    if (ready.item && ready.count > 0 && !ready.tagged) {
        useWorld(level);
        const PipezStorageApi *api = storage();
        int channels = 0;
        PipePorts ports = {};
        if (connect(api,level,at.x,at.y,at.z,u,&channels,&ports) && neighbours::stored(channels))
            if (const int gone = api->insert(level,itemIdOf(ready.item),ready.aux,ready.count)) takeFromSlot(c,SLOT_OUT,gone);
    }
    melt::Works w = load(*u);
    const melt::Pool before = w.pool;
    const bool warm = hot(level,m);
    int kind;
    Input from = {};
    const melt::Say say = w.step(warm,[&]() { from = input(c,*u,kind); return kind; },[&]() { takeFromSlot(from.box,from.slot,1); },
        [&](int item) { return roomFor(c,item); },[&](int item) { addToSlot(c,SLOT_OUT,itemById(item),0,1); });
    store(*u,w);
    const bool running = say == melt::WORKING;
    u->status = running ? int(RUNNING) : NOT_LIT + 1 + say;
    if (warm && w.pool.total()) {
        const int color = w.pool.main();
        look(level,m,color >= 0 ? color : int(melt::EMBER_STEEL));
    } else look(level,m,-1);
    for (const melt::Alloy &a : melt::ALLOYS)
        if (w.pool.of(a.metal) > before.of(a.metal) && w.pool.total() < before.total() + melt::MELT_STEPS) LOG("%s mixed",melt::nameOf(a.metal));
    machineChanged(be);
    sounds::run(level,M_FOUNDRY,at.x,at.y,at.z,*u);
    refresh(level,at,c,*u);
}
static int statusOf(const Upgrades &u) { return u.status == RUNNING ? int(melt::WORKING) : u.status > NOT_LIT ? u.status - NOT_LIT - 1 : int(melt::IDLE_NOW); }
static int say(void *level, int x, int y, int z, const Upgrades &u, char *out, int size)         // under the name of the block
{
    if (u.status == NOT_WHOLE) {
        const int n = foundry::missing([&](int a, int b, int c) { return codeAt(level,a,b,c); },x,y,z);
        sceClibSnprintf(out,size,"%d brick%s missing",n,n == 1 ? "" : "s");
        return STATUS_WAIT;
    }
    const melt::Works w = load(u);
    switch (statusOf(u)) {
    case melt::COLD: sceClibSnprintf(out,size,"Cold, needs lava below"); return STATUS_WAIT;
    case melt::NO_ROOM: sceClibSnprintf(out,size,"Take what is ready"); return STATUS_WAIT;
    case melt::TANK_FULL: sceClibSnprintf(out,size,"Tank full, cast something"); return STATUS_WAIT;
    case melt::WAITS: sceClibSnprintf(out,size,"Needs more %s",melt::nameOf(w.cast.kind)); return STATUS_WAIT;
    }
    if (w.cast.left && u.status == RUNNING) sceClibSnprintf(out,size,"%s %s",melt::nameOf(w.cast.kind),melt::shapeName(w.cast.shape));
    else sceClibSnprintf(out,size,"Molten %d / %d",w.pool.total(),int(melt::CAPACITY));
    return u.status == RUNNING ? STATUS_GOOD : STATUS_INFO;
}

// ---- the pages ----
typedef void (*OpenPage)(Tab *);
enum { TANK_ROWS = 10, LIST_ROWS = 24, LINE = 96 };
static struct TankPage { void *level; BlockPos at; int side, hold; const char *note; char text[2][TANK_ROWS][LINE]; Entry rows[TANK_ROWS]; Tab page; } tank;
static struct ListPage { char title[32], text[LIST_ROWS][LINE]; Entry rows[LIST_ROWS]; Tab page; int metal; } list;
static OpenPage opener() { return reinterpret_cast<OpenPage>(zm->getService ? zm->getService("zerom.panel.v1") : nullptr); }
static void showTank(void *) { if (OpenPage open = opener()) open(&tank.page); }
static void showList(void *) { if (OpenPage open = opener()) open(&list.page); }
static void closePage(void *) { if (OpenPage open = opener()) open(nullptr); }
// Rows run on the input thread, their work belongs to the server.
#define ON_SERVER(name,task) static void task(void *); static void name(void *arg) { zm->runOnServerTick(task,arg); }
ON_SERVER(takeReady,takeTask)
ON_SERVER(toInputs,inputsTask)
ON_SERVER(toTank,tankTask)
ON_SERVER(stopCast,stopTask)
ON_SERVER(toCasts,castsTask)
ON_SERVER(startCast,castTask)
ON_SERVER(backOut,backTask)
ON_SERVER(putAlloy,alloyTask)
ON_SERVER(putOne,oneTask)
#undef ON_SERVER

struct Open { SharedPtr be; Upgrades *u; void *c, *player, *bag; };         // the smeltery of the page, if the player is still there
static bool begin(Open &o)
{
    o = {};
    int x, y, z;
    void *level = playerLevel(x,y,z);
    const BlockPos &p = tank.at;
    if (!zm->Server || !level || level != tank.level || isClient(level) || !persistence::ready || codeAt(level,p.x,p.y,p.z) != foundry::HEART ||
        (x - p.x) * (x - p.x) + (y - p.y) * (y - p.y) + (z - p.z) * (z - p.z) > 144) { zm->runOnMainThread(closePage,nullptr); return false; }
    o.be = blockEntityAt(level,&p);
    o.u = o.be.ptr ? bindMachine(o.be.ptr,level,M_FOUNDRY) : nullptr;
    o.player = zm->Server;
    o.bag = field<void *>(o.player,PLAYER_BAG);
    if (o.u && extrasOf(o.u) && o.bag) { o.c = containerOf(o.be.ptr); return true; }
    release(o.be);
    return false;
}
static void end(Open &o, const char *note, bool show)
{
    if (note) { tank.note = note; tank.hold = KEEP_NOTE; }
    machineChanged(o.be.ptr);
    refresh(tank.level,tank.at,o.c,*o.u);
    const Slot ready = readSlot(o.c,SLOT_OUT);
    release(o.be);
    if (show) { tank.page.current_selected_entry = !ready.item || ready.count <= 0; zm->runOnMainThread(showTank,nullptr); }
}
static void refresh(void *level, const BlockPos &at, void *c, const Upgrades &u)
{
    if (level != tank.level || at.x != tank.at.x || at.y != tank.at.y || at.z != tank.at.z) return;
    const melt::Works w = load(u);
    const Slot out = readSlot(c,SLOT_OUT);
    const bool ready = out.item && out.count > 0;
    char (*text)[LINE] = tank.text[tank.side ^= 1];             // the page in sight is read by another thread: write into the other half
    Entry rows[TANK_ROWS];                                      // put in place as a whole at the end
    for (int i = 0; i < TANK_ROWS; ++i) { text[i][0] = 0; rows[i] = {text[i],nullptr,nullptr,false,false}; }
    if (ready) sceClibSnprintf(pagePicture(text[0],itemIdOf(out.item),out.aux,0),16,"%d",out.count);
    else if (w.cast.left) pagePicture(text[0],melt::castItem(w.cast.kind,w.cast.shape),0,1);
    sceClibSnprintf(text[1],LINE,"Put metal in");
    sceClibSnprintf(text[2],LINE,"%s",w.cast.left ? "Stop casting" : "Close");
    rows[0].func = takeReady;
    rows[1].func = toInputs;
    rows[2].func = w.cast.left ? stopCast : closePage;
    char *to = text[8];
    *to++ = PAGE_TANK;
    const int done = w.cast.left ? w.cast.beat * 100 / melt::CAST_STEPS : ready ? 100 : 0;
    to += sceClibSnprintf(to,40,"%d\t%d\t%d\t",w.pool.total(),int(melt::CAPACITY),done);
    if (w.cast.left == melt::ALWAYS) to += sceClibSnprintf(to,16,"Always\t");
    else if (w.cast.left) to += sceClibSnprintf(to,16,"%d left\t",w.cast.left);
    else to += sceClibSnprintf(to,16,"%s\t",ready ? "Ready" : "");
    int row = 3;
    for (const melt::Layer &l : w.pool.layer) {
        if (!l.count) continue;
        sceClibSnprintf(pagePicture(text[row],melt::itemOf(l.kind),0,0),LINE - 4,"%s\t%d",melt::nameOf(l.kind),l.count);
        rows[row].func = melt::metal(l.kind) ? toCasts : backOut;
        rows[row++].funcArg = reinterpret_cast<void *>(uintptr_t(l.kind));
        to += sceClibSnprintf(to,12,"%02d%06x%c",l.count,unsigned(melt::colorOf(l.kind)),melt::metal(l.kind) ? 'm' : '-');
    }
    // One line says what to do next: the last button first, then what is wrong, then what an alloy is waiting for.
    char *say = text[9];
    const int status = u.status == NOT_WHOLE ? int(NOT_WHOLE) : statusOf(u);
    const melt::Hint hint = melt::hint(w.pool);
    if (tank.hold > 0) { --tank.hold; sceClibSnprintf(say,LINE,"%s",tank.note); }
    else if (status == NOT_WHOLE) sceClibSnprintf(say,LINE,"It needs all 26 bricks around it.");
    else if (status == melt::COLD) sceClibSnprintf(pagePicture(say,327,0,0),LINE - 4,"Cold. It needs lava below.");
    else if (status == melt::NO_ROOM) sceClibSnprintf(say,LINE,"Take what is ready first.");
    else if (status == melt::WAITS)
        sceClibSnprintf(pagePicture(say,melt::itemOf(w.cast.kind),0,1),LINE - 4,"%d more to cast it",melt::costOf(w.cast.shape) - w.pool.of(w.cast.kind));
    else if (hint.alloy >= 0) {
        const melt::Alloy &a = melt::ALLOYS[hint.alloy];
        say = pagePicture(say,melt::itemOf(hint.kind),0,1);
        say += sceClibSnprintf(say,16,"%d more: ",hint.count);
        sceClibSnprintf(pagePicture(say,melt::itemOf(a.metal),0,0),40,"%s",melt::nameOf(a.metal));
    }
    else if (status == melt::TANK_FULL) sceClibSnprintf(say,LINE,"The tank is full. Cast something.");
    else if (!w.pool.total() && status != melt::WORKING) sceClibSnprintf(say,LINE,"Empty. Put metal in.");
    else if (!w.cast.left) sceClibSnprintf(say,LINE,"Pick a metal to cast it.");
    for (int i = 0; i < TANK_ROWS; ++i) tank.rows[i] = rows[i];
    static char title[] = "Big Smeltery";
    tank.page = {title,tank.rows,TANK_ROWS,tank.page.current_selected_entry};
}
static void use(void *level, const BlockPos *pos, void *state, void *player)
{
    if (!opener()) return tell(player,"This needs all matching Workshop files.");
    if (player != zm->Server) return tell(player,"Only the host can use this.");
    if (!ensureBlockEntity(level,pos,state)) return;
    const int gone = foundry::missing([&](int a, int b, int c) { return codeAt(level,a,b,c); },pos->x,pos->y,pos->z);
    if (gone) {
        char line[96];
        sceClibSnprintf(line,sizeof line,"Put Smeltery Bricks around it to a 3x3x3 cube. %d missing. It is the middle of the front.",gone);
        tell(player,line);
    }
    tank.level = level;
    tank.at = *pos;
    tank.hold = 0;
    Open o;
    if (begin(o)) end(o,nullptr,true);
}
static int intoBag(void *bag, void *item, int aux, int n)      // like stacks first. Says how many went in
{
    int left = n;
    const int most = maxStackOf(item);
    for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < BAG && left; ++i) {
        const Slot s = readSlot(bag,i);
        const bool empty = !s.item || s.count <= 0;
        if (pass ? !empty : empty || s.item != item || s.aux != aux || s.tagged || s.count >= most) continue;
        const int put = left < most - (empty ? 0 : s.count) ? left : most - (empty ? 0 : s.count);
        addToSlot(bag,i,item,aux,put);
        left -= put;
    }
    return n - left;
}
static void pop(float pitch)
{
    void *sound = *static_cast<void **>(gameData(0x81DA6984));
    SharedPtr nobody = {nullptr,nullptr,{0,0}};
    if (sound) vslot<void (*)(void *, SharedPtr *, const BlockPos *, void *, float, float, float, int)>(tank.level,55)(tank.level,&nobody,&tank.at,sound,.3f,pitch,16.0f,4);
}
static void takeTask(void *)
{
    Open o;
    if (!begin(o)) return;
    const Slot s = readSlot(o.c,SLOT_OUT);
    const int got = s.item && s.count > 0 && !s.tagged ? intoBag(o.bag,s.item,s.aux,s.count) : 0;
    if (got) { takeFromSlot(o.c,SLOT_OUT,got); pop(1.4f); }
    tank.hold = 0;
    end(o,s.item && got < s.count ? "Your bag is full. The rest stays here." : nullptr,false);
}
static void tankTask(void *) { Open o; if (begin(o)) end(o,nullptr,true); }
static void stopTask(void *)
{
    Open o;
    if (!begin(o)) return;
    melt::Works w = load(*o.u);
    w.cast = {};
    store(*o.u,w);
    end(o,"Stopped. The metal stays in the tank.",false);
}
static void backTask(void *arg)                                 // an Ember or the like that is not needed after all
{
    const int kind = int(uintptr_t(arg));
    Open o;
    if (!begin(o)) return;
    melt::Works w = load(*o.u);
    void *item = melt::valid(kind) ? itemById(melt::itemOf(kind)) : nullptr;
    const int got = item ? intoBag(o.bag,item,0,w.pool.of(kind)) : 0;
    if (got && w.pool.take(kind,got)) { store(*o.u,w); pop(1.2f); }
    end(o,got ? "Back in your bag." : "Your bag is full.",false);
}

// ---- what to cast ----
static char *newRow(int &n, ZeroMTask task, int value)
{
    char *text = list.text[n];
    text[0] = 0;
    list.rows[n++] = {text,task,reinterpret_cast<void *>(uintptr_t(value)),false,false};
    return text;
}
static void openList(const char *title, int rows, int selected)
{
    sceClibSnprintf(list.title,sizeof list.title,"%s",title);
    list.page = {list.title,list.rows,rows,selected < rows ? selected : 0};
    zm->runOnMainThread(showList,nullptr);
}
static void castsTask(void *arg)
{
    const int metal = int(uintptr_t(arg));
    Open o;
    if (!melt::metal(metal) || !begin(o)) return;
    const int have = load(*o.u).pool.of(metal);
    int n = 0;
    for (int shape = 0; shape < melt::SHAPES; ++shape) {
        const int cost = melt::costOf(shape), item = melt::castItem(metal,shape);
        sceClibSnprintf(pagePicture(newRow(n,startCast,metal | shape << 8 | 1 << 16),item,0,have < cost),LINE - 4,"%s\t%d",melt::shapeName(shape),cost);
        if (shape != melt::INGOT) continue;
        if (have > 1) sceClibSnprintf(pagePicture(newRow(n,startCast,metal | have << 16),item,0,0),LINE - 4,"All as ingots\t%d",have);
        sceClibSnprintf(pagePicture(newRow(n,startCast,metal | melt::ALWAYS << 16),item,0,0),LINE - 4,"Keep casting ingots");
    }
    sceClibSnprintf(newRow(n,toTank,0),LINE,"Back");
    release(o.be);
    openList(melt::nameOf(metal),n,0);
}
static void castTask(void *arg)
{
    const int value = int(uintptr_t(arg)), metal = value & 255, shape = value >> 8 & 255, times = value >> 16;
    Open o;
    if (!begin(o)) return;
    melt::Works w = load(*o.u);
    const char *note = nullptr;
    if (melt::metal(metal) && shape < melt::SHAPES && !roomFor(o.c,melt::castItem(metal,shape))) note = "Take what is ready first.";
    else if (w.order(metal,shape,times)) { store(*o.u,w); LOG("casting %s %s x%d",melt::nameOf(metal),melt::shapeName(shape),w.cast.left); }
    end(o,note,true);
}

// ---- what to put in: from the bag, the rest from storage beside the player ----
static PipeCraftItem stored[melt::KINDS];                       // one row for every kind, in the order of keys
static int carried[melt::KINDS], keys[melt::KINDS], keyCount, controller[3];
static bool linked;
static void countStock(void *bag)
{
    keyCount = 0;
    for (int k = 0; k < melt::KINDS; ++k) if (melt::valid(k)) {
        keys[keyCount] = k;
        carried[k] = 0;
        stored[keyCount++] = {melt::itemOf(k),0,0};
    }
    for (int i = 0; i < BAG; ++i) {
        const Slot s = readSlot(bag,i);
        const int k = kindIn(s);
        if (k != melt::NOTHING) carried[k] += s.count;
    }
    int x, y, z;
    void *level = playerLevel(x,y,z);
    const PipezStorageApi *api = storage();
    linked = level && api && api->version >= 6 && api->craftStock && api->craftSpend && api->craftStock(level,x,y,z,controller,stored,keyCount) == 1;
}
static int have(int kind)
{
    int n = carried[kind];
    for (int i = 0; linked && i < keyCount; ++i) if (keys[i] == kind) n += stored[i].count;
    return n;
}
struct Bill { void *bag; melt::Part part[melt::MOST]; };
static int payFromBag(void *arg)
{
    const Bill &b = *static_cast<Bill *>(arg);
    for (int pass = 0; pass < 2; ++pass)                        // look first, so that a refusal changes nothing
        for (const melt::Part &q : b.part) {
            int left = q.count;
            for (int i = 0; i < BAG && left > 0; ++i) {
                const Slot s = readSlot(b.bag,i);
                if (kindIn(s) != q.kind) continue;
                const int n = s.count < left ? s.count : left;
                if (pass) takeFromSlot(b.bag,i,n);
                left -= n;
            }
            if (left > 0) return 0;
        }
    return 1;
}
static bool queueRoom(void *box, const melt::Part (&parts)[melt::MOST])
{
    int free = 0;
    for (int i = 0; i < QUEUE; ++i) free += !readExtraSlot(box,i).item;
    for (const melt::Part &q : parts) {
        if (!q.count) continue;
        bool joins = false;
        for (int i = 0; i < QUEUE && !joins; ++i) {
            const Slot s = readExtraSlot(box,i);
            joins = kindIn(s) == q.kind && s.count + q.count <= maxStackOf(s.item);
        }
        if (!joins && --free < 0) return false;
    }
    return true;
}
static const char *putIn(Open &o, const melt::Part (&parts)[melt::MOST])   // nullptr: done, otherwise why not
{
    countStock(o.bag);
    Bill bill = {o.bag,{}};
    PipeCraftItem need[melt::MOST];
    int fetched = 0;
    for (int i = 0; i < melt::MOST; ++i) {
        const melt::Part &q = parts[i];
        if (!q.count) continue;
        if (have(q.kind) < q.count) return "Something is missing now.";
        const int own = carried[q.kind] < q.count ? carried[q.kind] : q.count;
        bill.part[i] = {q.kind,(signed char)own};
        if (own < q.count) need[fetched++] = {melt::itemOf(q.kind),0,q.count - own};
    }
    if (!queueRoom(o.u->extra,parts)) return "Let it melt first.";
    if ((fetched ? storage()->craftSpend(tank.level,controller,need,fetched,payFromBag,&bill) : payFromBag(&bill)) != 1) return "Something is missing now.";
    vslot<void (*)(void *)>(o.bag,C_SET_CHANGED)(o.bag);
    for (const melt::Part &q : parts) {
        if (!q.count) continue;
        void *item = itemById(melt::itemOf(q.kind));
        int slot = -1;
        for (int i = 0; i < QUEUE && slot < 0; ++i) {
            const Slot s = readExtraSlot(o.u->extra,i);
            if (kindIn(s) == q.kind && s.count + q.count <= maxStackOf(item)) slot = i;
        }
        for (int i = 0; i < QUEUE && slot < 0; ++i) if (!readExtraSlot(o.u->extra,i).item) slot = i;
        addToSlot(o.u->extra,slot,item,0,q.count);
    }
    pop(.8f);
    return nullptr;
}
static void showInputs(void *bag, int selected, int last = melt::NOTHING)       // last: used up just now, its row stays under the cursor
{
    countStock(bag);
    int n = 0;
    for (int i = 0; i < melt::ALLOY_COUNT; ++i) {               // a whole batch at once, first the ones that work
        const melt::Alloy &a = melt::ALLOYS[i];
        char *to = newRow(n,putAlloy,i);
        for (const melt::Part &q : a.in) if (q.count) {
            to = pagePicture(to,melt::itemOf(q.kind),0,have(q.kind) < q.count);
            to += sceClibSnprintf(to,8,"%d ",q.count);
        }
        *to++ = '>';
        *to++ = ' ';
        sceClibSnprintf(pagePicture(to,melt::itemOf(a.metal),0,0),40,"%s",melt::nameOf(a.metal));
    }
    for (int i = 0; i < keyCount; ++i) {
        const int all = have(keys[i]);
        if (all || keys[i] == last)
            sceClibSnprintf(pagePicture(newRow(n,putOne,keys[i]),melt::itemOf(keys[i]),0,!all),LINE - 4,"%s\t%d",melt::nameOf(keys[i]),all);
    }
    sceClibSnprintf(newRow(n,toTank,0),LINE,"Back");
    openList("Put metal in",n,selected);
}
static void inputsTask(void *) { Open o; if (!begin(o)) return; showInputs(o.bag,0); release(o.be); }
static void alloyTask(void *arg)
{
    const unsigned i = unsigned(uintptr_t(arg));
    Open o;
    if (i >= unsigned(melt::ALLOY_COUNT) || !begin(o)) return;
    end(o,putIn(o,melt::ALLOYS[i].in),true);
}
static void oneTask(void *arg)                                  // the list stays open: press again for more
{
    const int kind = int(uintptr_t(arg)), row = list.page.current_selected_entry;
    Open o;
    if (!melt::valid(kind) || !begin(o)) return;
    const melt::Part parts[melt::MOST] = {{(signed char)kind,1},{},{}};
    if (const char *why = putIn(o,parts)) return end(o,why,true);
    machineChanged(o.be.ptr);
    showInputs(o.bag,row,kind);
    release(o.be);
}

// ---- pictures ----
static void icons(void *registry)
{
    for (int i = 0; i < foundry::TILES; ++i) {
        char16_t name[] = u"zerom_melt_00";
        name[11] = char16_t(u'0' + i / 10);
        name[12] = char16_t(u'0' + i % 10);
        GameString text(name);
        sprites[i] = vslot<void *(*)(void *, GameWString *)>(registry,2)(registry,&text.s);
    }
}
static void *plain() { return oreBlock ? field<void *>(oreBlock,0x8C + 4 * V_MELT_BRICK) : nullptr; }
static void *picture(void *source, const BlockPos *pos, int side, int code)       // nullptr: not ours
{
    if (code != foundry::HEART && !foundry::part(code)) return nullptr;
    void *alone = code == foundry::HEART && side == 2 ? sprites[foundry::FRONT] : plain();
    if (!source || !pos) return alone;
    auto read = [&](int x, int y, int z) {
        const BlockPos p = {x,y,z};
        return unsigned(y) > 255 ? 0 : codeOf(vslot<void *(*)(void *, const BlockPos *)>(source,7)(source,&p));
    };
    coke::Spot m = {pos->x,pos->y,pos->z,0};
    if (code == foundry::HEART) {
        if (!(m.face = foundry::facing(read,m.x,m.y,m.z))) return side > 1 ? sprites[foundry::FRONT] : plain();
    } else if (!foundry::find(read,pos->x,pos->y,pos->z,m)) return plain();
    if (side < 1) return plain();
    int x, y, z;
    foundry::signal(m,side,x,y,z);
    const Glow *g = foundry::lit(read(x,y,z)) ? glowAt(m.x,m.y,m.z) : nullptr;
    const int tile = foundry::tile(m,pos->x,pos->y,pos->z,side,foundry::lit(read(x,y,z)) ? g ? g->color - 1 : int(melt::EMBER_STEEL) : -1);
    return tile < 0 ? plain() : sprites[tile];
}
static bool usePart(void *self, void *level, const BlockPos *pos, void **player, int hand, void *dir, float hx, float hy, float hz)
{
    coke::Spot m;
    if (!find(level,pos->x,pos->y,pos->z,m)) return false;
    const BlockPos at = {m.x,m.y,m.z};
    return machineUse(self,level,&at,stateAt(level,m.x,m.y,m.z),player,hand,dir,hx,hy,hz,false);
}
static void animate(void *level, const BlockPos *pos)           // client: sparks and smoke over the pool
{
    coke::Spot m;
    if (!find(level,pos->x,pos->y,pos->z,m) || pos->y != m.y + 1) return;
    static unsigned seed = 1;
    auto random = [] { seed = seed * 1103515245u + 12345u; return double(seed >> 16 & 1023) / 1023 - .5; };
    auto add = gameFn<void (*)(void *, void *, int, int, double, double, double, double, double, double, int, int)>(cokeOven::FN_ADD_PARTICLE);
    void *smoke = *static_cast<void **>(gameData(cokeOven::SMOKE)), *flame = *static_cast<void **>(gameData(cokeOven::FLAME));
    if (smoke) add(level,smoke,0,0,pos->x + .5 + .6 * random(),pos->y + 1.05,pos->z + .5 + .6 * random(),0,.03,0,0,0);
    if (flame) add(level,flame,0,0,pos->x + .5 + .6 * random(),pos->y + 1.03,pos->z + .5 + .6 * random(),0,.01,0,0,0);
}
} // namespace foundryBlock
