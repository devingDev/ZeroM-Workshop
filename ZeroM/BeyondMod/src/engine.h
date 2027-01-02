#pragma once
// What the other files need from the game. EU 1.84.
namespace beyond {
using namespace zitems;
struct Pos { int x, y, z; };
struct Shared { void *ptr, *ctrl; uint32_t pad[2]; };
static const uint32_t CLAY_CTOR = 0x8141E998, CLAY_TABLE = 0x81D5AC64, CLAY_SIZE = 0xCC;
static const uint32_t SET_DESTROY_TIME = 0x8105F9C8, SET_EXPLODEABLE = 0x8105F782, REGISTER_BLOCK_ITEM = 0x812248AC, REGISTER_BLOCK = 0x8106216A;
static const uint32_t MULTI_ITEM = 0x812EED6A, MULTI_ITEM_SIZE = 0x84, NAME_MAPPER = 0x81224B4E, DESC_MAPPER = 0x81224B5E;
static const uint32_t GET_STATE = 0x8126A50A, SET_BLOCK = 0x812697AE, DIRECTIONS = 0x81DBDDC8, RENDER = 0x8171E954, RENDER_BOX = 0x816E49EE;
static const uint32_t GET_HEALTH = 0x81280A04, SET_HEALTH = 0x81280A20, ACTUALLY_HURT = 0x813372F8;     // LivingEntity, Player: the server player has none of its own
static const uint32_t HANDLE_CHAT = 0x81735CAC, CHAT_KIND = 0x60, CHAT_ENTERED_END = 68, CHAT_LEFT_END = 69;       // the number of the message in its packet
static const uint32_t RECIPES = 0x81DA6570, ADD_SHAPED = 0x813AB3FC, BUILD_LISTS = 0x813AD1D8;
static const uint32_t STATE_TABLE = 0x81DB83D4, NEXT_INT = 0x81387EDE, POP_RESOURCE = 0x81060096, STACK_CTOR = 0x8120DB44, STACK_COPY = 0x8120E2F0, STACK_SIZE = 0x48;
static const uint32_t FOOD_CTOR = 0x811DD872, ADD_PARTICLE = 0x8126BC10, EFFECT_LIST = 0x81DA6410 - 10 * 4, EFFECT_CTOR = 0x81302198, ADD_EFFECT = 0x8127FA8C;
static const uint32_t SOUND_CRACKLE = 0x81DA6828, SOUND_POP = 0x81DA6984, SOUND_WOOD = 0x81DA6618;
static const uint32_t CHANGE_DIMENSION = 0x8184C9B4, SAVE_PLAYER = 0x81849830, LOAD_PLAYER = 0x81849562, TAG_GET = 0x81102C98, TAG_PUT_INT = 0x8110336A;
static const uint32_t AI_STEP = 0x817E91A4, FALL_DAMAGE = 0x8133C1AA;
static const uint32_t END_HEIGHTS = 0x81458B76, END_DECORATE = 0x81459028, END_HAS_CHUNK = 0x81458118, END_SIZE = 0x814577BE, END_AREAS = 0x81DD36FC, BLOCK_NEWS = 0x810EEF2C, END_MOBS = 0x814594BC, END_FOG = 0x81457CCA, LIGHT_UPLOAD = 0x818A8ED6;
static const uint32_t BOSS_BAR_REMOVE = 0x8187CF3C;              // ServerBossEvent::removePlayer(shared_ptr &). Hiding the bar is not enough: the fight shows it again to everyone on its list
static const uint32_t PRIMER_SET = 0x810FFD18, RENDER_SKY = 0x817BF2E2, NEW_VEC3 = 0x8146C8F6;
enum { LEVEL_RANDOM = 0x128, LEVEL_CLIENT = 0x170, LEVEL_DIMENSION = 0x130, PLAYER_LEVEL = 0xFC, PLAYER_BAG = 0x60C, PLAYER_X = 0x118, PLAYER_DY = 0x138, PLAYER_YAW = 0x148,
       PLAYER_GROUND = 0x15C, PLAYER_DIM = 0x248, PLAYER_FLYING = 0x729, PLAYER_ASLEEP = 0x6DC, PLAYER_SLEPT = 0x6E4, PLAYER_HOME = 0x6FC,
       BAG_SLOT = 0x80, STACK_COUNT = 8, STACK_ITEM = 0x10, STACK_TAG = 0x14, STACK_AUX = 0x1C, NEIGHBOR_LIGHT = 0x3C, NEW_END = 0x3C, END_FIGHT = 0x34 };
enum { BLOCK_SLOTS = 145, FROM_DATA = 8, TO_DATA = 9, SHAPE = 46, SOLID = 56, TICK = 60, ON_PLACE = 66, SPAWN_RESOURCES = 72, DROP_AUX = 74, USE = 85,
       SILK = 103, CLONE = 120, ICONS = 130, TEXTURE = 134, DEFINITION = 138, LEVEL_ADD_TICK = 65, LEVEL_PLAY_SOUND = 55, LEVEL_ADD_ENTITY = 59, STATE_BLOCK = 46,
       PLAYER_CHAT = 2, PLAYER_ALIVE = 88, PLAYER_RIDES = 125, PLAYER_TELEPORT = 193 };
enum { NEWS_END = 2 };                    // the world a changed block belongs to: 0 home, 2 the End
enum { ITEM_USE_ON = 5, ITEM_CAN_USE = 7, ITEM_USE = 8 };

template<class F> static F method(void *object, int slot) { return reinterpret_cast<F>((*static_cast<void ***>(object))[slot]); }
static int keyOf(void *state) { return wsids::localState(field<int>(state,8)); }
static void *stateOf(int key) { return (*static_cast<void ***>(gameData(STATE_TABLE)))[wsids::gameState(key) + 1]; }
static int roll(void *random, int n) { return gameFn<int (*)(void *, int)>(NEXT_INT)(random,n); }
static bool client(void *level) { return field<uint8_t>(level,LEVEL_CLIENT); }
static int floorOf(double v) { const int i = int(v); return v < i ? i - 1 : i; }
static double *where(void *player) { return &field<double>(player,PLAYER_X); }
static Pos feet(void *player) { const double *p = where(player); return {floorOf(p[0]),floorOf(p[1]),floorOf(p[2])}; }
static int placeOf(void *player) { const Pos f = feet(player); return field<int>(player,PLAYER_DIM) == 1 ? placeAt(f.x,f.z) : int(NOWHERE); }
static int blockAt(void *level, int x, int y, int z)
{
    if (y < 0 || y > 255) return 0;
    const Pos p = {x,y,z};
    void *state = gameFn<void *(*)(void *, const Pos *)>(GET_STATE)(level,&p);
    return state ? keyOf(state) : 0;
}
static void setAt(void *level, const Pos &p, int key)
{
    if (void *state = stateOf(key)) gameFn<void (*)(void *, const Pos *, void *)>(SET_BLOCK)(level,&p,state);
}
static void releaseStack(Shared &s)
{
    if (!s.ctrl) return;
    if (__atomic_fetch_sub(&field<int>(s.ctrl,4),1,__ATOMIC_ACQ_REL) == 1) {
        method<void (*)(void *)>(s.ctrl,0)(s.ctrl);
        if (__atomic_fetch_sub(&field<int>(s.ctrl,8),1,__ATOMIC_ACQ_REL) == 1) method<void (*)(void *)>(s.ctrl,1)(s.ctrl);
    }
    s = {nullptr,nullptr,{0,0}};
}
static void makeStack(Shared *out, int item, int count, int aux)
{
    alignas(8) unsigned char raw[STACK_SIZE];
    sceClibMemset(raw,0,sizeof raw);
    gameFn<void *(*)(void *, void *, int, int)>(STACK_CTOR)(raw,itemById(item),count,aux);
    gameFn<void (*)(Shared *, void *)>(STACK_COPY)(out,raw);
}
static void drop(void *level, const Pos &p, int item, int aux, int count)
{
    if (count <= 0 || !itemById(item)) return;
    Shared stack = {nullptr,nullptr,{0,0}};
    makeStack(&stack,item,count,aux);
    gameFn<void (*)(void *, const Pos *, Shared *)>(POP_RESOURCE)(level,&p,&stack);
    releaseStack(stack);
}
static void soundAt(void *level, const Pos &p, uint32_t event, float volume, float pitch)
{
    Shared nobody = {nullptr,nullptr,{0,0}};
    if (void *sound = *static_cast<void **>(gameData(event)))
        method<void (*)(void *, Shared *, const Pos *, void *, float, float, float, int)>(level,LEVEL_PLAY_SOUND)(level,&nobody,&p,sound,volume,pitch,16.0f,4);
}
static void tell(void *player, const char *text)
{
    char16_t wide[160];
    int n = 0;
    for (; n < 159 && text[n]; ++n) wide[n] = char16_t((unsigned char)text[n]);
    wide[n] = 0;
    GameString s(wide);
    method<void (*)(void *, int, int *, unsigned, GameWString *, unsigned)>(player,PLAYER_CHAT)(player,0,nullptr,0,&s.s,1);
}
} // namespace beyond
