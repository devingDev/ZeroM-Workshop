// ---- Builder's Wand (1017) and Stone Wand (1018) ----
// Copies the block you use it on across the face you look at. Blocks come out of
// the bag first, then out of the linked storage network. The link is the same tag
// the Wireless Grid uses, so range and dimension don't matter. The rules are in
// builder_wand.h. Everything here runs on the server thread.
#include "builder_wand.h"
#include "coke_oven.h"

static const int WAND_ID = 1017, STONE_WAND_ID = 1018;
static const int ITEM_USE_ON = 5, SLOT_SOUND_TYPE = 141;           // Item and Block vtables
static const int P_IS_SNEAKING = 127, P_IS_CREATIVE = 226, P_MAY_USE_AT = 431;
static const int LEVEL_PLAY_SOUND = 55;                            // (except*, const BlockPos&, SoundEvent*, volume, pitch, range, source)
static const uint32_t FN_LEVEL_MAY_PLACE = 0x81277406;             // (Level*, Block*, const BlockPos&, bool ignoreEntities, Direction*, shared_ptr<Entity>*)
static const uint32_t FN_PLACE_SOUND = 0x813F4606, FN_SOUND_VOLUME = 0x813F4600, FN_SOUND_PITCH = 0x813F45FA;   // (SoundType*)
static void **wandVtable[2];
static wand::Record wandLast;
static struct { void *player, *level; uint32_t world; bool stone, formedOven; } wandOwner;
static bool isWand(void *ii)
{
    void *item = field<void *>(ii,II_ITEM);
    return item && (item == wandItem || item == stoneWandItem);
}
static bool isStoneWand(void *ii) { return field<void *>(ii,II_ITEM) == stoneWandItem; }
static wand::Press wandPress;
static struct { void *item; int aux, x, y, z, dim, count; uint32_t tick; bool fresh; } wandStock;

struct WandKind {
    void *item;
    int code, aux;
    bool whole;
};
// Blocks that cost exactly one of their own item. The silk touch item answers
// that: a double slab, a lit lamp or an infested stone gives something else.
static bool wandCopies(void *state, WandKind &kind)
{
    kind = {nullptr,state ? wsids::localState(field<int>(state,8)) : 0,0,false};
    const int id = kind.code >> 4;
    if (id <= 0 || id == PIPE_ID || id == 212) return false;   // 212 melts away
    void *block = vslot<void *(*)(void *)>(state,SLOT_STATE_GET_BLOCK)(state);
    if (!block) return false;
    // A Studio family can mix plain cubes, custom shapes and containers.
    // Ask for this exact variant, including its assigned inventory item.
    auto names = workshop_keys::directory(zm);
    ZeroMPackEntry e{};
    if (names && names->fromState && names->fromState(wsids::gameState(kind.code),&e) &&
        !(e.flags & (ZEROM_PACK_FIXED | ZEROM_PACK_NATIVE))) {
        if (e.missing || !(e.flags & ZEROM_PACK_CUBE) || !names->blockFor) return false;
        kind.item = itemById(wsids::localItem(e.item));
        if (!kind.item || names->blockFor(e.item,kind.item) != block) return false;
        kind.aux = e.variant;
        kind.whole = true;
        return true;
    }
    if (field<uint8_t>(block,BLOCK_IS_ENTITY)) return false;
    const char *name = rttiName(block);
    kind.whole = vslot<bool (*)(void *, void *)>(block,SLOT_IS_SOLID_RENDER)(block,state);
    if (kind.whole) {
        if (nameHas(name,"Full")) return false;                 // double slabs
    } else if (nameHas(name,"GlassBlock") || nameHas(name,"IceBlock") || nameHas(name,"SlimeBlock")) {
        kind.whole = true;
    } else if (!nameHas(name,"StairBlock") && !nameHas(name,"FenceBlock") && !nameHas(name,"PaneBlock") &&
               !nameHas(name,"WallBlock") && !(nameHas(name,"SlabBlock") && !nameHas(name,"Full"))) {
        return false;
    }
    SharedPtr one = {};
    vslot<void (*)(SharedPtr *, void *, void *)>(block,SLOT_SILK_ITEM)(&one,block,state);
    if (!isEmptyStack(one) && !field<void *>(one.ptr,II_TAG) && field<int>(one.ptr,II_COUNT) == 1) {
        void *item = field<void *>(one.ptr,II_ITEM);
        if (itemIdOf(item) == (id < 256 ? id : id + 0x300)) {
            kind.item = item;
            kind.aux = auxOfStack(one.ptr);
        }
    }
    release(one);
    // A shell's silk drop is its loose building block. Never copy a
    // working oven face, reactor window or smeltery into empty space.
    return kind.item && (id != ZM_BLOCK_ORES || kind.aux == (kind.code & 15));
}

struct WandWorld {
    void *level, *source, *block, *dir;
    int code(wand::Pos p)
    {
        if (p.y < 0 || p.y > 255 || !source || !hasChunk(source,p.x >> 4,p.z >> 4)) return -1;
        void *st = stateAt(level,p.x,p.y,p.z);
        return st ? wsids::localState(field<int>(st,8)) : -1;
    }
    bool allowed(wand::Pos p)
    {
        BlockPos at = makePos(p.x,p.y,p.z);
        SharedPtr nobody = {};
        return gameFn<bool (*)(void *, void *, const BlockPos *, bool, void *, SharedPtr *)>(FN_LEVEL_MAY_PLACE)
            (level,block,&at,false,dir,&nobody);
    }
    void set(wand::Pos p, int code) { place(level,p.x,p.y,p.z,stateById(code >> 4,code & 15)); }
};

// Select the linked network. Without `load` a far one stays untouched.
static void *wandNetwork(void *ii, bool load)
{
    int x, y, z, dim;
    if (!wirelessRead(ii,x,y,z,dim)) return nullptr;
    void *net = levelOfDim(dim);
    if (!net) return nullptr;
    if (load) loadAround(net,x,z);
    else if (!hasChunk(chunkSource(net),x >> 4,z >> 4)) return nullptr;
    if (ourDataAt(net,x,y,z) != V_CONTROLLER) return nullptr;
    craftQuote.keys = 0;
    storageWalk(net,x,y,z);
    return snet.controllers > 0 ? net : nullptr;
}

struct WandSupply {
    void *player, *wandStack;
    WandKind kind;
    bool linked;

    void *inventory() { return field<void *>(player,0x60C); }
    // The 36 slots of the bag and hotbar. Tagged stacks are never spent.
    int slots(int *first)
    {
        void *inv = inventory();
        int n = 0;
        for (int i = 0; inv && i < 36; ++i) {
            SharedPtr it = {};
            vslot<void (*)(SharedPtr *, void *, unsigned)>(inv,C_GET_ITEM)(&it,inv,(unsigned)i);
            if (!isEmptyStack(it) && field<void *>(it.ptr,II_ITEM) == kind.item && !field<void *>(it.ptr,II_TAG) &&
                auxOfStack(it.ptr) == kind.aux) {
                if (!n && first) *first = i;
                n += field<int>(it.ptr,II_COUNT);
            }
            release(it);
        }
        return n;
    }
    int carried() { return slots(nullptr); }
    bool spend()
    {
        int at = 0;
        if (!slots(&at)) return false;
        SharedPtr one = {};
        vslot<void (*)(SharedPtr *, void *, unsigned, int)>(inventory(),C_REMOVE_ITEM)(&one,inventory(),(unsigned)at,1);
        const bool ok = !isEmptyStack(one);
        release(one);
        return ok;
    }
    int fetch(int n)
    {
        void *net = wandNetwork(wandStack,true);
        linked = net != nullptr;
        return net ? storageExtract(net,kind.item,kind.aux,n) : 0;
    }
    int store(int n)
    {
        void *net = wandNetwork(wandStack,true);
        alignas(8) unsigned char raw[0x48] = {};   // storage only reads it
        gameFn<void *(*)(void *, void *, int, int)>(FN_ITEMINSTANCE_CTOR)(raw,kind.item,1,kind.aux);
        return net ? storageInsert(net,raw,n) : 0;
    }
    void give(int n)
    {
        int most = vslot<int (*)(void *)>(kind.item,ITEM_GET_MAX_STACK)(kind.item);
        if (most < 1 || most > 64) most = 64;
        while (n > 0) {
            const int part = n < most ? n : most;
            alignas(8) unsigned char raw[0x48] = {};
            gameFn<void *(*)(void *, void *, int, int)>(FN_ITEMINSTANCE_CTOR)(raw,kind.item,part,kind.aux);
            SharedPtr it = {};
            gameFn<void (*)(SharedPtr *, void *)>(FN_ITEMINSTANCE_COPY)(&it,raw);
            if (it.ptr) gameFn<void (*)(void *, void *, SharedPtr *)>(FN_INVENTORY_RETURN)(inventory(),field<void *>(player,0xFC),&it);
            release(it);
            n -= part;
        }
    }
};

static void wandSound(void *level, void *block, const BlockPos &at)
{
    void *type = vslot<void *(*)(void *)>(block,SLOT_SOUND_TYPE)(block);
    if (!type) return;
    void *sound = gameFn<void *(*)(void *)>(FN_PLACE_SOUND)(type);
    const float volume = gameFn<float (*)(void *)>(FN_SOUND_VOLUME)(type), pitch = gameFn<float (*)(void *)>(FN_SOUND_PITCH)(type);
    SharedPtr nobody = {};
    if (sound)
        vslot<void (*)(void *, SharedPtr *, const BlockPos *, void *, float, float, float, int)>(level,LEVEL_PLAY_SOUND)
            (level,&nobody,&at,sound,(volume + 1.0f) * 0.5f,pitch * 0.8f,16.0f,4);
}

static bool wandPressed(void *level)
{
    uint32_t now = 0;
    networkTime(level,now);
    auto triggers = reinterpret_cast<uint32_t (*)()>(zm->getService ? zm->getService("zerom.triggers.v1") : nullptr);
    return wandPress.fresh(triggers ? triggers() : 0,now);
}

static int wandFace(void *dir)
{
    for (int f = 0; f < 6; ++f)
        if (direction(f) == dir) return f;
    return -1;
}

static void wandBuild(void *level, void *player, SharedPtr &held, const BlockPos &pos, void *dir)
{
    WandKind kind;
    void *state = stateAt(level,pos.x,pos.y,pos.z);
    const int face = wandFace(dir);
    if (face < 0 || !vslot<bool (*)(void *, const BlockPos *, void *, SharedPtr *)>(player,P_MAY_USE_AT)(player,&pos,dir,&held))
        return;
    if (!wandCopies(state,kind)) {
        tell(player,"The wand can't copy this block.");
        return;
    }
    void *block = vslot<void *(*)(void *)>(state,SLOT_STATE_GET_BLOCK)(state);
    WandWorld world = {level,chunkSource(level),block,dir};
    WandSupply supply = {player,held.ptr,kind,true};
    wand::Plan plan;
    const bool stone = isStoneWand(held.ptr);
    wand::survey(world,{pos.x,pos.y,pos.z},face,kind.whole,plan,stone);
    if (!plan.count) return;
    checkWorld();
    const bool free = vslot<bool (*)(void *)>(player,P_IS_CREATIVE)(player);
    const int n = wand::build(world,supply,plan,kind.code,free,wandLast,!stone);
    wandStock.fresh = false;
    if (n) {
        wandOwner = {player,level,observedWorld,stone,false};
        wandSound(level,block,pos);
        if (kind.code == coke::BRICK && zm->getService) {
            // Formation changes the paid blocks' data. The normal undo
            // skips changed cells, so it can never refund a formed shell.
            auto finish = reinterpret_cast<coke::FinishBrick>(zm->getService(COKE_PLACEMENT_SERVICE));
            for (int i = n - 1; finish && i >= 0; --i) {
                const auto p = wandLast.at[i];
                if (world.code(p) == coke::BRICK && finish(level,player,p.x,p.y,p.z)) wandOwner.formedOven = true;
            }
        }
    } else if (!free && wand::open(world,plan) && !supply.carried()) {
        int x, y, z, dim;
        tell(player,stone ? "Carry matching blocks in your bag to build with the Stone Wand." :
             supply.linked ? "None left in your bag or storage." :
             wirelessRead(held.ptr,x,y,z,dim) ? "None in your bag, and the linked Storage Controller is gone." :
             "None in your bag. Use the wand on a Storage Controller to build from storage.");
    }
    LOG("wand: %d of %d, block %d:%d, %d from storage",n,plan.count,kind.code >> 4,kind.code & 15,n ? wandLast.stored : 0);
}

static void wandUndo(void *level, void *player, SharedPtr &held)
{
    checkWorld();
    if (!wandLast.count || wandOwner.player != player || wandOwner.level != level || wandOwner.world != observedWorld || wandOwner.stone != isStoneWand(held.ptr)) {
        tell(player,"Nothing to undo here.");
        return;
    }
    WandKind kind;
    void *state = stateById(wandLast.code >> 4,wandLast.code & 15);
    if (!wandCopies(state,kind)) return;
    WandWorld world = {level,chunkSource(level),nullptr,nullptr};
    WandSupply supply = {player,held.ptr,kind,true};
    const int all = wandLast.count, n = wand::undo(world,supply,wandLast);
    wandStock.fresh = false;
    char text[64];
    if (!n) tell(player,wandOwner.formedOven ? "The oven is complete. Mine a brick to take it apart." :
                        "Nothing to undo. The blocks changed or are out of reach.");
    else if (n == 1 && all == 1) tell(player,"Took back 1 block.");
    else {
        sceClibSnprintf(text,sizeof text,n == all ? "Took back %d blocks." : "Took back %d of %d blocks.",n,all);
        tell(player,text);
    }
    LOG("wand: undo %d of %d",n,all);
}

// Item::useOn(this, shared_ptr<Player>*, Level*, const BlockPos&, hand, Direction*, float x3, bool testOnly) -> 0 done
static int wandUseOn(void *, void **player, void *level, const BlockPos *pos, int hand, void *dir, float, float, float, bool testOnly)
{
    if (testOnly || !level || !player || !*player || !pos || field<bool>(level,LEVEL_IS_CLIENT)) return 0;
    if (!wandPressed(level)) return 0;
    SharedPtr held = {};
    vslot<void (*)(SharedPtr *, void *, int)>(*player,P_GET_ITEM_IN_HAND)(&held,*player,hand);
    if (!isEmptyStack(held) && isWand(held.ptr))
        wandBuild(level,*player,held,*pos,dir);
    release(held);
    return 0;
}
static void wandUse(int *out, void *self, void *level, void **player, int hand)
{
    reinterpret_cast<void (*)(int *, void *, void *, void **, int)>(itemVtable()[ITEM_USE])(out,self,level,player,hand);
    out[0] = 0;
    if (!level || field<bool>(level,LEVEL_IS_CLIENT) || !player || !*player || !wandPressed(level)) return;
    SharedPtr held = {};
    vslot<void (*)(SharedPtr *, void *, int)>(*player,P_GET_ITEM_IN_HAND)(&held,*player,hand);
    if (!isEmptyStack(held) && isWand(held.ptr)) {
        if (vslot<bool (*)(void *)>(*player,P_IS_SNEAKING)(*player)) wandUndo(level,*player,held);
        else tell(*player,"Tap L on a block to copy it. Sneak and tap L at the sky to undo.");
    }
    release(held);
}
static void wandHover(void *self, void **iiRef, void *player, void *lines, bool advanced)
{
    reinterpret_cast<void (*)(void *, void **, void *, void *, bool)>(itemVtable()[ITEM_APPEND_HOVER])(self,iiRef,player,lines,advanced);
    int x, y, z, dim;
    char line[96];
    if (self == stoneWandItem)
        sceClibSnprintf(line,sizeof line,"3 cobblestone + 2 sticks. Copies up to 9 blocks.");
    else if (iiRef && iiRef[0] && wirelessRead(iiRef[0],x,y,z,dim))
        sceClibSnprintf(line,sizeof line,"Linked: Storage Controller at %d %d %d (%s)",x,y,z,waystone::dimension(dim));
    else
        sceClibSnprintf(line,sizeof line,"Not linked: use it on a Storage Controller");
    if (lines) addTooltipLine(lines,line);
}

// The line under the block name, twice a second while the wand is in the hand.
// Looking never loads chunks. Nothing changes in a network that is not loaded,
// so its last count stays right until it is loaded again.
enum { STOCK_NONE = -1, STOCK_UNKNOWN = -2 };
static int wandStored(void *ii, const WandKind &kind)
{
    int x, y, z, dim;
    if (!wirelessRead(ii,x,y,z,dim)) return STOCK_NONE;
    uint32_t now = 0;
    void *net = levelOfDim(dim);
    if (net) networkTime(net,now);
    auto &s = wandStock;
    const bool same = s.item == kind.item && s.aux == kind.aux && s.x == x && s.y == y && s.z == z && s.dim == dim;
    if (same && s.fresh && now - s.tick < 60) return s.count;
    const bool far = !net || !hasChunk(chunkSource(net),x >> 4,z >> 4);
    s = {kind.item,kind.aux,x,y,z,dim,!far ? (int)STOCK_NONE : same ? s.count : (int)STOCK_UNKNOWN,now,true};
    if (far) return s.count;
    if (void *open = wandNetwork(ii,false)) {
        PipeCraftItem want = {itemIdOf(kind.item),kind.aux,0};
        Totals t;
        int kinds = 0;
        storageTotals(open,t,kinds,&want,1);
        craftQuote.keys = 0;
        TypeCount *found = stockKind(kind.item,kind.aux);
        s.count = found ? found->count : 0;
    }
    return s.count;
}
static int wandStatus(void *player, int x, int y, int z, int face, char *out, int size)
{
    if ((!wandItem && !stoneWandItem) || !player || !out || size < BLOCK_STATUS_SIZE) return STATUS_NONE;
    SharedPtr held = {};
    vslot<void (*)(SharedPtr *, void *, int)>(player,P_GET_ITEM_IN_HAND)(&held,player,0);
    WandKind kind;
    void *level = field<void *>(player,0xFC);
    int tone = STATUS_NONE;
    if (!isEmptyStack(held) && isWand(held.ptr) && level && wandCopies(stateAt(level,x,y,z),kind)) {
        void *block = vslot<void *(*)(void *)>(stateAt(level,x,y,z),SLOT_STATE_GET_BLOCK)(stateAt(level,x,y,z));
        WandWorld world = {level,chunkSource(level),block,face < 0 || face > 5 ? nullptr : direction(face)};
        WandSupply supply = {player,held.ptr,kind,true};
        wand::Plan plan;
        const bool stone = isStoneWand(held.ptr);
        wand::survey(world,{x,y,z},face,kind.whole,plan,stone);
        const int room = wand::open(world,plan);
        const int stored = stone ? int(STOCK_NONE) : wandStored(held.ptr,kind);
        const int have = supply.carried() + (stored > 0 ? stored : 0);
        tone = STATUS_GOOD;
        if (!room) {
            sceClibSnprintf(out,size,"No room on this side");
            tone = STATUS_WAIT;
        } else if (vslot<bool (*)(void *)>(player,P_IS_CREATIVE)(player)) {
            sceClibSnprintf(out,size,"Place %d",room);
        } else if (stored == STOCK_UNKNOWN && have < room) {
            sceClibSnprintf(out,size,"Place %d from storage",room);
        } else if (!have) {
            sceClibSnprintf(out,size,stored == STOCK_NONE ? "Place %d, none in bag" : "Place %d, none left",room);
            tone = STATUS_WAIT;
        } else {
            sceClibSnprintf(out,size,"Place %d, have %d",have < room ? have : room,have);
        }
    }
    release(held);
    return tone;
}

static void registerWand(bool stone)
{
    const int id = stone ? STONE_WAND_ID : WAND_ID;
    const uint32_t name = stone ? STR_STONE_WAND : STR_WAND;
    const char16_t *icon = stone ? u"zerom_wand_stone" : u"zerom_wand";
    void *it = itemById(id);
    if (it && field<uint32_t>(it,ITEM_DESC_ID) != name) {
        LOG("wand item id %d is taken by another mod",id);
        return;
    }
    if (!it) {
        it = newItem();
        if (!it) return;
        field<int>(it,ITEM_MAX_STACK) = 1;
        setIconName(it,icon);
        field<uint32_t>(it,ITEM_DESC_ID) = name;
        field<uint32_t>(it,ITEM_USE_DESC_ID) = stone ? STR_STONE_WAND_DESC : STR_WAND_DESC;
        if (!registerItem(id,icon,it)) LOG("wand %d: registerItem failed",id);
        it = itemById(id);
        if (!it || field<uint32_t>(it,ITEM_DESC_ID) != name) return;
    }
    void **vt = *static_cast<void ***>(it);
    if (vt == itemVtable()) {
        vt = copyVtable(itemVtable(),ITEM_VTABLE_SLOTS);
        if (!vt) return;
        *static_cast<void ***>(it) = vt;
    }
    if (stone) stoneWandItem = it;
    else wandItem = it;
    wandVtable[stone] = vt;
    vt[ITEM_USE_ON] = reinterpret_cast<void *>(wandUseOn);
    vt[ITEM_TEST_USE] = reinterpret_cast<void *>(wirelessTestUse);
    vt[ITEM_USE] = reinterpret_cast<void *>(wandUse);
    vt[ITEM_APPEND_HOVER] = reinterpret_cast<void *>(wandHover);
}
static void createWand()
{
    registerWand(false);
    registerWand(true);
}
static void wandUninstall()
{
    const int slots[] = {ITEM_USE_ON,ITEM_TEST_USE,ITEM_USE,ITEM_APPEND_HOVER};
    for (auto *vt : wandVtable)
        if (vt) for (int s : slots) vt[s] = itemVtable()[s];
}
