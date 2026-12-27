// A bed by day: lie down, wake up in the evening. A bed is also a sleeping bag: sneak and use it with an empty hand to
// take it along. EU 1.84. The game refuses a bed in daylight, so the clock moves to dusk first and the game then does
// its own sleep, with its own checks for monsters and distance. ServerLevel::tick 0x8183ED24 sets the next morning.
#include "nap.h"

namespace nap {
using zitems::field;
using tree::Pos;
static const uint32_t BED_USE = 0x810298EE;       // BedBlock::use
static const int HOME = 0x6FC, PLAYERS = 0xB4;    // Player: BlockPos * of the bed to respawn at
static void *useRef;
struct Home {
    bool set;
    Pos at;
    bool operator==(const Home &o) const { return set == o.set && (!set || (at.x == o.at.x && at.y == o.at.y && at.z == o.at.z)); }
};
static struct {
    ServerPlayer *player;
    Level *level;
    void *block, *state, *side;
    Pos bed;
    Times times;
    Home home;
    int wait, slept;
    bool alwaysDay;
} job;
static struct { ServerPlayer *player; Home now, before; } homes;

static Home homeOf(ServerPlayer *player)
{
    const Pos *p = field<const Pos *>(player,HOME);
    return p ? Home{true,*p} : Home{false,{0,0,0}};
}
static void setHome(ServerPlayer *player, const Home &h)
{
    Pos *&p = field<Pos *>(player,HOME);
    if (p && h.set) *p = h.at;
    else if (p) p = nullptr;      // twelve bytes stay behind. The game made them, and it does the same
}
static bool clock(int64_t &now)
{
    void *data = daylight::overworldData(zm->gameTextBase,zm->gameDataBase);
    if (!data) return false;
    now = daylight::dayTime(data);
    return true;
}
static void moveClock(int64_t to) { daylight::moveTo(zm->gameTextBase,zm->gameDataBase,to); }

static bool emptyHand(ServerPlayer *player)
{
    void *inv = field<void *>(player,0x60C);
    auto *items = inv ? field<GameSharedPtr<void> *>(inv,4) : nullptr;
    int slot = inv ? field<int>(inv,0x80) : -1;
    if (!items || unsigned(slot) >= 9) return false;
    void *stack = items[slot].ptr;
    return !stack || !field<void *>(stack,0x10) || field<int>(stack,8) <= 0;
}
static int apart(int a, int b) { return a < b ? b-a : a-b; }

// Back into the bag. A bed that was home gives the home before it back.
static void pickUp(ServerPlayer *player, Level *level, const Pos &at)
{
    const Home &h = homes.now;
    const bool wasHome = homes.player == player && h.set && h.at.y == at.y && apart(h.at.x,at.x) + apart(h.at.z,at.z) <= 1;
    bool done;
    {
        vein::Gather here(player,level);
        done = tree::nativeDestroy(player->GetGameMode(),at);
    }
    if (done && wasHome) {
        setHome(player,homes.before);
        homes.now = homes.before;
    }
}

static bool use(void *self, void *level, const Pos *pos, void *state, void **who, int hand, void *side,
                float x, float y, float z, bool soundOnly)
{
    auto *player = who ? static_cast<ServerPlayer *>(*who) : nullptr;
    if (!soundOnly && pos && player && alwaysDay::localOverworld(player) && player->getLevel() == level &&
        player->isAlive() && !player->isSleeping()) {
        if (player->isSneaking() && emptyHand(player) && tree::destroyRef) {
            pickUp(player,static_cast<Level *>(level),*pos);
            return true;
        }
        int64_t now;
        if (job.player) return true;                 // already lying down
        if (clock(now) && !dark(now) && player->getLevel()->players().size() == 1) {
            job = {player,player->getLevel(),self,state,side,*pos,from(now),homeOf(player),3,0,featureEnabled(F_ALWAYS_DAY)};
            if (job.alwaysDay) setFeature(F_ALWAYS_DAY,false);
            moveClock(job.times.dusk());
            return true;
        }
    }
    return ZEROM_NEXT(use,useRef,self,level,pos,state,who,hand,side,x,y,z,soundOnly);
}

static void finish(bool rested, int64_t to)
{
    moveClock(to);
    setHome(job.player,job.home);                    // only a night in a bed makes it home
    if (job.alwaysDay) {
        if (rested) alwaysDay::queueSave();
        else setFeature(F_ALWAYS_DAY,true);
    }
    LOG("nap: %s after %d ticks",rested ? "evening" : "ended early",job.slept);
    job = {};
}
static void tick(void *owner)                        // server thread, every tick of the local player
{
    auto *player = static_cast<ServerPlayer *>(owner);
    if (!player || player != zm->Server) return;
    if (!job.player) {
        const Home h = homeOf(player);
        if (homes.player != player) homes = {player,h,h};
        else if (!(h == homes.now)) homes = {player,h,homes.now};
        return;
    }
    if (player != job.player || player->getLevel() != job.level) {
        job = {};                                    // another world: its clock is not ours to touch
        return;
    }
    int64_t now = 0;
    if (!clock(now)) return;
    if (job.wait) {
        if (--job.wait) return;                      // the level needs a tick to notice the dusk
        void **who = field<void **>(job.level,PLAYERS);
        if (who && *who == player && player->isAlive())
            ZEROM_NEXT(use,useRef,job.block,job.level,&job.bed,job.state,who,0,job.side,0.5f,0.5f,0.5f,false);
        if (!player->isSleeping()) finish(false,job.times.before);   // the game said why
        return;
    }
    if (player->isSleeping()) ++job.slept;
    else finish(job.times.rested(now,job.slept),job.times.after(now,job.slept));
}
static bool install()
{
    useRef = zm->hookGameFunction(BED_USE,(const void *)use);
    return useRef != nullptr;
}
} // namespace nap

namespace alwaysDay { static void napTick(void *owner) { harvest::ready(); nap::tick(owner); hands::tick(owner); if (!hands::busy()) refill::tick(owner); } }
