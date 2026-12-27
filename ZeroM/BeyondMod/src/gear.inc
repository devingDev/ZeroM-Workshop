// What the crates give: relics that work in the bag, the Gravity Boots and the Alien Blaster.
namespace beyond {
static const uint32_t MATERIAL_CTOR = 0x810108F0, ARMOR_CTOR = 0x81010826, EQUIP_SOUND = 0x81DA6628, FEET = 0x81DA5898, HEAL = 0x812809CA;
enum { ARMOR_SIZE = 0x8C, MATERIAL_SIZE = 0x30, WORN = 0x18, SPEED = 1, HASTE = 3, RESISTANCE = 11, STRENGTH = 5, JUMP = 8, NIGHT_VISION = 16, ENTITY_TYPE = 12, MOB = 0xD000000 };
static void give(void *player, int number, int ticks, int level)
{
    void *kind = *static_cast<void **>(gameData(EFFECT_LIST + number * 4)), *effect = kind ? gameNew(0x14) : nullptr;
    if (!effect) return;
    gameFn<void (*)(void *, void *, int, int, int, int)>(EFFECT_CTOR)(effect,kind,ticks,level,true,false);
    Shared nobody = {nullptr,nullptr,{0,0}};
    gameFn<void (*)(void *, void *, Shared *)>(ADD_EFFECT)(player,effect,&nobody);
}
static bool booted(void *player)
{
    void *bag = player ? field<void *>(player,PLAYER_BAG) : nullptr, *list = bag ? field<void *>(bag,WORN) : nullptr, *stack = list ? field<void *>(list,0) : nullptr;
    return stack && field<int>(stack,STACK_COUNT) > 0 && field<void *>(stack,STACK_ITEM) == itemById(GRAVITY_BOOTS);
}
static void charge(void *player, void *stack)                   // from the network beside the player, one kFE a shot
{
    typedef int (*Take)(void *, int);
    static Take take;
    if (!take && zm->getService) take = reinterpret_cast<Take>(zm->getService("workshop.charge.v1"));
    int &used = field<int>(stack,STACK_AUX);
    if (!take || used <= 0) return;
    const int got = take(player,used < 20 ? used : 20);
    if (got > 0) used -= got < used ? got : used;
}
static void gearTick(void *player, int beat)                    // every two seconds
{
    unsigned have = 0;
    void *bag = field<void *>(player,PLAYER_BAG);
    if (!bag) return;
    for (int i = 0; i < 36; ++i) {
        Shared s = {nullptr,nullptr,{0,0}};
        method<void (*)(Shared *, void *, unsigned)>(bag,C_GET_ITEM)(&s,bag,unsigned(i));
        void *item = s.ptr && field<int>(s.ptr,STACK_COUNT) > 0 ? field<void *>(s.ptr,STACK_ITEM) : nullptr;
        if (item) for (int id = BLASTER; id < ITEM_END; ++id) if (item == itemById(id)) have |= 1u << (id - BLASTER);
        if (item && item == itemById(BLASTER)) charge(player,s.ptr);
        releaseStack(s);
    }
    auto has = [&](int id) { return (have >> (id - BLASTER) & 1) != 0; };
    if (has(COMET)) give(player,SPEED,100,1);
    if (has(IDOL)) give(player,STRENGTH,100,0);
    if (has(BEETLE)) give(player,HASTE,100,1);
    if (has(WARDEN_EYE)) give(player,RESISTANCE,100,0);
    if (has(HEART) && beat % 160 == 0) gameFn<void (*)(void *, float)>(HEAL)(player,1);
    if (booted(player)) give(player,JUMP,100,2);
}

// ---- the blaster: what stands in the line is hit at once ----
static int cooling;                                             // ticks until the next shot
static void aimOf(void *who, float (&d)[3])
{
    auto sine = gameFn<float (*)(float)>(0x812CCCC4);
    const float yaw = field<float>(who,PLAYER_YAW) * 0.01745329f, pitch = field<float>(who,PLAYER_YAW + 4) * 0.01745329f, flat = sine(pitch + 1.5707963f);
    d[0] = -sine(yaw) * flat; d[1] = -sine(pitch); d[2] = sine(yaw + 1.5707963f) * flat;
}
static void shoot(void *)
{
    void *player = zm->Server, *level = player ? field<void *>(player,PLAYER_LEVEL) : nullptr, *bag = player ? field<void *>(player,PLAYER_BAG) : nullptr;
    if (!level || !bag || cooling > 0 || held(player) != BLASTER) return;
    cooling = 6;
    Shared s = {nullptr,nullptr,{0,0}};
    method<void (*)(Shared *, void *, unsigned)>(bag,C_GET_ITEM)(&s,bag,unsigned(field<int>(bag,BAG_SLOT)));
    bool loaded = false;
    if (s.ptr) { int &used = field<int>(s.ptr,STACK_AUX); loaded = used < BLASTER_SHOTS; if (loaded && !field<bool>(player,0x72B)) ++used; }      // free in Creative
    releaseStack(s);
    if (!loaded) { tell(player,"Empty. Stand near a Storage Controller with power to charge it."); cooling = 40; return; }
    float d[3];
    aimOf(player,d);
    const double *at = where(player);
    const float eye[3] = {float(at[0]),float(at[1]) + 1.62f,float(at[2])};
    float far = wallAt(level,eye,d,BLASTER_REACH);
    void *target = nullptr;
    aliens::each(level,[&](void *e) {
        if (e == player || (uint32_t(method<uint64_t (*)(void *)>(e,ENTITY_TYPE)(e)) & MOB) != MOB) return;
        const double *box = field<const double *>(e,ENTITY_BOX);
        float at;
        if (box && hitBox(eye,d,box,0.2f,far,at)) { far = at; target = e; }
    });
    const bool strong = inBag(player,WARDEN_EYE) > 0;
    if (target) strike(player,target,PLAYER_SOURCE,strong ? 2 * BLASTER_DAMAGE : BLASTER_DAMAGE);
    soundAt(level,feet(player),SOUND_SHOT,0.7f,1.9f);
    fireRay({{eye[0],eye[1] - 0.25f,eye[2]},{d[0],d[1],d[2]},2.5f,far,strong ? RED : GREEN});
}
static void useBlaster(int *out, void *self, void *level, void **player, int hand)
{
    reinterpret_cast<void (*)(int *, void *, void *, void **, int)>(itemVtable()[ITEM_USE])(out,self,level,player,hand);
    out[0] = 0;
    if (level && !client(level) && player && *player == zm->Server) zm->runOnServerTick(shoot,nullptr);
}
static void *makeBoots()
{
    static const int GUARD[4] = {3,6,8,3};
    static void *material;
    void *like = itemById(313), *item = like ? gameNew(ARMOR_SIZE) : nullptr;
    if (!item) return nullptr;
    if (!material) {
        if (!(material = gameNew(MATERIAL_SIZE))) return nullptr;
        GameString name(u"zerom_gravity");
        gameFn<void *(*)(void *, GameWString *, int, const int *, int, void *, float)>(MATERIAL_CTOR)(material,&name.s,60,GUARD,15,*static_cast<void **>(gameData(EQUIP_SOUND)),2.0f);
    }
    sceClibMemset(item,0,ARMOR_SIZE);
    gameFn<void *(*)(void *, void *, int, void *)>(ARMOR_CTOR)(item,material,3,*static_cast<void **>(gameData(FEET)));
    field<int>(item,ITEM_BASE_TYPE) = field<int>(like,ITEM_BASE_TYPE);
    field<int>(item,ITEM_MATERIAL) = field<int>(like,ITEM_MATERIAL);
    zm->registerArmorModel(item,reinterpret_cast<const uint16_t *>(u"zerom_gravity"));
    return item;
}
} // namespace beyond
