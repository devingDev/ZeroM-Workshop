// Hold D-pad Down and mine an ore. Shares the tree feller's hook, hand check and chunk
// reads. Every extra block is a normal survival harvest by the same player.
#include "vein_mining.h"

namespace vein {
using zitems::field;
using zitems::gameFn;

static const uint32_t CAN_DESTROY = 0x813353B8;  // Player::canDestroy(const BlockState *)
struct Job {
    Plan plan;
    tree::Hand hand;
    ServerPlayer *player;
    Level *level;
    void *mode;
    uint32_t tick;
    bool queued;
};
static Job job;

// While one block of a vein is harvested, its items and XP land at the player's feet.
struct Gather {
    static bool on;
    static Pos feet;
    static const void *in;
    static int down(double v) { int i = int(v); return v < i ? i - 1 : i; }

    explicit Gather(bool wanted)
    {
        if (wanted) start(job.player,job.level);
    }
    Gather(ServerPlayer *player, const void *level) { start(player,level); }
    static void start(ServerPlayer *player, const void *level)
    {
        feet = {down(player->getX()),down(player->getY() + 0.2),down(player->getZ())};
        in = level;
        on = true;
    }
    ~Gather() { on = false; }
};
bool Gather::on;
Pos Gather::feet;
const void *Gather::in;
static const Pos *landing(const void *level, const Pos *p)
{
    return Gather::on && level == Gather::in ? &Gather::feet : p;
}

// The button itself, not the sneak state. Sneak is a toggle and may be left
// on by accident. Letting go stops the vein.
static bool held()
{
    return zm->apiVersion >= 7 && zm->getButtons && (zm->getButtons() & SCE_CTRL_DOWN);
}

struct World : tree::Blocks {
    explicit World(Level *l) : tree::Blocks(l) {}

    // Keep the last use of a tool. Zero maximum damage never wears out.
    bool ready() const
    {
        if (!held() || !job.hand.matches(job.player)) return false;
        int limit = field<int>(job.hand.item,zitems::ITEM_MAX_DAMAGE);
        return limit <= 0 || field<int>(job.hand.stack,0x1C) < limit;
    }
    bool harvests(const Pos &p)
    {
        void *block = read(p) > 0 ? state(p) : nullptr;
        return block && gameFn<bool (*)(void *,void *)>(CAN_DESTROY)(job.player,block);
    }
    bool cut(const Pos &p)
    {
        if (!harvests(p)) return false;
        Gather here(true);
        return tree::nativeDestroy(job.mode,p);
    }
};

static bool active()
{
    return featureEnabled(F_VEIN) && held() && tree::soloSurvival(job.player,job.level,job.mode);
}

static Result step()
{
    if (!active() || !job.hand.matches(job.player)) return tree::Interrupted;
    uint32_t tick = field<uint32_t>(job.mode,0x28);
    if (tick - job.tick > 2) return tree::Interrupted;
    job.tick = tick;
    const Pos &r = job.plan.root;
    double x = job.player->getX() - r.x - 0.5, y = job.player->getY() - r.y - 0.5;
    double z = job.player->getZ() - r.z - 0.5;
    if (!(x*x + y*y + z*z <= 64.0)) return tree::Interrupted;
    World world(job.level);
    return job.plan.advance(world);
}

static void continueJob(void *)
{
    Result result = step();
    if (result == tree::Pending && zm->runOnServerTick(continueJob,nullptr) == 0) return;
    job.queued = false;
    const Pos &r = job.plan.root;
    LOG("Vein at %d %d %d: %d/%d ores, result %d",r.x,r.y,r.z,job.plan.next,job.plan.count,int(result));
}

static bool prepare(void *mode, const Pos *p)
{
    if (job.queued || !featureEnabled(F_VEIN) || !mode || !p || p->y < 0 || p->y > 255 ||
        !zm->Server || field<void *>(mode,0x10) != zm->Server) return false;
    job.player = static_cast<ServerPlayer *>(zm->Server);
    if (!held() || !job.hand.selected(job.player)) return false;
    job.mode = mode;
    job.level = job.player->getLevel();
    if (!active()) return false;
    World world(job.level);
    int key = world.read(*p);
    if (key <= 0 || !kind(key) || !world.harvests(*p)) return false;
    job.tick = field<uint32_t>(mode,0x28);
    job.plan.start(*p,key);
    return true;
}

static void finish(bool mined)
{
    job.queued = mined && zm->runOnServerTick(continueJob,nullptr) == 0;
}
} // namespace vein
