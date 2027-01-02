// Use a ripe crop to harvest it and plant it again. EU 1.84. Block::use only returns false and is too short to hook,
// so the six crop blocks get their own copy of their table, given back before the mod unloads.
namespace harvest {
using zitems::field;
using zitems::gameFn;
using tree::Pos;
static const uint32_t SET_BLOCK = 0x812697AE;     // Level::setBlockAndUpdate
static const uint32_t LEVEL_EVENT = 0x8126950C;   // Level::levelEvent(shared player to leave out, type, pos, data)
static const uint32_t STATE_ID = 0x8105ECA4;      // Block::getId(state), as effects and packets want it
static const uint32_t STATE_TABLE = 0x81DB83D4, PROMPT = 0x11D66E3A;   // IDS_TOOLTIPS_HARVEST
typedef bool (*Use)(void *, void *, const Pos *, void *, void **, int, void *, float, float, float, bool);
typedef uint32_t (*Prompt)(void *, void *);
static struct { void *block; void **own, **game; } blocks[BLOCKS];
static bool installed;
static const ZeroMCrops *plants;

static void *stateOf(int key) { return (*static_cast<void ***>(zitems::gameData(STATE_TABLE)))[wsids::gameState(key) + 1]; }
static void **gameTable(void *block)
{
    for (auto &b : blocks) if (b.block == block) return b.game;
    return *static_cast<void ***>(block);
}

struct World : tree::Blocks {
    ServerPlayer *player;
    World(Level *l, ServerPlayer *p) : tree::Blocks(l), player(p) {}
    bool shared(const Pos &p,int key)
    {
        if (!plants) return false;
        int state = wsids::gameState(key);
        return zgrow::canPick(plants->byState(state),state) && plants->pick(level,&p,player) != 0;
    }
    bool cut(const Pos &p, const Crop &crop)
    {
        const int look = gameFn<int (*)(void *)>(STATE_ID)(state(p));
        vein::Gather here(player,level);
        vein::spare = {crop.seed,crop.aux,true};           // the first seed goes back into the ground
        const bool done = tree::nativeDestroy(player->GetGameMode(),p);
        vein::spare.wanted = false;
        // The game leaves this effect to the console of whoever breaks a block, which did not break it.
        void *nobody[2] = {nullptr,nullptr};
        if (done) gameFn<void (*)(void *,void **,int,const Pos *,int)>(LEVEL_EVENT)(level,nobody,2001,&p,look);
        return done;
    }
    void plant(const Pos &p, int key)
    {
        if (void *state = stateOf(key)) gameFn<void (*)(void *,const Pos *,void *)>(SET_BLOCK)(level,&p,state);
    }
};

static int heldItem(ServerPlayer *player)
{
    void *inv = field<void *>(player,0x60C);
    auto *items = inv ? field<GameSharedPtr<void> *>(inv,4) : nullptr;
    const int slot = inv ? field<int>(inv,0x80) : -1;
    void *stack = items && unsigned(slot) < 9 ? items[slot].ptr : nullptr;
    void *item = stack && field<int>(stack,8) > 0 ? field<void *>(stack,0x10) : nullptr;
    return item ? zitems::itemIdOf(item) : 0;
}

static int enabled() { return featureEnabled(F_HARVEST); }
static int group(void *level,const void *pos,void *who)
{
    auto *player = static_cast<ServerPlayer *>(who);
    if (!player || !pos || player->getLevel() != level || !player->isAlive() || !enabled()) return 0;
    World world(static_cast<Level *>(level),player);
    return take(world,*static_cast<const Pos *>(pos),hoe(heldItem(player)));
}
static void connect()
{
    plants = static_cast<const ZeroMCrops *>(zm->getService ? zm->getService(ZEROM_CROPS_SERVICE) : nullptr);
    if (!plants || plants->version != 1 || plants->bytes < sizeof(*plants) ||
        plants->onHarvest(enabled,group)) plants = nullptr;
}
static bool use(void *self, void *level, const Pos *pos, void *state, void **who, int hand, void *side,
                float x, float y, float z, bool soundOnly)
{
    if (!featureEnabled(F_HARVEST) || !level || !pos || !state || !ripe(wsids::localState(field<int>(state,8))))
        return reinterpret_cast<Use>(gameTable(self)[USE_SLOT])(self,level,pos,state,who,hand,side,x,y,z,soundOnly);
    auto *player = who ? static_cast<ServerPlayer *>(*who) : nullptr;
    if (soundOnly || field<uint8_t>(level,0x170)) return true;      // the display side only swings the arm
    const int n = group(level,pos,player);
    LOG("harvest at %d %d %d: %d",pos->x,pos->y,pos->z,n);
    return n > 0;
}
static uint32_t prompt(void *self, void *look)       // the text beside L at the bottom of the screen
{
    void *state = look ? field<void *>(look,0x1C) : nullptr;
    if (featureEnabled(F_HARVEST) && state && field<int>(look,0x2C) != 2 && ripe(wsids::localState(field<int>(state,8)))) return PROMPT;
    return reinterpret_cast<Prompt>(gameTable(self)[PROMPT_SLOT])(self,look);
}

static void uninstall(void *)
{
    for (auto &b : blocks) if (b.block) *static_cast<void ***>(b.block) = b.game;
}
// From the first server tick: the game has made its blocks by then.
static void ready()
{
    if (installed || !tree::destroyRef || zm->apiVersion < 8 || !zm->onUnload) return;
    installed = true;
    if (zm->onUnload(uninstall,nullptr) != 0) return;
    int n = 0;
    for (int i = 0; i < BLOCKS; ++i) {
        void *state = stateOf(blockAt(i) << 4);
        void *block = state ? reinterpret_cast<void *(*)(void *)>((*static_cast<void ***>(state))[0xB8/4])(state) : nullptr;
        if (!block) continue;
        void **game = *static_cast<void ***>(block);
        void **own = zitems::copyVtable(game,TABLE);
        if (!own) continue;
        own[USE_SLOT] = reinterpret_cast<void *>(use);
        own[PROMPT_SLOT] = reinterpret_cast<void *>(prompt);
        blocks[i] = {block,own,game};
        __atomic_store_n(static_cast<void ***>(block),own,__ATOMIC_RELEASE);
        ++n;
    }
    LOG("harvest: %d of %d crop blocks",n,int(BLOCKS));
}
} // namespace harvest
