// Gravestone (block 283 data 7), rules in grave.h. EU 1.84: Inventory::dropAll 0x8121DAB6 is only called by
// Player::die and ServerPlayer::die, after the Keep Inventory rule said no. The items leave the bag there.
// The stone is placed on the player's next tick, or the explosion that killed them would take it along.
namespace grave {
static constexpr uint32_t DROP_ALL = 0x8121DAB6;
static constexpr int INV_PLAYER = 0x84, ENTITY_DIM = 0x248, ENTITY_X = 0x118;
static void *dropRef;
struct Wake { void *player; SharedPtr bag; int dim; Pos died; };
struct Walk { void *player; int dim; Pos at; };
static Wake wakes[4];
static Walk walks[8];
static struct { void *level; Pos at; int64_t tick; } blown;

static Pos feet(void *player)
{
    const double *p = &field<double>(player,ENTITY_X);
    return {ifloor(p[0]),ifloor(p[1] + 0.2),ifloor(p[2])};
}
static bool filled(void *c, int i) { return readSlot(c,i).item != nullptr; }
static void moveStack(void *from, int i, void *to, int k)
{
    SharedPtr stack = {};
    vslot<void (*)(SharedPtr *, void *, unsigned)>(from,C_REMOVE_NO_UPDATE)(&stack,from,(unsigned)i);
    if (!isEmptyStack(stack)) vslot<void (*)(void *, unsigned, SharedPtr *)>(to,C_SET_ITEM)(to,(unsigned)k,&stack);
    release(stack);
}

static void dropAll(void *inv)
{
    void *player = inv ? field<void *>(inv,INV_PLAYER) : nullptr;
    void *level = player ? field<void *>(player,0xFC) : nullptr;
    if (level && !isClient(level) && persistence::ready && workshop) {
        const int size = vslot<int (*)(void *)>(inv,C_GET_SIZE)(inv);
        int stacks = 0;
        for (int i = 0; i < size && i < SLOTS; ++i) stacks += filled(inv,i);
        Wake *w = nullptr;
        for (auto &c : wakes) if (!c.player) { w = &c; break; }
        void *ctrl = nullptr, *bag = stacks && w ? newExtra(&ctrl) : nullptr;
        if (bag) {
            for (int i = 0; i < size && i < SLOTS; ++i) if (filled(inv,i)) moveStack(inv,i,bag,i);
            *w = {player,{bag,ctrl,{0,0}},field<int>(player,ENTITY_DIM),feet(player)};
            LOG("gravestone: %d stacks",stacks);
        }
    }
    ZEROM_NEXT(dropAll,dropRef,inv);
}

// A gravestone outlives explosions. The blast removes it, and it stands again on the next tick.
static void blast(void *level, const BlockPos *pos)
{
    blown = {level,{pos->x,pos->y,pos->z},gameTime(level)};
}
static bool survives(void *level, const BlockPos *pos, Upgrades *u)
{
    if (blown.level != level || blown.at.x != pos->x || blown.at.y != pos->y || blown.at.z != pos->z ||
        blown.tick != gameTime(level) || !u->extra || !zm->Server) return false;
    blown = {};
    for (auto &w : wakes) if (!w.player) {
        field<void *>(u->extra,SIMPLECONTAINER_SIZE) = nullptr;
        w = {zm->Server,{u->extra,u->extraCtrl,{0,0}},dimOf(level),{pos->x,pos->y,pos->z}};
        u->extra = u->extraCtrl = nullptr;
        LOG("gravestone: outlived an explosion");
        return true;
    }
    return false;
}

static bool raise(void *player, void *level, Wake &w, Pos p)
{
    BlockPos at = makePos(p.x,p.y,p.z);
    gameFn<void (*)(void *, const BlockPos *, void *)>(FN_SET_BLOCK_AND_UPDATE)(level,&at,stateById(ZM_BLOCK_WORKSHOP,V_GRAVE));
    SharedPtr be = blockEntityAt(level,&at);
    Upgrades *u = be.ptr ? bindMachine(be.ptr,level,M_GRAVE) : nullptr;
    const bool ok = u && !u->extra;
    if (ok) {
        u->extra = w.bag.ptr;       // the record owns the container from here
        u->extraCtrl = w.bag.ctrl;
        w.bag = {};
        field<void *>(u->extra,SIMPLECONTAINER_SIZE) = be.ptr;
        void *c = containerOf(be.ptr);
        vslot<void (*)(void *)>(c,C_SET_CHANGED)(c);
        char line[96];
        sceClibSnprintf(line,sizeof line,"Your items are in a gravestone at %d %d %d.",p.x,p.y,p.z);
        tell(player,line);
        LOG("gravestone at %d %d %d",p.x,p.y,p.z);
    }
    release(be);
    return ok;
}
static void settle(void *player, Wake &w)
{
    void *level = levelOfDim(w.dim);
    if (!level) return;     // try again on the next tick
    auto id = [&](Pos p) { return p.y < 0 || p.y > 255 ? -1 : blockIdAt(level,p.x,p.y,p.z); };
    const Pos *stood = nullptr;
    for (auto &s : walks) if (s.player == player && s.dim == w.dim) stood = &s.at;
    Pos p = {};
    if (!spot(origin(w.died,stood,id),id,p) || !raise(player,level,w,p)) {
        // No room anywhere near: the items fall out where the player died, as without the mod.
        gameFn<void (*)(void *, SharedPtr *, double, double, double)>(FN_DROP_CONTENTS)(level,&w.bag,w.died.x,w.died.y,w.died.z);
        for (int i = 0; i < SLOTS; ++i) if (filled(w.bag.ptr,i)) takeFromSlot(w.bag.ptr,i,64);
        LOG("gravestone: no room, items dropped");
    }
    release(w.bag);
    w = {};
}

static void tick(void *player, bool alive)      // server thread, every tick of every player
{
    for (auto &w : wakes) if (w.player == player) settle(player,w);
    void *level = field<void *>(player,0xFC);
    if (!alive || !level || gameTime(level) % 5) return;
    const Pos p = feet(player);
    if (p.y < 1 || p.y > 254) return;
    const int here = blockIdAt(level,p.x,p.y,p.z), below = blockIdAt(level,p.x,p.y-1,p.z);
    if (lava(here) || soft(below)) return;
    Walk *w = nullptr;
    for (auto &s : walks) if (s.player == player) w = &s;
    if (!w) for (auto &s : walks) if (!s.player) { w = &s; break; }
    if (w) *w = {player,field<int>(player,ENTITY_DIM),p};
}
static void forget(void *player)
{
    for (auto &w : wakes) if (w.player == player) {     // a dead player still ticks, so this never holds items
        LOG("gravestone: player left before it was placed");
        release(w.bag);
        w = {};
    }
    for (auto &s : walks) if (s.player == player) s = {};
}

static void use(void *level, const BlockPos *pos, void *player)
{
    SharedPtr be = blockEntityAt(level,pos);
    Upgrades *u = be.ptr ? bindMachine(be.ptr,level,M_GRAVE) : nullptr;
    void *inv = field<void *>(player,flight::INVENTORY), *bag = u ? u->extra : nullptr;
    int left = 0;
    if (bag && inv)
        left = giveBack(vslot<int (*)(void *)>(inv,C_GET_SIZE)(inv),[&](int i) { return filled(bag,i); },
                        [&](int i) { return filled(inv,i); },[&](int i, int k) { moveStack(bag,i,inv,k); });
    if (bag) vslot<void (*)(void *)>(bag,C_SET_CHANGED)(bag);
    release(be);
    if (left) {
        char line[96];
        sceClibSnprintf(line,sizeof line,"%d more in the gravestone. Make room and use it again.",left);
        tell(player,line);
    } else {
        mineBlock(level,pos->x,pos->y,pos->z,ZM_BLOCK_WORKSHOP << 4 | V_GRAVE);
        tell(player,"You have your items back.");
    }
}
static void install(ZeroMData *z)
{
    dropRef = z->hookGameFunction(DROP_ALL,reinterpret_cast<const void *>(dropAll));
    if (!dropRef) LOG("gravestones unavailable");
}
} // namespace grave

namespace flight {
static void graveTick(void *player, bool alive) { grave::tick(player,alive); }
static void graveForget(void *player) { grave::forget(player); }
}
