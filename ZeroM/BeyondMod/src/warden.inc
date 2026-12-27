// The Mars Warden: an iron golem with a skin, a health bar and a fight of its own (rules in warden.h). It sleeps under an altar in its
// arena and wakes for four Ember. Most of its health tells it apart from a golem somebody built.
#include "warden.h"
namespace beyond {
namespace warden {
static const uint32_t GOLEM_TABLE = 0x81D6AC30, GOLEM_RENDERER = 0x81D9F504, THINK_GOLEM = 0x814A7360, GOLEM_CTOR = 0x81491038, GOLEM_OWNER = 0x81D4C008, MAX_HEALTH = 0x81DD2610, BAR_CTOR = 0x8187C1BC, BAR_ADD = 0x8187C772, BAR_REMOVE = BOSS_BAR_REMOVE, BAR_VISIBLE = 0x8187D242;
static const uint32_t SOUND_WAKE = 0x81DA6F9C, SOUND_RISE = 0x81DA6DA8, SOUND_CLANG = 0x81DA694C, SOUND_SLEEP = 0x81DA6FA8;     // beacon, wither, golem, beacon
enum { SLOTS = 446, END_PLAIN = 0, END_DELETE = 1, REMOVE = 17, SEEN = 205, UNSEEN = 206, MAX_LIFE = 319, ATTRIBUTE = 324, SET_BASE = 4, SET_TARGET = 395, GOLEM_SIZE = 0x788, MOVE_TO = 64, TELL_CLIENTS = 88,
       BAR_SIZE = 0x60, BAR_PERCENT = 4, SWING = 0x77C, GONE = 0x197, CREATIVE = 0x72B, BAR_RED = 2, BAR_NOTCHED = 1 };
static void **table, **plain, *location;
static struct { void *mob, *bar; int wake, lost, shown, calls; Pos altar; Warden mind; void *guards[2 * WARDEN_GUARDS]; } fight;
static bool isOurs(void *e)                                      // server or client side, also after a reload
{
    void *t = e ? field<void *>(e,0) : nullptr;
    return t && (t == gameText(GOLEM_TABLE) || t == table) && method<float (*)(void *)>(e,MAX_LIFE)(e) > 150;      // a golem has 100
}
static void dropBar(bool tell = true)                             // tell: take it off the screens first
{
    void *bar = fight.bar;
    fight.bar = nullptr;
    if (bar && tell) gameFn<void (*)(void *, bool)>(BAR_VISIBLE)(bar,false);
    if (bar) method<void (*)(void *)>(bar,1)(bar);
}
template<int Slot> static void ended(void *mob)                  // the game destroys it: then the bar goes too, as with the Wither
{
    if (mob == fight.mob) { fight.mob = nullptr; dropBar(false); }
    reinterpret_cast<void (*)(void *)>(plain[Slot])(mob);
}
static void seen(void *mob, Shared *player) { if (mob == fight.mob && fight.bar) gameFn<void (*)(void *, Shared *)>(BAR_ADD)(fight.bar,player); }
static void unseen(void *mob, Shared *player) { if (mob == fight.mob && fight.bar) gameFn<void (*)(void *, Shared *)>(BAR_REMOVE)(fight.bar,player); }
static bool blow(void *mob, Shared *target)                      // its fist
{
    void *level = field<void *>(mob,PLAYER_LEVEL);
    if (!level || !target || !target->ptr) return false;
    Shared me = shareOf(mob);
    if (me.ptr) { field<int>(mob,SWING) = 10; method<void (*)(void *, Shared *, int, int)>(level,TELL_CLIENTS)(level,&me,4,0); }
    releaseStack(me);
    soundAt(level,feet(mob),SOUND_CLANG,1,0.8f);
    strike(mob,target->ptr,MOB_SOURCE,WARDEN_BLOW);
    return true;
}
static void loot(void *mob, bool, int, void *)
{
    void *level = field<void *>(mob,PLAYER_LEVEL);
    if (!level || client(level)) return;
    void *random = field<void *>(level,LEVEL_RANDOM), *player = zm->Server;
    const Pos p = feet(mob);
    drop(level,p,MARS_STEEL,0,4 + roll(random,3));
    drop(level,p,EMBER,0,2 + roll(random,4));
    drop(level,p,STAR_CORE,0,1);
    if (player && inBag(player,WARDEN_EYE)) drop(level,p,pickUnique(memory.found,luckOf(level)),0,1);       // one eye is enough
    else drop(level,p,WARDEN_EYE,0,1);
    if (mob == fight.mob) { fight.mob = nullptr; dropBar(); }    // it lies there for a second more, the altar works at once
    if (player) tell(player,"The Warden falls. The altar can wake it again.");
}
static void salvoAt(void *mob, void *level, void *target, const float (&eye)[3], bool real)
{
    const Warden &m = fight.mind;
    float d[3] = {m.spot[0] - eye[0],m.spot[1] - eye[1],m.spot[2] - eye[2]}, all[RING_RAYS][3], at;
    const float length = rootOf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (length < 0.1f) return;
    for (float &v : d) v /= length;
    const int n = salvo(m.kind,m.kind == Warden::RING && m.left == (real ? 0 : 1),d,all);
    const double *box = field<const double *>(target,ENTITY_BOX);
    bool hit = false;
    for (int i = 0; i < n; ++i) {
        float far = wallAt(level,eye,all[i],WARDEN_REACH);
        if (real && box && hitBox(eye,all[i],box,0.1f,far,at)) { far = at; hit = true; }
        if (!real && far > 9) far = 9;
        fireRay({{eye[0],eye[1],eye[2]},{all[i][0],all[i][1],all[i][2]},1.2f,far,real ? RED : WARNING});
    }
    soundAt(level,feet(mob),SOUND_SHOT,real ? 1.2f : 0.6f,real ? 0.6f : 1.4f);
    if (hit) strike(mob,target,MOB_SOURCE,WARDEN_DAMAGE);
}
static bool fighting(void *mob, void *player)                    // somebody there it can fight?
{
    if (!player || field<void *>(player,PLAYER_LEVEL) != field<void *>(mob,PLAYER_LEVEL) || !method<bool (*)(void *)>(player,PLAYER_ALIVE)(player)) return false;
    const double *a = where(mob), *b = where(player);
    const double dx = a[0] - b[0], dz = a[2] - b[2];
    return dx * dx + dz * dz < WARDEN_SIGHT * WARDEN_SIGHT;
}
static void think(void *mob)
{
    gameFn<void (*)(void *)>(THINK_GOLEM)(mob);
    void *level = field<void *>(mob,PLAYER_LEVEL), *who = zm->Server;
    if (mob != fight.mob || !level || client(level)) return;
    const bool on = fighting(mob,who);
    if (fight.mind.beat % 10 == 0 || !on) {                      // golems pick their own enemies otherwise
        Shared target = on ? shareOf(who) : Shared{nullptr,nullptr,{0,0}};
        method<void (*)(void *, Shared *)>(mob,SET_TARGET)(mob,&target);
        releaseStack(target);
    }
    if (!on) { ++fight.mind.beat; return; }
    const double *a = where(mob), *b = where(who);
    const float eye[3] = {float(a[0]),float(a[1]) + 2.2f,float(a[2])}, p[3] = {float(b[0]),float(b[1]) + 1.1f,float(b[2])};
    float d[3] = {p[0] - eye[0],p[1] - eye[1],p[2] - eye[2]};
    const float distance = rootOf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), life = gameFn<float (*)(void *)>(GET_HEALTH)(mob) / WARDEN_HEALTH;
    Warden &m = fight.mind;
    if (m.due()) {
        for (float &v : d) v /= distance > 0.1f ? distance : 1;
        m.look(distance < WARDEN_REACH && wallAt(level,eye,d,distance) >= distance,p);
    }
    const Warden::Act act = m.step(distance,p,life,roll(field<void *>(level,LEVEL_RANDOM),1 << 16));
    if (act != Warden::WALK) {
        if (void *move = method<void *(*)(void *)>(mob,aliens::MOVE_CONTROL)(mob)) field<int>(move,aliens::MOVE_KIND) = 0;
        if (void *look = method<void *(*)(void *)>(mob,aliens::LOOK_CONTROL)(mob)) gameFn<void (*)(void *, double, double, double, float, float)>(aliens::SET_LOOK)(look,b[0],b[1] + 1.5,b[2],30,30);
    }
    if (act == Warden::WARN || act == Warden::FIRE) salvoAt(mob,level,who,eye,act == Warden::FIRE);
    const int percent = int(life * 100 + 0.99f);
    if (fight.bar && percent != fight.shown) { fight.shown = percent; method<void (*)(void *, float)>(fight.bar,BAR_PERCENT)(fight.bar,life < 0 ? 0 : life); }
}
static bool adopt(void *mob)
{
    if (field<void *>(mob,0) != gameText(GOLEM_TABLE)) return false;
    if (!table) {
        plain = static_cast<void **>(gameText(GOLEM_TABLE));
        if (!(table = copyVtable(plain,SLOTS))) return false;
        table[END_PLAIN] = reinterpret_cast<void *>(ended<END_PLAIN>);
        table[END_DELETE] = reinterpret_cast<void *>(ended<END_DELETE>);
        table[SEEN] = reinterpret_cast<void *>(seen);
        table[UNSEEN] = reinterpret_cast<void *>(unseen);
        table[aliens::TOUCH] = reinterpret_cast<void *>(blow);
        table[aliens::DEATH_LOOT] = reinterpret_cast<void *>(loot);
        table[aliens::THINK] = reinterpret_cast<void *>(think);
    }
    void *health = method<void *(*)(void *, void *)>(mob,ATTRIBUTE)(mob,*static_cast<void **>(gameData(MAX_HEALTH)));
    if (!health) return false;
    method<void (*)(void *, double)>(health,SET_BASE)(health,WARDEN_HEALTH);
    gameFn<void (*)(void *, float)>(SET_HEALTH)(mob,WARDEN_HEALTH);
    dropBar();
    if ((fight.bar = gameNew(BAR_SIZE))) {
        sceClibMemset(fight.bar,0,BAR_SIZE);
        GameString none(u"");
        gameFn<void *(*)(void *, uint32_t, GameWString *, int, int)>(BAR_CTOR)(fight.bar,WARDEN_NAME,&none.s,BAR_RED,BAR_NOTCHED);
    }
    fight.mob = mob;
    fight.lost = 0;
    fight.shown = -1;
    field<void **>(mob,0) = table;
    return true;
}
// ---- its aliens: two come with it, two more once it is below half ----
static int guardsOf(void *level, void *(&out)[2 * WARDEN_GUARDS])     // those that are still there
{
    int n = 0;
    aliens::each(level,[&](void *e) {
        for (void *g : fight.guards) if (g && g == e && n < 2 * WARDEN_GUARDS && aliens::isPig(e) && !field<uint8_t>(e,GONE) && gameFn<float (*)(void *)>(GET_HEALTH)(e) > 0) out[n++] = e;
    });
    for (int i = 0; i < 2 * WARDEN_GUARDS; ++i) fight.guards[i] = i < n ? out[i] : nullptr;
    return n;
}
static void incite(void *level, void *player)                    // aliens leave everyone alone otherwise
{
    void *there[2 * WARDEN_GUARDS];
    for (int i = 0, n = guardsOf(level,there); i < n; ++i) {
        Shared target = shareOf(player);
        method<void (*)(void *, Shared *)>(there[i],SET_TARGET)(there[i],&target);
        releaseStack(target);
    }
}
static void dismiss(void *level)
{
    void *there[2 * WARDEN_GUARDS];
    for (int i = 0, n = guardsOf(level,there); i < n; ++i) method<void (*)(void *)>(there[i],REMOVE)(there[i]);
    for (void *&g : fight.guards) g = nullptr;
}
static void callGuards(void *level, void *player, const Pos &at)      // on both sides of it, where there is room
{
    static const signed char X[8] = {2,-2,0,0,2,-2,3,-3}, Z[8] = {0,0,2,-2,2,-2,0,0};
    int made = 0;
    for (int i = 0; i < 8 && made < WARDEN_GUARDS; ++i) {
        const int x = at.x + X[i], z = at.z + Z[i];
        int y = at.y + 2;
        while (y > at.y - 3 && blockAt(level,x,y - 1,z) == 0) --y;
        if (y <= at.y - 3 || blockAt(level,x,y,z) || blockAt(level,x,y + 1,z)) continue;
        Shared mob = aliens::make(level,0x5D550000u | aliens::PIG_TYPE,x + 0.5,y,z + 0.5);
        if (mob.ptr) {
            aliens::adopt(mob.ptr);
            for (void *&g : fight.guards) if (!g) { g = mob.ptr; ++made; break; }
            fireRay({{x + 0.5f,float(y),z + 0.5f},{0,1,0},0,3,GREEN});
        }
        releaseStack(mob);
    }
    ++fight.calls;
    incite(level,player);
    LOG("the Warden calls %d aliens",made);
}
static Shared newGolem(void *level)                              // as PumpkinBlock does it (0x8138E1A8): no egg, so the game's spawner refuses golems
{
    void *mob = gameNew(GOLEM_SIZE), **owner = static_cast<void **>(mob ? gameNew(16) : nullptr);
    if (!owner) return {nullptr,nullptr,{0,0}};
    gameFn<void *(*)(void *, void *)>(GOLEM_CTOR)(mob,level);
    owner[0] = gameText(GOLEM_OWNER);
    field<int>(owner,4) = 1;                                     // one owner: the caller. The golem knows itself, hence two watchers
    field<int>(owner,8) = 2;
    owner[3] = mob;
    field<void *>(mob,4) = mob;
    field<void *>(mob,SELF_CTRL) = owner;
    return {mob,owner,{0,0}};
}
static bool rise(void *player, void *level)                      // on the far side of its altar
{
    const Pos a = fight.altar, f = feet(player);
    const int dx = a.x - f.x, dz = a.z - f.z;
    const bool alongX = square(dx) > square(dz);
    const double x = a.x + 0.5 + (alongX ? (dx < 0 ? -3 : 3) : 0), z = a.z + 0.5 + (alongX ? 0 : dz < 0 ? -3 : 3);
    Shared mob = newGolem(level);
    bool made = mob.ptr && adopt(mob.ptr);                       // before it enters the world, so whoever sees it gets the bar
    if (made) {
        method<void (*)(void *, double, double, double, float, float)>(mob.ptr,MOVE_TO)(mob.ptr,x,a.y + 0.05,z,0,0);
        const double *b = where(player);
        const float p[3] = {float(b[0]),float(b[1]) + 1.1f,float(b[2])};
        fight.mind.wake(p);
        made = method<bool (*)(void *, Shared *)>(level,LEVEL_ADD_ENTITY)(level,&mob);
        soundAt(level,a,SOUND_RISE,1,1.2f);
        LOG("the Warden wakes at %d %d",int(x),int(z));
        dismiss(level);                                          // left over from the last fight
        fight.calls = 0;
        if (made) callGuards(level,player,{floorOf(x),a.y,floorOf(z)});
    }
    releaseStack(mob);
    return made;
}
static void sleepAgain(void *player, const char *why)
{
    void *mob = fight.mob;
    if (!mob) return;
    soundAt(field<void *>(mob,PLAYER_LEVEL),fight.altar,SOUND_SLEEP,1,0.7f);
    dismiss(field<void *>(mob,PLAYER_LEVEL));
    method<void (*)(void *)>(mob,REMOVE)(mob);
    fight.mob = nullptr;                                         // a removed one is destroyed a little later
    dropBar();
    if (why) tell(player,why);
}
static void call(void *player, void *level, const Pos &p)        // somebody uses the altar
{
    const Spot c = centre(MARS), at = memory.lair.at();
    if (!memory.lair.on() || placeOf(player) != MARS || p.x != c.x * 16 + at.x || p.z != c.z * 16 + at.z) { tell(player,"It only works where it was built, on Mars."); return; }
    if (fight.wake) return;
    if (fight.mob) { tell(player,"The Warden is awake!"); return; }
    if (!field<bool>(player,CREATIVE)) {
        if (inBag(player,EMBER) < WARDEN_PRICE) { tell(player,"The altar is cold. Four Ember would wake what sleeps below."); return; }
        takeFromBag(player,EMBER,WARDEN_PRICE);
    }
    fight.altar = p;
    fight.wake = WARDEN_WAKE;
    tell(player,"The ground shakes. Hide from the red rays behind the walls!");
}
static void tick(void *player, void *level, int beat)            // every tick on Mars
{
    if (fight.wake) {
        if (fight.wake % 15 == 0) {
            const Pos a = fight.altar;
            const float up = 4.0f * (WARDEN_WAKE + 15 - fight.wake) / 15;
            soundAt(level,a,SOUND_WAKE,1,0.5f + 0.1f * (WARDEN_WAKE - fight.wake) / 15);
            for (int i = 0; i < 4; ++i) fireRay({{a.x + (i & 1 ? 0.1f : 0.9f),float(a.y) + 1,a.z + (i & 2 ? 0.1f : 0.9f)},{0,1,0},0,up,BLUE});
        }
        if (--fight.wake == 0 && !rise(player,level)) LOG("the Warden did not come");
    }
    if (beat % 10 != 7) return;
    void *mob = fight.mob;
    if (mob && gameFn<float (*)(void *)>(GET_HEALTH)(mob) > 0) {
        if (fighting(mob,player)) {
            fight.lost = 0;
            if (fight.calls == 1 && gameFn<float (*)(void *)>(GET_HEALTH)(mob) < WARDEN_HELP) {
                soundAt(level,feet(mob),SOUND_WAKE,1,1.4f);
                tell(player,"The Warden calls for help!");
                callGuards(level,player,feet(mob));
            } else incite(level,player);
        }
        else if ((fight.lost += 10) >= WARDEN_LOST) sleepAgain(player,"The Warden goes back to sleep.");
    }
    void *stray = nullptr;                                       // left over from a fight before the world was closed
    aliens::each(level,[&](void *e) { if (e != fight.mob && !field<uint8_t>(e,GONE) && isOurs(e) && gameFn<float (*)(void *)>(GET_HEALTH)(e) > 0) stray = e; });
    if (stray) { LOG("an old Warden goes"); method<void (*)(void *)>(stray,REMOVE)(stray); }
}
static bool skin(void *renderer, void *e)                        // called by the aliens' hook for every mob that is drawn
{
    if (!location || field<void *>(renderer,0) != gameText(GOLEM_RENDERER) || field<int>(e,PLAYER_DIM) != 1 || !isOurs(e)) return false;
    method<void (*)(void *, void *)>(renderer,aliens::BIND_LOCATION)(renderer,location);
    return true;
}
static void install() { zm->registerImage(reinterpret_cast<const uint16_t *>(u"mob/zerom_warden"),WARDEN_SKIN,64,64); }
static void ready() { if (!location) location = aliens::locationOf(u"mob/zerom_warden.png"); }
}
} // namespace beyond
