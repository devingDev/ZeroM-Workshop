// v1.84 local Survival. Work only on the server thread, with one queued
// job at a time. Every extra log uses the same game mode method as the
// original cut, including MayDestroy, loot, tool wear and block updates.
#include "../../common/include/fruit_trees.h"
#include "tree_felling.h"

namespace tree {
using zitems::field;
using zitems::gameFn;

static const uint32_t DESTROY_BLOCK = 0x8185A1AE; // ServerPlayerGameMode::destroyBlock
static const uint32_t LEVEL_STATE = 0x8126A50A, CHUNK_SOURCE = 0x81279536;
static const uint32_t SURVIVAL = 0x81DA5908;     // GameType::SURVIVAL
static void *destroyRef;
static int destroyBlock(void *mode, const Pos *p);

// Keep identity only. Get a fresh stack from the current player's own
// inventory every time, including between cuts within a tick.
struct Hand {
    void *stack, *control, *item;
    int slot;

    bool selected(void *player)
    {
        void *inv = field<void *>(player,0x60C);
        if (!inv) return false;
        slot = field<int>(inv,0x80);
        auto *items = field<GameSharedPtr<void> *>(inv,4);
        if (unsigned(slot) >= 9 || !items) return false;
        stack = items[slot].ptr;
        control = items[slot].ctrl;
        if (!stack || field<int>(stack,8) != 1) return false;
        item = field<void *>(stack,0x10);
        return item != nullptr;
    }

    bool matches(void *player) const
    {
        Hand current;
        return current.selected(player) && current.slot == slot && current.stack == stack &&
               current.control == control && current.item == item;
    }
};

// Shared with vein mining. One local player in Survival, on the server.
static bool soloSurvival(ServerPlayer *player, Level *level, void *mode)
{
    if (!player || zm->Server != player || player->GetGameMode() != mode ||
        player->getLevel() != level || !level) return false;
    void *survival = *static_cast<void **>(zitems::gameData(SURVIVAL));
    if (!survival || field<void *>(mode,8) != survival || field<void *>(mode,0xC) != level ||
        field<void *>(mode,0x10) != player || field<uint8_t>(level,0x170)) return false;
    return level->players().size() == 1 && level->players()[0] == player &&
           player->isAlive() && !player->isSleeping();
}

struct Job {
    Plan plan;
    Hand hand;
    ServerPlayer *player;
    Level *level;
    void *mode;
    uint32_t tick;
    bool queued;

    bool active() const
    {
        return featureEnabled(F_TREE) && soloSurvival(player,level,mode) && !player->isSneaking();
    }
};
static Job job;

// Call the remainder of the hook chain directly. Do not begin another
// survey for a block that is already part of one.
static bool nativeDestroy(void *mode, const Pos &p)
{
    return ZEROM_NEXT(destroyBlock,destroyRef,mode,&p) != 0;
}

struct Blocks {
    Level *level;
    void *source;
    unsigned loaded;

    explicit Blocks(Level *l) : level(l), source(gameFn<void *(*)(Level *)>(CHUNK_SOURCE)(l)), loaded(0) {}

    void *state(const Pos &p) { return gameFn<void *(*)(Level *,const Pos *)>(LEVEL_STATE)(level,&p); }

    int read(const Pos &p)
    {
        if (!source || p.y < 0 || p.y > 255) return -1;
        // The survey and its one-block halo fit in 15x15, touching at
        // most two chunks on each axis. Check each only once this tick.
        static_assert(WIDTH + 2 <= 16, "chunk cache covers the full survey");
        int x = p.x >> 4, z = p.z >> 4;
        unsigned bit = 1u << ((x & 1) + 2 * (z & 1));
        if (!(loaded & bit)) {
            auto hasChunk = reinterpret_cast<bool (*)(void *,int,int)>((*static_cast<void ***>(source))[9]);
            if (!hasChunk(source,x,z)) return -1;
            loaded |= bit;
        }
        void *block = state(p);
        return block ? fruits::asGame(wsids::localState(field<int>(block,8))) : -1;      // fruit trees fall like the game's
    }
};

struct World : Blocks {
    explicit World(Level *l) : Blocks(l) {}

    // A Tinkers' axe that wears out stays in the hand. It must not go on for nothing.
    bool equipped() const
    {
        if (!featureEnabled(F_TREE) || !job.hand.matches(job.player)) return false;
        const int limit = field<int>(job.hand.item,zitems::ITEM_MAX_DAMAGE);
        return limit <= 0 || field<int>(job.hand.stack,0x1C) < limit;
    }

    bool cut(const Pos &p) { return nativeDestroy(job.mode,p); }
};

static Result step()
{
    if (!job.active() || !job.hand.matches(job.player)) return Interrupted;
    uint32_t tick = field<uint32_t>(job.mode,0x28); // ServerPlayerGameMode::tick
    if (tick - job.tick > 2) return Interrupted;
    job.tick = tick;
    const Pos &r = job.plan.root;
    double x = job.player->getX() - r.x - 0.5, y = job.player->getY() - r.y - 0.5;
    double z = job.player->getZ() - r.z - 0.5;
    if (!(x*x + y*y + z*z <= 64.0)) return Interrupted;
    World world(job.level);
    int key = world.read(r);
    if (key < 0) return Unloaded;
    if (key != 0 && (key >> 4) != 8 && (key >> 4) != 9) return Interrupted;
    return job.plan.advance(world);
}

static void continueJob(void *)
{
    Result result = step();
    if (result == Pending && zm->runOnServerTick(continueJob,nullptr) == 0) return;
    job.queued = false;
    const Pos &r = job.plan.root;
    LOG("Tree at %d %d %d: %d/%d logs, result %d",r.x,r.y,r.z,job.plan.next,job.plan.count,int(result));
}

static bool prepare(void *mode, const Pos *p)
{
    if (job.queued || !featureEnabled(F_TREE) || !mode || !p || p->y < 1 || p->y > 253 ||
        !zm->Server || field<void *>(mode,0x10) != zm->Server)
        return false;
    job.player = static_cast<ServerPlayer *>(zm->Server);
    if (!job.hand.selected(job.player) || !axe(zitems::itemIdOf(job.hand.item))) return false;
    job.mode = mode;
    job.level = job.player->getLevel();
    if (!job.active()) return false;
    World world(job.level);
    int key = world.read(*p);
    if (!rootLog(key) || !soil(world.read({p->x,p->y-1,p->z}))) return false;
    job.tick = field<uint32_t>(mode,0x28);
    job.plan.start(*p,key);
    return true;
}

} // namespace tree

#include "vein.inc"

namespace tree {
static int destroyBlock(void *mode, const Pos *p)
{
    bool candidate = prepare(mode,p);
    bool ore = !candidate && vein::prepare(mode,p);
    if (ore) vein::job.queued = true;
    if (candidate) job.queued = true;
    int result;
    {
        vein::Gather here(ore);
        result = ZEROM_NEXT(destroyBlock,destroyRef,mode,p);
    }
    if (candidate)
        job.queued = result && zm->runOnServerTick(continueJob,nullptr) == 0;
    if (ore) vein::finish(result != 0);
    return result;
}

static bool install()
{
    zitems::init(zm);
    if (!zm->runOnServerTick) return false;
    destroyRef = zm->hookGameFunction(DESTROY_BLOCK,(const void *)destroyBlock);
    return destroyRef != nullptr;
}
} // namespace tree
