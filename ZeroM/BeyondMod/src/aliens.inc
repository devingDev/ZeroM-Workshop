// Aliens: zombie pigmen with a skin, voice and drops of their own. So they leave everyone alone until one of them is hit, and then
// they all come, with their ray guns. They live on the Moon and guard the wrecks. In the End nobody else is a zombie pigman, so that tells them apart.
namespace beyond {
namespace warden { static bool skin(void *renderer, void *e); static bool isOurs(void *e); }      // warden.inc
namespace aliens {
static const uint32_t PIG_TABLE = 0x81D3DB34, PIG_RENDERER = 0x81D9AD00, BIND_ENTITY = 0x8177064C, LOOK_HINT = 0x815E2CD2, LOCATION_CTOR = 0x81810706;
static const uint32_t MOB_NAME = 0x81176674, NAME_DTOR = 0x81810A10, SPAWN_MOB = 0x813F699E, LOCK = 0x816804E2, UNLOCK = 0x816804EE;
static const uint32_t MAIN_HAND = 0x81DA5890;       // EquipmentSlot *: kind +4, number +8
static const uint32_t THINK_PIG = 0x8135E9A8, SET_LOOK = 0x812ADC38;
static const uint32_t VOICE = 0x81DA6D2C, CRY = 0x81DA6D38, LAST = 0x81DA6D34;      // the Vex
enum { SLOTS = 459, HURT_SOUND = 304, DEATH_SOUND = 305, DEATH_LOOT = 307, AMBIENT = 402, BIND_LOCATION = 9, PIG_TYPE = 0x41, MOST = 6, SET_SLOT = 123, LEVEL_LOCK = 8, LEVEL_MOBS = 0x2C, ENTITY_STRIDE = 12,
       TOUCH = 348, LOOK_CONTROL = 389, MOVE_CONTROL = 390, GET_TARGET = 394, THINK = 413, MOVE_KIND = 0x30, GUNNERS = 16 };
static void **table, *location, *bindRef, *hintRef;
static void *voice(void *) { return *static_cast<void **>(gameData(VOICE)); }
static void *cry(void *, void *) { return *static_cast<void **>(gameData(CRY)); }
static void *lastCry(void *) { return *static_cast<void **>(gameData(LAST)); }
static void loot(void *mob, bool byPlayer, int looting, void *)
{
    void *level = field<void *>(mob,PLAYER_LEVEL);
    if (!level || client(level)) return;
    void *random = field<void *>(level,LEVEL_RANDOM);
    const Pos p = feet(mob);
    drop(level,p,348,0,roll(random,3) + (looting > 0 ? roll(random,looting + 1) : 0));       // glowstone dust
    if (roll(random,3) == 0) drop(level,p,CHEESE_SLICE,0,1);
    if (byPlayer && roll(random,30) == 0) drop(level,p,STAR_MAP,0,1);
}
// ---- the fight. A pigman walks up to its target and hits it. An alien stands still in sight of it and fires. ----
static Gunner gunners[GUNNERS];
static int lastPick;                                            // a group takes turns: one shot in one half to a whole second, however many there are
static int halves;                                              // half seconds, counted by tick
static Gunner *gunnerOf(void *mob, const float (&p)[3])
{
    const int now = halves;
    Gunner *old = gunners;
    for (Gunner &g : gunners) {
        if (g.mob == mob && now - g.seen < 6) { g.seen = now; return &g; }
        if (g.seen < old->seen) old = &g;
    }
    old->start(mob,p);
    old->seen = now;
    return old;
}
static void fire(void *mob, void *level, void *target, const float (&eye)[3], const float (&spot)[3])
{
    float d[3] = {spot[0] - eye[0],spot[1] - eye[1],spot[2] - eye[2]}, at;
    const float length = rootOf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (length < 0.1f) return;
    for (float &v : d) v /= length;
    float far = wallAt(level,eye,d,ALIEN_REACH + 4);
    const double *box = field<const double *>(target,ENTITY_BOX);
    const bool hit = box && hitBox(eye,d,box,0.1f,far,at);
    if (hit) far = at;
    soundAt(level,feet(mob),SOUND_SHOT,0.8f,1.5f);
    fireRay({{eye[0],eye[1] - 0.25f,eye[2]},{d[0],d[1],d[2]},0.8f,far,GREEN});
    if (hit) strike(mob,target,MOB_SOURCE,ALIEN_DAMAGE);
}
static void think(void *mob)                                    // each tick of an alien, after its goals and before it moves
{
    gameFn<void (*)(void *)>(THINK_PIG)(mob);
    void *level = field<void *>(mob,PLAYER_LEVEL);
    if (!level || client(level)) return;
    Shared target = {nullptr,nullptr,{0,0}};
    method<void (*)(Shared *, void *)>(mob,GET_TARGET)(&target,mob);
    void *who = target.ptr;
    if (who && field<void *>(who,PLAYER_LEVEL) == level && method<bool (*)(void *)>(who,PLAYER_ALIVE)(who)) {
        const double *a = where(mob), *b = where(who);
        const float eye[3] = {float(a[0]),float(a[1]) + 1.62f,float(a[2])}, p[3] = {float(b[0]),float(b[1]) + 1.1f,float(b[2])};
        float d[3] = {p[0] - eye[0],p[1] - eye[1],p[2] - eye[2]};
        const float distance = rootOf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        Gunner &g = *gunnerOf(mob,p);
        if (g.due()) {
            for (float &v : d) v /= distance > 0.1f ? distance : 1;
            g.look(distance < ALIEN_REACH && wallAt(level,eye,d,distance) >= distance,p);
        }
        const Gunner::Act act = g.step(distance,p,roll(field<void *>(level,LEVEL_RANDOM),1 << 16),halves - lastPick > 1 || halves < lastPick);
        if (act != Gunner::WALK) {
            if (void *move = method<void *(*)(void *)>(mob,MOVE_CONTROL)(mob)) field<int>(move,MOVE_KIND) = 0;
            if (void *look = method<void *(*)(void *)>(mob,LOOK_CONTROL)(mob)) gameFn<void (*)(void *, double, double, double, float, float)>(SET_LOOK)(look,b[0],b[1] + 1.5,b[2],30,30);
        }
        if (act == Gunner::PICK) lastPick = halves;
        if (act == Gunner::PICK) soundAt(level,feet(mob),SOUND_SHOT,0.35f,2.0f);      // a chirp: it is about to fire
        else if (act == Gunner::FIRE) fire(mob,level,who,eye,g.spot);
    }
    releaseStack(target);
}
static bool touch(void *, Shared *) { return false; }           // no more hitting with the gun
static bool isPig(void *e) { return e && (field<void *>(e,0) == gameText(PIG_TABLE) || (table && field<void **>(e,0) == table)); }
static void arm(void *mob)                                      // a ray gun instead of the golden sword. It is never dropped
{
    void *hand = *static_cast<void **>(gameData(MAIN_HAND));
    if (!hand || field<int>(hand,4) || field<int>(hand,8)) { LOG("no hand found"); return; }
    Shared gun = {nullptr,nullptr,{0,0}};
    makeStack(&gun,BLASTER,1,0);
    method<void (*)(void *, void *, Shared *)>(mob,SET_SLOT)(mob,hand,&gun);
    releaseStack(gun);
}
static void adopt(void *e)                                      // on the server only: what one sees is a second object
{
    if (!table) {
        if (!(table = copyVtable(static_cast<void **>(gameText(PIG_TABLE)),SLOTS))) return;
        table[HURT_SOUND] = reinterpret_cast<void *>(cry);
        table[DEATH_SOUND] = reinterpret_cast<void *>(lastCry);
        table[AMBIENT] = reinterpret_cast<void *>(voice);
        table[DEATH_LOOT] = reinterpret_cast<void *>(loot);
        table[THINK] = reinterpret_cast<void *>(think);
        table[TOUCH] = reinterpret_cast<void *>(touch);
    }
    if (field<void *>(e,0) != gameText(PIG_TABLE)) return;
    field<void **>(e,0) = table;
    arm(e);
}
template<class F> static void each(void *level, F f)            // everything alive or lying about in this world
{
    char *lock = static_cast<char *>(level) + LEVEL_LOCK;
    gameFn<void (*)(void *)>(LOCK)(lock);
    for (char *s = field<char *>(level,LEVEL_MOBS), *end = field<char *>(level,LEVEL_MOBS + 4); s && s < end; s += ENTITY_STRIDE) if (void *e = field<void *>(s,0)) f(e);
    gameFn<void (*)(void *)>(UNLOCK)(lock);
}
static Shared make(void *level, uint32_t type, double x, double y, double z)
{
    struct GameText { void *allocator; uint32_t buffer[4], length, room; } none = {nullptr,{},0,7};
    uint32_t name[20] = {}, options[16] = {};
    gameFn<void (*)(void *, uint32_t, uint64_t)>(MOB_NAME)(name,0,type);
    Shared mob = {nullptr,nullptr,{0,0}};
    gameFn<void (*)(Shared *, void *, void *, void *, double, double, double, void *)>(SPAWN_MOB)(&mob,level,name,options,x,y,z,&none);
    gameFn<void (*)(void *)>(NAME_DTOR)(name);
    return mob;
}
static bool spawnAt(void *level, int x, int z)      // on top of the ground, if there is room
{
    const int place = placeAt(x,z);
    const Spot c = centre(place);
    if (!place) return false;
    int y = height(place,x - c.x * 16,z - c.z * 16) + 6;
    while (y > 30 && blockAt(level,x,y - 1,z) == 0) --y;
    if (y <= 30 || blockAt(level,x,y,z) || blockAt(level,x,y + 1,z)) return false;
    Shared mob = make(level,0x5D550000u | PIG_TYPE,x + 0.5,y,z + 0.5);
    const bool made = mob.ptr != nullptr;
    if (made) adopt(mob.ptr);
    releaseStack(mob);
    return made;
}
static void tick(void *player, void *level, int place)          // twice a second
{
    static int beat;
    int count = 0;
    ++halves;
    each(level,[&](void *e) { if (isPig(e)) { ++count; adopt(e); } });
    if (place != MOON || ++beat % 8 || count >= MOST) return;
    void *random = field<void *>(level,LEVEL_RANDOM);
    static const signed char X[8] = {24,17,0,-17,-24,-17,0,17}, Z[8] = {0,17,24,17,0,-17,-24,-17};
    const int i = roll(random,8), more = roll(random,9);
    const Pos f = feet(player);
    const int x = f.x + X[i] + (X[i] > 0 ? more : X[i] ? -more : 0), z = f.z + Z[i] + (Z[i] > 0 ? more : Z[i] ? -more : 0);
    const Spot c = centre(place);
    const int lx = x - c.x * 16, lz = z - c.z * 16;
    if (lx < 4 - RIM || lx > RIM - 4 || lz < 4 - RIM || lz > RIM - 4 || (lx * lx + lz * lz < 144)) return;
    spawnAt(level,x,z);
}
static bool bindSkin(void *renderer, void **entity)
{
    void *e = entity ? *entity : nullptr;
    if (e && warden::skin(renderer,e)) return true;
    if (!location || !e || field<void *>(renderer,0) != gameText(PIG_RENDERER) || field<int>(e,PLAYER_DIM) != 1) return ZEROM_NEXT(bindSkin,bindRef,renderer,entity);
    method<void (*)(void *, void *)>(renderer,BIND_LOCATION)(renderer,location);
    return true;
}
static uint32_t hint(void *self, void **entity)                       // the game's hint box would call it a Zombie Pigman
{
    void *e = entity ? *entity : nullptr;
    return e && field<int>(e,PLAYER_DIM) == 1 && (field<void *>(e,0) == gameText(PIG_TABLE) || warden::isOurs(e)) ? 0 : ZEROM_NEXT(hint,hintRef,self,entity);
}
static void install()
{
    hintRef = zm->hookGameFunction(LOOK_HINT,reinterpret_cast<const void *>(hint));
    zm->registerImage(reinterpret_cast<const uint16_t *>(u"mob/zerom_alien"),ALIEN,64,32);
    bindRef = zm->hookGameFunction(BIND_ENTITY,reinterpret_cast<const void *>(bindSkin));
}
static void *locationOf(const char16_t *file)
{
    void *l = gameNew(0x48);
    if (!l) return nullptr;
    sceClibMemset(l,0,0x48);
    GameString path(file);
    gameFn<void *(*)(void *, GameWString *)>(LOCATION_CTOR)(l,&path.s);
    return l;
}
static void ready()                                             // game text and memory are there
{
    if (!location) location = locationOf(u"mob/zerom_alien.png");
}
}
} // namespace beyond
