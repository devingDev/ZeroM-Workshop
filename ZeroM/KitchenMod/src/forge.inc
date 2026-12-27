// Tinkers' tools and the Tool Forge (rules in metals.h). The tools are the game's own pickaxe, sword, axe and shovel classes on private
// copies of their tables, so enchanting, anvils and attack work as usual. The handle is a tag "zt" on the stack. EU 1.84.
namespace forge {
using namespace zitems;
using crops::Pos; using crops::Shared; using crops::method; using crops::keyOf; using crops::releaseStack; using crops::roll;
using namespace stations;
static const uint32_t PICK_CTOR = 0x81360096, SWORD_CTOR = 0x8144BD08, AXE_CTOR = 0x810134C4, SHOVEL_CTOR = 0x813C5168, DESTROY_BLOCK = 0x8185A1AE, ATTACK = 0x818574B8 /* ServerPlayer::attack */, CAN_DESTROY = 0x813353B8;
static const uint32_t TAG_GET = 0x81102C98, TAG_PUT = 0x81102E58, COMPOUND_CTOR = 0x81102BE0, INTS_CTOR = 0x81251830, NEW_ARRAY = 0x81B06B94, SET_TAG = 0x81212F32;
static const uint32_t HTML_CTOR = 0x8120C024, HTML_PUSH = 0x819B7024, FURNACE = 0x81DA5900, FURNACE_RESULT = 0x811F9E56, POP_XP = 0x810606EA;
static const uint32_t DIG_SPEED = 0x81334E28 /* Player::getDestroySpeed(const BlockState *) */, AQUA_AFFINITY = 0x81167F74, WATER = 0x81DA60B4;
static const uint32_t BURN = 0x8116F98A, HEAL = 0x812809CA, ADD_EFFECT = 0x8127FA8C, KNOCK = 0x81283538;
static const int MODE_LEVEL = 0xC, MODE_PLAYER = 0x10, BLOCK_HARDNESS = 0x40, PLAYER_PITCH = 0x14C, SELECTED = 329, LEVEL_BLOCK_ENTITY = 2, GET_HEALTH = 0x494 / 4, UNDER_LIQUID = 59, GET_EFFECT = 282, GIVE_EFFECT = 283;
enum { USE_ON_SLOT = 5, SPEED_SLOT = 6, SUITS_SLOT = 15, HURT_SLOT = 12, MINE_SLOT = 13, TICK_SLOT = 25, HOVER_SLOT = 31, SLOWNESS = 2, USE_PASS = 1 };

static void **tables[4], *baseUseOn[4], *baseHurt[4], *baseMine[4], *baseSpeed[4], *baseHover, *destroyRef, *dropRef, *attackRef, *speedRef;
static bool ready;
static int familyOf(int kind) { return kind == tinker::SWORD ? 1 : kind == tinker::AXE ? 2 : kind == tinker::SHOVEL ? 3 : 0; }        // the game's class
static int familyOf(void *item) { return item ? familyOf(tinker::kindOf(itemIdOf(item))) : 0; }

static int idOf(void *stack) { return stack && field<int>(stack,STACK_COUNT) > 0 ? itemIdOf(field<void *>(stack,STACK_ITEM)) : 0; }
static bool toolOf(void *stack, tinker::Tool &out)
{
    const int id = idOf(stack);
    if (!tinker::isTool(id)) return false;
    out = {(signed char)tinker::metalOf(id),tinker::WOOD,(signed char)tinker::kindOf(id)};
    if (void *tag = field<void *>(stack,STACK_TAG)) {
        GameString key(u"zt");
        void *ints = gameFn<void *(*)(void *, GameWString *)>(TAG_GET)(tag,&key.s);
        const int *data = ints && field<unsigned>(ints,8) == 1 ? field<int *>(ints,4) : nullptr;
        if (data && *data >= 0 && *data < tinker::METAL_COUNT) out.handle = (signed char)*data;
    }
    return true;
}
static bool setHandle(void *stack, int metal)
{
    if (metal == tinker::WOOD) return true;
    int *data = static_cast<int *>(gameFn<void *(*)(size_t)>(NEW_ARRAY,false)(sizeof(int)));
    void *ints = data ? gameNew(0xC) : nullptr, *tag = ints ? gameNew(0x30) : nullptr;
    if (!tag) return false;
    *data = metal;
    gameFn<void *(*)(void *)>(INTS_CTOR)(ints);
    field<int *>(ints,4) = data;
    field<unsigned>(ints,8) = 1;
    gameFn<void *(*)(void *)>(COMPOUND_CTOR)(tag);
    GameString key(u"zt");
    gameFn<void (*)(void *, GameWString *, void *)>(TAG_PUT)(tag,&key.s,ints);
    gameFn<void (*)(void *, void *)>(SET_TAG)(stack,tag);
    return true;
}
static int most(void *stack) { return field<int>(field<void *>(stack,STACK_ITEM),ITEM_MAX_DAMAGE); }
static bool client(void *level) { return !level || field<bool>(level,crops::LEVEL_CLIENT); }
static bool chance(void *level, int percent) { return percent > 0 && roll(field<void *>(level,crops::LEVEL_RANDOM),100) < percent; }
static void heal(void *who) { gameFn<void (*)(void *, float)>(HEAL)(who,1.0f); }

// An effect for a player, without bubbles. A stronger one, or one with enough time left, stays as it is.
static void give(void *who, int number, int ticks, int level, int enough)
{
    void *kind = *static_cast<void **>(gameData(EFFECT_LIST + number * 4)), *has = kind ? method<void *(*)(void *, void *)>(who,GET_EFFECT)(who,kind) : nullptr;
    if (!kind || (has && (field<int>(has,8) > level || (field<int>(has,8) == level && field<int>(has,4) > enough)))) return;
    void *effect = gameNew(0x14);
    if (!effect) return;
    gameFn<void (*)(void *, void *, int, int, int, int)>(EFFECT_CTOR)(effect,kind,ticks,level,true,false);
    Shared nobody = {nullptr,nullptr,{0,0}};
    method<void (*)(void *, void *, Shared *)>(who,GIVE_EFFECT)(who,effect,&nobody);
}
static bool worn(void *stack) { return tinker::wornOut(field<int>(stack,STACK_AUX),most(stack)); }
static void sayWorn(const tinker::Tool &t, void *level, void *who)
{
    if (!who || who != zm->Server) return;
    char text[96];
    sceClibSnprintf(text,sizeof text,"Your %s %s is worn out. Mend it at a Tool Forge.",tinker::METALS[int(t.head)].name,tinker::kindName(t.kind));
    tell(who,text);
    soundAt(level,feet(who),SOUND_BREAK,0.8f,0.9f);
}
// The last use. The game would destroy the tool one step later, so that step never comes.
static bool wearsOut(void *stack, const tinker::Tool &t, bool hit, void *level, void *who)
{
    if (!tinker::lastUse(t.kind,hit,field<int>(stack,STACK_AUX),most(stack))) return false;
    const bool before = worn(stack);
    field<int>(stack,STACK_AUX) = most(stack);
    if (!before) sayWorn(t,level,who);
    return true;
}

// ---- digging ----
// A worn out tool is no better than a hand, and useless on what it was made for.
static float speed(void *self, void **stack, void *state)
{
    const int id = itemIdOf(self);
    const float fast = reinterpret_cast<float (*)(void *, void **, void *)>(baseSpeed[familyOf(self)])(self,stack,state);
    if (tinker::isTool(id) && stack && *stack && worn(*stack))
        return method<bool (*)(void *, void *)>(self,SUITS_SLOT)(self,state) || (familyOf(self) > 1 && fast > 1.0f) ? 0.0f : 1.0f;
    return fast;
}
// Fierce: hard blocks break faster, and water does not slow it down. Both sides of the game ask here while a block is being dug.
static float digSpeed(void *player, void *state)
{
    float fast = ZEROM_NEXT(digSpeed,speedRef,player,state);
    if (!ready || !player || !state || (player != zm->Server && player != zm->Player)) return fast;
    Shared held = {nullptr,nullptr,{0,0}};
    method<void (*)(Shared *, void *, int)>(player,SELECTED)(&held,player,0);
    tinker::Tool t;
    if (toolOf(held.ptr,t) && t.level(tinker::FIERCE) && !worn(held.ptr)) {
        void *water = *static_cast<void **>(gameData(WATER));
        Shared self = {player,nullptr,{0,0}};
        if (method<bool (*)(void *, void *)>(player,UNDER_LIQUID)(player,water) && !(gameFn<int (*)(Shared *)>(AQUA_AFFINITY)(&self) & 255)) fast *= 5;
        void *b = fast > 1.0f ? method<void *(*)(void *)>(state,STATE_BLOCK)(state) : nullptr;
        if (b) fast *= tinker::forceOf(t,field<float>(b,BLOCK_HARDNESS));
    }
    releaseStack(held);
    return fast;
}
// The game asks the tool right before a block drops. What drops then belongs to that tool, also for vein mining.
static struct Dig { bool on, inside; void *level; Pos at, feet; int block; tinker::Tool tool; } dig;
static void digDone(void *) { dig.on = false; }
static bool nearTo(const Pos &a, const Pos &b) { return a.x - b.x <= 1 && b.x - a.x <= 1 && a.y - b.y <= 1 && b.y - a.y <= 1 && a.z - b.z <= 1 && b.z - a.z <= 1; }

static bool mine(void *self, void **stack, void *level, void *state, const Pos *pos, Shared *who)
{
    tinker::Tool t;
    const bool ours = stack && *stack && !client(level) && who && who->ptr && toolOf(*stack,t);
    if (ours) {
        if (worn(*stack)) return true;
        const bool pending = dig.on;
        dig.on = true; dig.level = level; dig.at = *pos; dig.feet = feet(who->ptr); dig.block = keyOf(state) >> 4; dig.tool = t;
        if (!dig.inside && !pending) zm->runOnServerTick(digDone,nullptr);
        if (t.kind != tinker::SWORD && chance(level,tinker::healOf(t))) heal(who->ptr);
        if (t.kind != tinker::SWORD && tinker::swiftOf(t) && who->ptr == zm->Server) give(who->ptr,dish::HASTE,80,tinker::swiftOf(t) - 1,40);
        if (chance(level,tinker::sparedOf(t,field<int>(*stack,STACK_AUX),most(*stack)))) return true;
        void *b = method<void *(*)(void *)>(state,STATE_BLOCK)(state);
        if (b && field<float>(b,BLOCK_HARDNESS) > 0 && wearsOut(*stack,t,false,level,who->ptr)) return true;      // a torch costs nothing
    }
    return reinterpret_cast<bool (*)(void *, void **, void *, void *, const Pos *, Shared *)>
        (baseMine[familyOf(self)])(self,stack,level,state,pos,who);
}
static bool smelted(Shared *out, Shared *raw)
{
    void *recipes = *static_cast<void **>(gameData(FURNACE));
    void *r = recipes ? gameFn<void *(*)(void *, Shared *)>(FURNACE_RESULT)(recipes,raw) : nullptr;
    if (!r || field<int>(r,STACK_COUNT) <= 0) return false;
    const int id = itemIdOf(field<void *>(r,STACK_ITEM));
    if (id <= 0) return false;
    makeStack(out,id,field<int>(r,STACK_COUNT) * field<int>(raw->ptr,STACK_COUNT),field<int>(r,STACK_AUX));
    return out->ptr != nullptr;
}
static void popResource(void *level, const Pos *pos, Shared *stack)
{
    if (!dig.on || dig.level != level || dig.tool.kind == tinker::SWORD || !stack || !stack->ptr || !(nearTo(*pos,dig.at) || nearTo(*pos,dig.feet))) {
        ZEROM_NEXT(popResource,dropRef,level,pos,stack);
        return;
    }
    const tinker::Tool t = dig.tool;
    const Pos *where = t.level(tinker::MAGNETIC) ? &dig.feet : pos;
    Shared hot = {nullptr,nullptr,{0,0}};
    if (t.level(tinker::SMELTING) && smelted(&hot,stack)) stack = &hot;
    const int id = idOf(stack->ptr);
    if (tinker::flintInstead(t.kind,dig.block,id) && chance(level,tinker::luckOf(t))) {
        releaseStack(hot);
        hot = {nullptr,nullptr,{0,0}};
        makeStack(&hot,tinker::FLINT,1,0);
        if (hot.ptr) stack = &hot;
    } else if (id && tinker::doubles(dig.block,id) && chance(level,tinker::luckOf(t))) {
        Shared more = {nullptr,nullptr,{0,0}};
        makeStack(&more,id,field<int>(stack->ptr,STACK_COUNT),field<int>(stack->ptr,STACK_AUX));
        if (more.ptr) ZEROM_NEXT(popResource,dropRef,level,where,&more);
        releaseStack(more);
    }
    ZEROM_NEXT(popResource,dropRef,level,where,stack);
    releaseStack(hot);
}
// The hammer digs one block as the game does. The other eight follow in the same way, each with its own wear and drops.
static bool follows(void *player, void *level, const Pos &p, float centre, Shared &held)
{
    void *state = p.y < 0 || p.y > 255 ? nullptr : gameFn<void *(*)(void *, const Pos *)>(GET_STATE)(level,&p);
    const int id = state ? keyOf(state) >> 4 : 0;
    if (!id || (id >= 253 && id != ZM_BLOCK_DEBRIS && id != ZM_BLOCK_ORES && id != ZM_BLOCK_BEYOND)) return false;       // no machines, pipes or crops
    void *b = method<void *(*)(void *)>(state,STATE_BLOCK)(state);
    if (!b || !tinker::comesAlong(centre,field<float>(b,BLOCK_HARDNESS))) return false;
    void *item = field<void *>(held.ptr,STACK_ITEM);
    if (method<float (*)(void *, Shared *, void *)>(item,SPEED_SLOT)(item,&held,state) <= 1.0f) return false;
    if (!gameFn<bool (*)(void *, void *)>(CAN_DESTROY)(player,state)) return false;
    Shared entity = {nullptr,nullptr,{0,0}};
    method<void (*)(Shared *, void *, const Pos *)>(level,LEVEL_BLOCK_ENTITY)(&entity,level,&p);
    const bool chest = entity.ptr != nullptr;
    releaseStack(entity);
    return !chest;
}
static bool destroyBlock(void *mode, const Pos *pos)
{
    void *player = mode ? field<void *>(mode,MODE_PLAYER) : nullptr, *level = mode ? field<void *>(mode,MODE_LEVEL) : nullptr;
    if (!ready || dig.inside || !pos || !player || player != zm->Server || client(level)) return ZEROM_NEXT(destroyBlock,destroyRef,mode,pos);
    Shared held = {nullptr,nullptr,{0,0}};
    method<void (*)(Shared *, void *, int)>(player,SELECTED)(&held,player,0);
    tinker::Tool t;
    const Pos p = *pos;
    void *state = gameFn<void *(*)(void *, const Pos *)>(GET_STATE)(level,&p);
    void *b = state && keyOf(state) >> 4 ? method<void *(*)(void *)>(state,STATE_BLOCK)(state) : nullptr;
    void *item = held.ptr ? field<void *>(held.ptr,STACK_ITEM) : nullptr;
    // Holding D-pad Down means vein mining, or just this one block.
    const bool wide = toolOf(held.ptr,t) && t.kind == tinker::HAMMER && b && !(zm->apiVersion >= 7 && zm->getButtons && (zm->getButtons() & SCE_CTRL_DOWN)) &&
                      method<float (*)(void *, Shared *, void *)>(item,SPEED_SLOT)(item,&held,state) > 1.0f;
    const float centre = b ? field<float>(b,BLOCK_HARDNESS) : 0;
    dig.inside = true;
    const bool done = ZEROM_NEXT(destroyBlock,destroyRef,mode,pos);
    if (done && wide) {
        const double *at = &field<double>(player,PLAYER_X);
        const double eye[3] = {at[0],at[1] + 1.62,at[2]};
        double look[3];
        tinker::lookOf(field<float>(player,PLAYER_YAW),field<float>(player,PLAYER_PITCH),look);
        const int block[3] = {p.x,p.y,p.z};
        int out[8][3];
        const int n = tinker::plane(tinker::faceAxis(eye,look,block),block,out);
        for (int i = 0; i < n && idOf(held.ptr) && !worn(held.ptr); ++i) {
            const Pos q = {out[i][0],out[i][1],out[i][2]};
            if (follows(player,level,q,centre,held)) ZEROM_NEXT(destroyBlock,destroyRef,mode,&q);
        }
    }
    dig.inside = dig.on = false;
    releaseStack(held);
    if (done) spillLost(player);
    return done;
}

// ---- L with an axe or a shovel ----
// The game takes the bark off a log or makes a path, for one use. It never takes the last one from us.
static int useOn(void *self, void **player, void *level, const Pos *pos, int hand, void *side, float x, float y, float z, bool test)
{
    typedef int (*UseOn)(void *, void **, void *, const Pos *, int, void *, float, float, float, bool);
    const UseOn base = reinterpret_cast<UseOn>(baseUseOn[familyOf(self)]);
    Shared held = {nullptr,nullptr,{0,0}};
    if (player && *player) method<void (*)(Shared *, void *, int)>(*player,SELECTED)(&held,*player,hand);
    tinker::Tool t;
    int result = USE_PASS;
    if (!toolOf(held.ptr,t) || field<void *>(held.ptr,STACK_ITEM) != self) result = base(self,player,level,pos,hand,side,x,y,z,test);
    else if (!worn(held.ptr)) {
        int &used = field<int>(held.ptr,STACK_AUX);
        const int before = used, full = most(held.ptr), shown = before < full - 2 ? before : full - 2;
        used = shown;
        result = base(self,player,level,pos,hand,side,x,y,z,test);
        const bool paid = used > shown;
        used = paid ? before + 1 : before;
        if (paid && !client(level)) {
            if (chance(level,tinker::sparedOf(t,before,full))) used = before;
            else if (worn(held.ptr)) sayWorn(t,level,*player);
        }
    }
    releaseStack(held);
    return result;
}

// ---- fighting ----
static bool hurt(void *self, void **stack, Shared *target, Shared *who)
{
    tinker::Tool t;
    void *level = target && target->ptr ? field<void *>(target->ptr,PLAYER_LEVEL) : nullptr;
    const bool ours = stack && *stack && !client(level) && toolOf(*stack,t);
    if (ours) {
        if (worn(*stack)) return true;
        void *foe = target->ptr;
        if (who && who->ptr && t.kind == tinker::SWORD && chance(level,tinker::healOf(t))) heal(who->ptr);
        if (const int s = tinker::fireOf(t)) gameFn<void (*)(void *, int)>(BURN)(foe,s);
        if (const int s = tinker::slowOf(t)) {
            void *kind = *static_cast<void **>(gameData(EFFECT_LIST + SLOWNESS * 4)), *effect = kind ? gameNew(0x14) : nullptr;
            if (effect) {
                gameFn<void (*)(void *, void *, int, int, int, int)>(EFFECT_CTOR)(effect,kind,s * 20,1,false,true);
                gameFn<void (*)(void *, void *)>(ADD_EFFECT)(foe,effect);
            }
        }
        const double *a = who && who->ptr ? &field<double>(who->ptr,PLAYER_X) : nullptr, *f = &field<double>(foe,PLAYER_X);
        if (a && t.kind == tinker::SWORD && t.level(tinker::GROWING))
            gameFn<void (*)(void *, Shared *, float, double, double)>(KNOCK)(foe,who,t.level(tinker::GROWING) > 1 ? 1.2f : 0.7f,a[0] - f[0],a[2] - f[2]);
        const bool weapon = t.kind == tinker::SWORD || t.kind == tinker::AXE, dead = weapon && method<float (*)(void *)>(foe,GET_HEALTH)(foe) <= 0;
        if (dead && tinker::bonusXp(t)) {
            const Pos at = feet(foe);
            gameFn<void (*)(void *, void *, const Pos *, int)>(POP_XP)(block,level,&at,tinker::bonusXp(t));
        }
        if (who && who->ptr && who->ptr == zm->Server) {
            if (t.kind == tinker::SWORD && tinker::swiftOf(t)) give(who->ptr,dish::SPEED,100,tinker::swiftOf(t) - 1,60);
            if (dead && tinker::rageOf(t)) give(who->ptr,dish::STRENGTH,tinker::rageOf(t) * 20,0,tinker::rageOf(t) * 20 - 20);
        }
        if (chance(level,tinker::sparedOf(t,field<int>(*stack,STACK_AUX),most(*stack))) || wearsOut(*stack,t,true,level,who ? who->ptr : nullptr)) return true;
    }
    return reinterpret_cast<bool (*)(void *, void **, Shared *, Shared *)>(baseHurt[familyOf(self)])(self,stack,target,who);
}
static void attack(void *player, Shared *target)            // a worn out weapon does not hit
{
    if (ready && player && player == zm->Server) {
        Shared held = {nullptr,nullptr,{0,0}};
        method<void (*)(Shared *, void *, int)>(player,SELECTED)(&held,player,0);
        tinker::Tool t;
        const bool useless = toolOf(held.ptr,t) && worn(held.ptr);
        releaseStack(held);
        if (useless) return;
    }
    ZEROM_NEXT(attack,attackRef,player,target);
}
static void carried(void *, void **stack, void *level, void *, int, bool selected)      // every tick, for each tool in a bag
{
    if (selected || client(level) || !stack || !*stack || field<int>(*stack,STACK_AUX) <= 0) return;
    tinker::Tool t;
    if (!toolOf(*stack,t)) return;
    const int every = tinker::growOf(t);
    if (every && roll(field<void *>(level,crops::LEVEL_RANDOM),every) == 0) --field<int>(*stack,STACK_AUX);
}

// ---- what the tool says about itself ----
static void line(void *lines, const char *text)
{
    char16_t wide[100];
    int n = 0;
    for (; n < 99 && text[n]; ++n) wide[n] = char16_t((unsigned char)text[n]);
    wide[n] = 0;
    GameString s(wide);
    alignas(8) unsigned char html[0x28];
    sceClibMemset(html,0,sizeof html);
    gameFn<void (*)(void *, GameWString *, int, bool, int, int)>(HTML_CTOR)(html,&s.s,0,false,0,0);
    gameFn<void (*)(void *, void *)>(HTML_PUSH)(lines,html);
    gameFn<void (*)(void *)>(FN_WSTRING_DTOR)(html);
}
static void hover(void *self, void **stack, void *player, void *lines, bool advanced)
{
    reinterpret_cast<void (*)(void *, void **, void *, void *, bool)>(baseHover)(self,stack,player,lines,advanced);
    tinker::Tool t;
    if (!lines || !stack || !*stack || !toolOf(*stack,t)) return;
    char text[96];
    if (worn(*stack)) line(lines,"Worn out. Mend it at a Tool Forge.");
    const bool twice = t.head == t.handle;
    sceClibSnprintf(text,sizeof text,"%s%s: %s",tinker::METALS[int(t.head)].trait,twice ? " II" : "",tinker::traitText(t.head,t.kind));
    line(lines,text);
    if (t.handle != tinker::WOOD && !twice) {
        sceClibSnprintf(text,sizeof text,"%s: %s",tinker::METALS[int(t.handle)].trait,tinker::traitText(t.handle,t.kind));
        line(lines,text);
    }
    sceClibSnprintf(text,sizeof text,"%s handle, %d of %d uses",t.handle == tinker::WOOD ? "Wooden" : tinker::METALS[int(t.handle)].name,
                    most(*stack) - field<int>(*stack,STACK_AUX),most(*stack));
    line(lines,text);
}

// ---- the pages of the Tool Forge ----
enum { ROWS = 40 };
static struct ForgePage { char title[48], text[ROWS][96]; Entry rows[ROWS]; int n; Tab page; } sheet;
static void showSheet(void *) { if (OpenPage open = opener()) open(&sheet.page); }
static char *row(ZeroMTask task, uintptr_t value)
{
    if (sheet.n == ROWS) --sheet.n;
    char *text = sheet.text[sheet.n];
    sheet.rows[sheet.n++] = {text,task,reinterpret_cast<void *>(value),false,false};
    return text;
}
static char *pictured(char *to, int item, const char *name, int becomes)       // item and name on the left, what it becomes on the right
{
    to = pagePicture(to,item,0,0);
    to += sceClibSnprintf(to,60,"%s\t",name);
    return pagePicture(to,becomes,0,0);
}
static void present(const char *title)
{
    sceClibSnprintf(sheet.title,sizeof sheet.title,"%s",title);
    sheet.page = {sheet.title,sheet.rows,sheet.n,0};
    zm->runOnMainThread(showSheet,nullptr);
}
static void *atForge()                          // the player, while they stand at a forge
{
    void *player = zm->Server;
    return player && list.station == dish::FORGE && nearBy(player,list.level,list.at) && dataAt(list.level,list.at) == dish::V_FORGE ? player : nullptr;
}
static void bagItem(void *player, int slot, Shared *out) { void *bag = field<void *>(player,PLAYER_BAG); if (bag) method<void (*)(Shared *, void *, unsigned)>(bag,C_GET_ITEM)(out,bag,unsigned(slot)); }
static int inBag(void *player, int item)
{
    int n = 0;
    for (int i = 0; i < 36; ++i) { Shared s = {nullptr,nullptr,{0,0}}; bagItem(player,i,&s); n += sameStack(s,{item,0}); releaseStack(s); }
    return n;
}
// A worn tool or piece of armour: its metal, and how far one ingot mends it.
static bool mends(void *stack, int &metal, int &step)
{
    tinker::Tool t;
    const int id = idOf(stack);
    if (!id || field<int>(stack,STACK_AUX) <= 0) return false;
    if (tinker::isArmor(id)) { metal = tinker::metalOf(id); step = most(stack) / 4; return true; }
    if (!toolOf(stack,t)) return false;
    metal = t.head; step = tinker::mendOf(t,most(stack));
    return true;
}
static void mainTask(void *);
static void mendTask(void *arg)
{
    void *player = atForge();
    const int slot = int(uintptr_t(arg)) & 63, id = int(uintptr_t(arg)) >> 6;
    if (!player) return;
    Shared s = {nullptr,nullptr,{0,0}};
    bagItem(player,slot,&s);
    int metal = 0, step = 0;
    if (idOf(s.ptr) == id && mends(s.ptr,metal,step)) {
        const dish::Pay pay = {{tinker::METALS[metal].ingot,0},1,0};
        Bill bill = {field<void *>(player,PLAYER_BAG),&pay,1};
        if (payFromBag(&bill)) {
            const int left = field<int>(s.ptr,STACK_AUX) - step;
            field<int>(s.ptr,STACK_AUX) = left > 0 ? left : 0;
            soundAt(list.level,list.at,SOUND_WOOD,0.7f,0.7f);
        } else tell(player,"There is no ingot of that metal in your bag.");
    }
    releaseStack(s);
    mainTask(nullptr);
}
static void buildTask(void *arg)
{
    void *player = atForge();
    const int part = int(uintptr_t(arg)) & 0xFFFF, metal = (int(uintptr_t(arg)) >> 16) - 1;
    if (!player || !tinker::isPart(part) || tinker::kindOf(part) == tinker::ROD || metal >= tinker::METAL_COUNT) return;
    const dish::Pay pay[2] = {{{part,0},1,0},{{metal == tinker::WOOD ? int(tinker::STICK) : tinker::partOf(metal,tinker::ROD),0},1,0}};
    Bill bill = {field<void *>(player,PLAYER_BAG),pay,2};
    const int id = tinker::toolOf(tinker::metalOf(part),tinker::kindOf(part));
    Shared made = {nullptr,nullptr,{0,0}};
    makeStack(&made,id,1,0);
    if (!made.ptr || !itemById(id) || !setHandle(made.ptr,metal)) { releaseStack(made); return; }
    if (payFromBag(&bill)) {
        const Pos at = feet(player);
        gameFn<void (*)(void *, const Pos *, Shared *)>(crops::POP_RESOURCE)(list.level,&at,&made);
        soundAt(list.level,list.at,SOUND_WOOD,0.8f,0.8f);
        LOG("made %s %s with handle %d",tinker::METALS[tinker::metalOf(part)].name,tinker::kindName(tinker::kindOf(part)),metal);
    } else tell(player,"The parts are not in your bag any more.");
    releaseStack(made);
}
// Rows run on the input thread.
static void toMain(void *) { zm->runOnServerTick(mainTask,nullptr); }
static void mendNow(void *arg) { zm->runOnServerTick(mendTask,arg); }
static void build(void *arg) { if (OpenPage open = opener()) open(nullptr); zm->runOnServerTick(buildTask,arg); }
static void handleTask(void *arg)
{
    void *player = atForge();
    const int part = int(uintptr_t(arg)), metal = tinker::metalOf(part), kind = tinker::kindOf(part);
    if (!player || !tinker::isPart(part) || !inBag(player,part)) return;
    sheet.n = 0;
    const bool stick = inBag(player,tinker::STICK) > 0;
    const int tool = tinker::toolOf(metal,kind);
    if (stick) pagePicture(pictured(row(build,uintptr_t(part)),tinker::STICK,"Stick",tool),dish::TRAIT_PICTURE + metal,0,0);
    for (int m = 0; m < tinker::METAL_COUNT; ++m) if (inBag(player,tinker::partOf(m,tinker::ROD)))
        pagePicture(pagePicture(pictured(row(build,uintptr_t(part | (m + 1) << 16)),tinker::partOf(m,tinker::ROD),tinker::METALS[m].name,tool),dish::TRAIT_PICTURE + metal,0,0),dish::TRAIT_PICTURE + m,0,0);
    const bool none = !sheet.n, few = sheet.n < 4;             // the choices need the room more than the explanations
    sceClibSnprintf(row(toMain,0),96,"Back");
    if (none) sceClibSnprintf(pagePicture(pagePicture(row(nullptr,0),tinker::STICK,0,1),tinker::partOf(tinker::GROWING,tinker::ROD),0,1),88,"Bring a stick or a metal rod");
    sceClibSnprintf(pagePicture(row(nullptr,0),dish::TRAIT_PICTURE + metal,0,0),90,"%s",tinker::traitText(metal,kind));
    for (int m = 0; few && m < tinker::METAL_COUNT; ++m) if (m != metal && inBag(player,tinker::partOf(m,tinker::ROD)))
        sceClibSnprintf(pagePicture(row(nullptr,0),dish::TRAIT_PICTURE + m,0,0),90,"%s",tinker::traitText(m,kind));
    if (kind == tinker::HAMMER) sceClibSnprintf(pagePicture(row(nullptr,0),tool,0,0),90,"Digs 3 by 3. D-pad Down: one block.");
    char title[48];
    sceClibSnprintf(title,sizeof title,"%s %s",tinker::METALS[metal].name,tinker::kindName(kind));
    present(title);
}
static void toHandles(void *arg) { zm->runOnServerTick(handleTask,arg); }
static void mainTask(void *)
{
    void *player = atForge();
    if (!player) return;
    sheet.n = 0;
    for (int m = 0; m < tinker::METAL_COUNT; ++m) for (int k = 0; k < tinker::KINDS; ++k) if (k != tinker::ROD && inBag(player,tinker::partOf(m,k)))
        pagePicture(pictured(row(toHandles,uintptr_t(tinker::partOf(m,k))),tinker::partOf(m,k),tinker::METALS[m].name,tinker::toolOf(m,k)),dish::TRAIT_PICTURE + m,0,0);
    const int heads = sheet.n;
    // Worn tools: those you have an ingot for come first, the most worn on top. The rest is only information, so the cursor stays off it.
    struct Worn { short slot, id, left; bool can; } worn[36];
    int tools = 0;
    for (int i = 0; i < 36; ++i) {
        Shared s = {nullptr,nullptr,{0,0}};
        bagItem(player,i,&s);
        int metal = 0, step = 0;
        if (mends(s.ptr,metal,step)) {
            const Worn w = {short(i),short(idOf(s.ptr)),short((most(s.ptr) - field<int>(s.ptr,STACK_AUX)) * 100 / most(s.ptr)),inBag(player,tinker::METALS[metal].ingot) > 0};
            int at = tools++;
            for (; at > 0 && (w.can != worn[at - 1].can ? w.can : w.left < worn[at - 1].left); --at) worn[at] = worn[at - 1];
            worn[at] = w;
        }
        releaseStack(s);
    }
    for (int i = 0, idle = 0; i < tools && i < 12; ++i) {
        const Worn &w = worn[i];
        if (!w.can && ++idle > 3) break;
        char *to = pagePicture(row(w.can ? mendNow : nullptr,uintptr_t(w.slot | w.id << 6)),w.id,0,w.left == 0);           // worn out: dimmed, and red text
        to += sceClibSnprintf(to,80,"%sMend  \x03 %d%%\t",w.can ? "" : "\x03",w.left);
        pagePicture(to,tinker::METALS[tinker::metalOf(w.id)].ingot,0,!w.can);
    }
    if (!heads) {
        char *to = pagePicture(row(nullptr,0),tinker::partOf(tinker::SMELTING,tinker::HAMMER),0,0);
        to += sceClibSnprintf(to,80," +");
        to = pagePicture(to,tinker::STICK,0,0);
        to += sceClibSnprintf(to,60," =");
        pagePicture(to,tinker::toolOf(tinker::SMELTING,tinker::HAMMER),0,0);
        sceClibSnprintf(pagePicture(row(nullptr,0),dish::STATION_PICTURE + dish::SMELTERY,0,0),90,"Cast a head in a Smeltery first");
    }
    present("Tool Forge");
}

// ---- making them ----
static bool makeTool(int metal, int kind)
{
    const tinker::Metal &m = tinker::METALS[metal];
    static const struct { uint32_t ctor; short size, like; } CLASS[4] = {{PICK_CTOR,0x88,278},{SWORD_CTOR,0x78,276},{AXE_CTOR,0x88,279},{SHOVEL_CTOR,0x88,277}};
    const int f = familyOf(kind);
    const int id = tinker::toolOf(metal,kind);
    void *like = itemById(CLASS[f].like), *tier = newTier(m.level,tinker::usesOf(metal,kind),tinker::speedOf(metal,kind),m.damage,m.enchant,3);
    void *item = like && tier ? gameNew(CLASS[f].size) : nullptr;
    if (!item) return false;
    sceClibMemset(item,0,CLASS[f].size);
    gameFn<void *(*)(void *, void *)>(CLASS[f].ctor)(item,tier);
    if (!tables[f]) {
        void **from = *static_cast<void ***>(item), **t = copyVtable(from,ITEM_VTABLE_SLOTS);
        if (!t) return false;
        baseUseOn[f] = from[USE_ON_SLOT]; baseHurt[f] = from[HURT_SLOT]; baseMine[f] = from[MINE_SLOT]; baseSpeed[f] = from[SPEED_SLOT]; baseHover = from[HOVER_SLOT];
        if (f > 1) t[USE_ON_SLOT] = reinterpret_cast<void *>(useOn);
        t[HURT_SLOT] = reinterpret_cast<void *>(hurt);
        t[MINE_SLOT] = reinterpret_cast<void *>(mine);
        t[SPEED_SLOT] = reinterpret_cast<void *>(speed);
        t[TICK_SLOT] = reinterpret_cast<void *>(carried);
        t[HOVER_SLOT] = reinterpret_cast<void *>(hover);
        tables[f] = t;
    }
    field<void **>(item,0) = tables[f];
    char16_t icon[40];
    crops::toolIcon(metal,kind,icon);
    setIconName(item,icon);
    field<int>(item,ITEM_BASE_TYPE) = field<int>(like,ITEM_BASE_TYPE);
    field<int>(item,ITEM_MATERIAL) = field<int>(like,ITEM_MATERIAL);
    field<uint32_t>(item,ITEM_DESC_ID) = crops::nameOf(id);
    field<uint32_t>(item,ITEM_USE_DESC_ID) = crops::nameOf(id) + 1;
    return registerItem(id,icon,item);
}
static void create()
{
    if (itemById(tinker::FIRST_TOOL)) return;
    int made = 0;
    for (int m = 0; m < tinker::METAL_COUNT; ++m) for (int k = 0; k < tinker::KINDS; ++k) if (k != tinker::ROD) made += makeTool(m,k);
    ready = made == tinker::METAL_COUNT * tinker::TOOLS_EACH;
    LOG("forge: %d of %d tools, hammer %s, drops %s, attack %s, dig speed %s",made,int(tinker::METAL_COUNT * tinker::TOOLS_EACH),destroyRef ? "on" : "off",dropRef ? "on" : "off",attackRef ? "on" : "off",speedRef ? "on" : "off");
}
static void creative()
{
    for (int m = 0; ready && m < tinker::METAL_COUNT; ++m) for (int k = 0; k < tinker::KINDS; ++k) if (k != tinker::ROD) creativeAdd(CREATIVE_TOOLS,itemById(tinker::toolOf(m,k)));
}
static void install()
{
    destroyRef = zm->hookGameFunction(DESTROY_BLOCK,reinterpret_cast<const void *>(destroyBlock));
    dropRef = zm->hookGameFunction(crops::POP_RESOURCE,reinterpret_cast<const void *>(popResource));
    attackRef = zm->hookGameFunction(ATTACK,reinterpret_cast<const void *>(attack));
    speedRef = zm->hookGameFunction(DIG_SPEED,reinterpret_cast<const void *>(digSpeed));
}
}
namespace stations { static void openForge() { forge::mainTask(nullptr); } }
