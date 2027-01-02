// Waystones: a placed block that lists every other one and takes the player
// there. The table is saved with the world (common/include/waystones.h). The
// panel shows copies. All table and world access stays on the server thread.
#include "../../common/include/waystones.h"
#include "../../common/include/page_pictures.h"
#include "../../common/include/panel_pictures.h"
static_assert(PICTURE_PLACES + waystone::WORDS == PICTURE_OWN_END,"every Waystone name needs a picture (tools/panel_art.py)");

static const int P_IS_ALIVE = 88, P_IS_PASSENGER = 125, P_TELEPORT = 193;   // ServerPlayer vtable
static const int SLOT_IS_SOLID_RENDER = 56;                                 // Block vtable: a full opaque cube
static struct WayPanel {
    void *level;
    BlockPos at;
    int count;
    waystone::Stone to[waystone::LIMIT];
    char names[waystone::LIMIT][72], rename[2][48];
    char title[48];
    Entry rows[waystone::LIMIT + 3];
    Tab page;
} ways;

static waystone::Table *wayTable(void *level, int *dim)
{
    auto open = zm->apiVersion >= 9 ? reinterpret_cast<waystone::Service>(zm->getService(WAYSTONE_SERVICE)) : nullptr;
    return open && level ? open(level,dim) : nullptr;
}
static void wayName(char *out, int size, int name)
{
    if (int copy = waystone::copyOf(name)) sceClibSnprintf(out,size,"%s %d",waystone::NAMES[waystone::word(name)],copy+1);
    else sceClibSnprintf(out,size,"%s",waystone::NAMES[waystone::word(name)]);
}

// ---- two halves, one item ----
// Breaking either half drops one Waystone through the game's own drop code,
// which asks for the item's data here. The other half then goes silently.
static const int SLOT_DROP_AUX = 74, SLOT_SILK_ITEM = 103;   // Block vtable
static const uint32_t FN_DESTROY_BLOCK = 0x8126971C;         // Level::destroyBlock(pos, drop)
static void *stateById(int id, int data);
static void place(void *level, int x, int y, int z, void *state);
static void *wayWhole(void *state)
{
    return state && wsids::localState(field<int>(state,8)) == ((PIPE_ID << 4) | V_WAYTOP) ? stateById(PIPE_ID,V_WAYSTONE) : state;
}
static int wayDropAux(void *self, void *state)
{
    void **base = reinterpret_cast<void **>(gameText(CLAY_VTABLE_START)) + 2;
    return reinterpret_cast<int (*)(void *, void *)>(base[SLOT_DROP_AUX])(self,wayWhole(state));
}
static void waySilkItem(SharedPtr *out, void *self, void *state)
{
    void **base = reinterpret_cast<void **>(gameText(CLAY_VTABLE_START)) + 2;
    reinterpret_cast<void (*)(SharedPtr *, void *, void *)>(base[SLOT_SILK_ITEM])(out,self,wayWhole(state));
}
// Raise the top half if it is missing. False when something is in the way.
static bool wayRaise(void *level, const BlockPos &p)
{
    if (ourDataAt(level,p.x,p.y+1,p.z) == V_WAYTOP) return true;
    void *above = stateAt(level,p.x,p.y+1,p.z);
    if (!above || !waystone::replaceable(wsids::localState(field<int>(above,8)))) return false;
    place(level,p.x,p.y+1,p.z,stateById(PIPE_ID,V_WAYTOP));
    return true;
}
// One tick after either half was placed.
static void waySettle(void *level, const BlockPos &p, int data)
{
    auto destroy = gameFn<bool (*)(void *, const BlockPos *, bool)>(FN_DESTROY_BLOCK);
    if (data == V_WAYTOP) {
        // Nothing of its own to give back without a base.
        if (ourDataAt(level,p.x,p.y-1,p.z) != V_WAYSTONE) destroy(level,&p,false);
        return;
    }
    if (!wayRaise(level,p)) {
        destroy(level,&p,true);
        if (zm->Server) tell(zm->Server,"A Waystone needs two free blocks of height.");
        return;
    }
    int dim;
    if (auto *t = wayTable(level,&dim)) t->add(dim,p.x,p.y,p.z);
}
static void wayRemoved(void *level, const BlockPos &p, int data)
{
    static bool busy;
    if (data != V_WAYSTONE && data != V_WAYTOP) return;
    int dim;
    if (data == V_WAYSTONE)
        if (auto *t = wayTable(level,&dim)) t->remove(dim,p.x,p.y,p.z);
    if (busy) return;
    busy = true;
    int y = data == V_WAYSTONE ? p.y+1 : p.y-1;
    if (ourDataAt(level,p.x,y,p.z) == (data == V_WAYSTONE ? V_WAYTOP : V_WAYSTONE))
        place(level,p.x,y,p.z,stateById(0,0));
    busy = false;
}

static void closePanel()
{
    if (OpenPage open = reinterpret_cast<OpenPage>(zm->getService("zerom.panel.v1"))) open(nullptr);
}
static void showWayPage(void *)
{
    if (OpenPage open = reinterpret_cast<OpenPage>(zm->getService("zerom.panel.v1"))) open(&ways.page);
}

static bool wayClear(void *level, const waystone::Stone &to, waystone::Spot &spot)
{
    return waystone::landing(to,[&](int x, int y, int z) {
        void *st = stateAt(level,x,y,z);
        return st ? wsids::localState(field<int>(st,8)) : -1;
    },[&](int x, int y, int z) {
        void *st = stateAt(level,x,y,z);
        if (!st || blockIdAt(level,x,y,z) == 213) return false;   // magma burns
        void *block = vslot<void *(*)(void *)>(st,SLOT_STATE_GET_BLOCK)(st);
        return block && vslot<bool (*)(void *, void *)>(block,SLOT_IS_SOLID_RENDER)(block,st);
    },spot);
}

static void wayTravel(void *arg)
{
    int i = (int)(uintptr_t)arg, dim;
    void *player = zm->Server, *level = ways.level;
    if (!player || i < 0 || i >= ways.count || field<void *>(player,0xFC) != level ||
        !vslot<bool (*)(void *)>(player,P_IS_ALIVE)(player)) return;
    auto *t = wayTable(level,&dim);
    if (!t) return;
    const waystone::Stone to = ways.to[i];
    double dx = ways.at.x + 0.5 - field<double>(player,ENTITY_X), dy = ways.at.y - field<double>(player,ENTITY_X+8),
           dz = ways.at.z + 0.5 - field<double>(player,ENTITY_X+16);
    if (dx*dx + dy*dy + dz*dz > 100.0 || ourDataAt(level,ways.at.x,ways.at.y,ways.at.z) != V_WAYSTONE) {
        tell(player,"Stand beside a waystone to travel.");
        return;
    }
    if (vslot<bool (*)(void *)>(player,P_IS_PASSENGER)(player)) {
        tell(player,"Get off your mount first.");
        return;
    }
    if (to.dim != dim) return;
    int loaded = loadAround(level,to.x,to.z,1);
    if (ourDataAt(level,to.x,to.y,to.z) != V_WAYSTONE) {
        // Also repairs the list if a removal was ever missed.
        t->remove(to.dim,to.x,to.y,to.z);
        tell(player,"That waystone is gone. It is off the list now.");
        return;
    }
    waystone::Spot spot;
    if (!wayClear(level,to,spot)) {
        tell(player,"No room to stand at that waystone.");
        return;
    }
    vslot<void (*)(void *, double, double, double)>(player,P_TELEPORT)(player,spot.x+0.5,spot.y,spot.z+0.5);
    LOG("waystone travel %d %d %d -> %d %d %d, %d chunks loaded",ways.at.x,ways.at.y,ways.at.z,spot.x,spot.y,spot.z,loaded);
}

// Rows run on the input thread. Close there, then travel on the next tick.
// The server writes the reply in chat, where it can be read.
static void wayGo(void *arg)
{
    closePanel();
    zm->runOnServerTick(wayTravel,arg);
}
static void wayFar(void *arg)
{
    int i = (int)(uintptr_t)arg;
    if (zm->Server && i >= 0 && i < ways.count) {
        char text[96];
        sceClibSnprintf(text,sizeof text,"That waystone is in another dimension: %s.",waystone::dimension(ways.to[i].dim));
        tell(zm->Server,text);
    }
}
static void wayTooFar(void *arg)
{
    closePanel();
    zm->runOnServerTick(wayFar,arg);
}
static void wayTitle(int name)
{
    char text[40];
    wayName(text,sizeof text,name);
    sceClibSnprintf(ways.title,sizeof ways.title,"Waystone   /   %s",text);
}
// The two names next to the present one, each with its picture.
static void wayNeighbours(const waystone::Table &t, int self)
{
    for (int k = 0; k < 2; ++k) {
        waystone::Table next = t;
        next.rename(self,k ? -1 : 1);
        char picture[8], text[32];
        pagePicture(picture,PICTURE_PLACES + waystone::word(next.stones[self].name),0,0);
        wayName(text,sizeof text,next.stones[self].name);
        sceClibSnprintf(ways.rename[k],sizeof ways.rename[k],"Rename to\t%s%s",picture,text);
    }
}
static void wayRenameTask(void *arg)
{
    int dim;
    if (!zm->Server || field<void *>(zm->Server,0xFC) != ways.level) return;
    auto *t = wayTable(ways.level,&dim);
    int self = t ? t->find(dim,ways.at.x,ways.at.y,ways.at.z) : -1;
    if (self < 0) return;
    t->rename(self,(int)(intptr_t)arg);
    wayTitle(t->stones[self].name);
    wayNeighbours(*t,self);
}
static void wayRename(void *arg) { zm->runOnServerTick(wayRenameTask,arg); }

static void wayOpen(void *level, const BlockPos &pos, void *player)
{
    int dim;
    auto *t = wayTable(level,&dim);
    if (!t || !zm->getService("zerom.panel.v1")) {
        tell(player,"Waystones need all four matching Workshop files.");
        return;
    }
    if (player != zm->Server) {
        tell(player,"Only the host can travel with waystones.");
        return;
    }
    if (ourDataAt(level,pos.x,pos.y,pos.z) != V_WAYSTONE) return;
    wayRaise(level,pos);
    int self = t->add(dim,pos.x,pos.y,pos.z);   // relists a stone an older build forgot
    if (self < 0) {
        char text[96];
        sceClibSnprintf(text,sizeof text,"This world has %d waystones already. Break one, then use this one again.",
                        (int)waystone::LIMIT);
        tell(player,text);
        return;
    }
    ways.level = level;
    ways.at = pos;
    ways.count = waystone::listFrom(*t,self,ways.to);
    wayTitle(t->stones[self].name);
    wayNeighbours(*t,self);
    int n = 0;
    for (; n < ways.count; ++n) {
        const waystone::Stone &s = ways.to[n];
        char name[32];
        wayName(name,sizeof name,s.name);
        bool here = s.dim == dim;
        // The panel puts the text after a tab on the right.
        // A third part tells the loader's radar how far east and south it is.
        char picture[8];
        pagePicture(picture,PICTURE_PLACES + waystone::word(s.name),0,0);
        if (here) sceClibSnprintf(ways.names[n],sizeof ways.names[n],"%s%s\t%d m  %s\t%d %d",picture,name,
                                  waystone::distance(s.x-pos.x,s.z-pos.z),waystone::heading(s.x-pos.x,s.z-pos.z),s.x-pos.x,s.z-pos.z);
        else sceClibSnprintf(ways.names[n],sizeof ways.names[n],"%s%s\t%s",picture,name,waystone::dimension(s.dim));
        ways.rows[n] = {ways.names[n],here ? wayGo : wayTooFar,(void *)(uintptr_t)n,false,false};
    }
    ways.rows[n++] = {ways.rename[0],wayRename,(void *)(intptr_t)1,false,false};
    ways.rows[n++] = {ways.rename[1],wayRename,(void *)(intptr_t)-1,false,false};
    if (!ways.count) ways.rows[n++] = {(char *)"Place one more to travel.",nullptr,nullptr,false,false};
    ways.page = {ways.title,ways.rows,n,0};
    zm->runOnMainThread(showWayPage,nullptr);
}
