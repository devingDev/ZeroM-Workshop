// The game side of the terrain skipping (EU 1.84), rules in terrain.h.
// LevelRenderer::cull 0x817C2668 marks the 16-block sections inside the camera's view, once per frame on
// the game thread. The game draws buried ones too. This takes their mark away again.
// LevelRenderer::setDirty 0x817C244C sees every block change, new chunk and light change before it is drawn.
extern "C" {
#include <psp2/kernel/clib.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include "game_module.h"
#include <taihen.h>
#include "hooks.h"
#include "rain_view_api.h"
#include "log.h"
void *getService(const char *name);
extern uint32_t zeromGameText;
}
#include "player.h"
#include "terrain.h"
#include "terrain_api.h"
#include "sight_api.h"
#include "land_reader.h"

namespace {
using namespace terrain;
using namespace land_reader;
struct Section { void *chunk; int id; uint8_t visible, pad[3]; float box[6]; int x, y, z; };     // x, y, z = the middle
static_assert(sizeof(Section) == 0x30, "the game steps 0x30");

const unsigned MINECRAFT = 0xCC, MC_PLAYER = 0x34, PLAYER_LEVEL = 0xFC, PLAYER_DIM = 0x248, PLAYER_NUMBER = 0x9A8,
               SECTIONS = 0x8C, SECTION_COUNT = 0x90;
const int GET_EYE_HEIGHT = 201;
const int RECHECK = 10, RECHECK_CELLS = (2 * RECHECK + 1) * (2 * RECHECK + 1), RECHECKS = 8;   // chunks each way, per frame
const int REREAD_EVERY = 8;     // frames between two reads of changed chunks: flickering light must not cost a frame

Land land;
tai_hook_ref_t *cullRef, *dirtyRef;
int forced = -1, fresh = 1;
void *lastLevel;
unsigned frame, recheck;
struct { unsigned view, skipped, unseen, reason, reads, readUs, frames, us, worstUs; } stats;
enum { WORKING, SWITCHED_OFF, NOT_OVERWORLD, UNDER_ROOF, IN_A_PIT };

bool enabled()
{
    const int f = __atomic_load_n(&forced, __ATOMIC_RELAXED);
    if (f >= 0) return f;
    static const bool *setting;
    if (!setting) setting = static_cast<const bool *>(getService("extras.terrain.v1"));
    return setting && __atomic_load_n(setting, __ATOMIC_RELAXED);
}
unsigned nowUs() { return sceKernelGetProcessTimeLow(); }
int ifloor(double v) { int i = (int)v; return v < 0 && (double)i != v ? i - 1 : i; }

struct Reader : Blocks {
    int reads, rereads;

    Reader(void *l, void *c, int r, int again) : Blocks{l, c}, reads(r), rereads(again) {}
    int top(void *c, int x, int z, int down)
    {
        Pos p = {x, vslot<int (*)(void *, int, int)>(c, CHUNK_HEIGHT)(c, x & 15, z & 15), z};
        while (p.y > down && !solid(c, p)) --p.y;
        return p.y;
    }
    const Ground *operator()(int cx, int cz)
    {
        const int i = Land::index(cx, cz);
        if (i < 0) return nullptr;
        if (!land.settled(i)) {
            int &budget = land.ground[i].low == UNKNOWN ? reads : rereads;
            if (budget <= 0) return nullptr;
            --budget;
            const unsigned start = nowUs();
            void *c = chunk(cx, cz);
            if (c) land.read(i, [&](int x, int z) { return top(c, cx * 16 + x, cz * 16 + z, 0); });
            else land.read(i, [](int, int) { return (int)MISSING; });
            stats.readUs += nowUs() - start;
            ++stats.reads;
        }
        return land.ground[i].low < 0 || !land.settled(i) ? nullptr : &land.ground[i];
    }
};

// Keeps the heights of the ground up to date. Returns whether land under solid ground may be left out from here.
bool prepare(void *player, void *level, Reader &need, const Eye &eye)
{
    if (field<int>(player, PLAYER_DIM) != 0) { stats.reason = NOT_OVERWORLD; return false; }
    if (__atomic_exchange_n(&fresh, 0, __ATOMIC_ACQ_REL) || level != lastLevel) {
        land.clear();
        lastLevel = level;
        stats.reads = stats.readUs = 0;
    }
    const int ex = ifloor(eye.x), ey = ifloor(eye.y), ez = ifloor(eye.z), cx = ex >> 4, cz = ez >> 4;

    // Chunks come and go around the player. Look at a few each frame.
    for (int k = 0; k < RECHECKS; ++k, ++recheck) {
        const int n = recheck % RECHECK_CELLS, x = cx + n % (2 * RECHECK + 1) - RECHECK, z = cz + n / (2 * RECHECK + 1) - RECHECK;
        const int i = Land::index(x, z);
        if (i < 0 || !land.settled(i)) continue;
        if ((need.chunk(x, z) != nullptr) != (land.ground[i].low != MISSING)) land.ground[i].fill(UNKNOWN);
    }
    void *here = need.chunk(cx, cz);
    if (!here || need.top(here, ex, ez, ey) > ey) { stats.reason = UNDER_ROOF; return false; }
    if (land.sunk(eye, cx, cz, need)) { stats.reason = IN_A_PIT; return false; }
    stats.reason = WORKING;
    return true;
}

void skip(void *renderer, void *culler)
{
    stats.view = stats.skipped = stats.unseen = 0;
    sight_rest();
    if (!enabled()) { stats.reason = SWITCHED_OFF; fresh = 1; return; }
    void *mc = field<void *>(renderer, MINECRAFT), *player = mc ? field<void *>(mc, MC_PLAYER) : nullptr;
    void *level = player ? field<void *>(player, PLAYER_LEVEL) : nullptr, *cache = level ? field<void *>(level, LEVEL_CHUNKS) : nullptr;
    if (!cache) return;
    ++frame;
    Reader need(level, cache, 1, frame % REREAD_EVERY == 0);
    Player *p = static_cast<Player *>(player);
    const Eye eye = {p->getX(), p->getY() + 1.62, p->getZ()};
    const bool ground = prepare(player, level, need, eye);
    // The camera between two ticks: the culler has the place of the feet.
    const double *feet = &field<double>(culler, 8);
    const bool sight = sight_look(player, level, field<int>(player, PLAYER_DIM), feet[0], feet[1] + vslot<float (*)(void *)>(player, GET_EYE_HEIGHT)(player), feet[2]);
    if (!ground && !sight) return;
    const int who = field<int>(player, PLAYER_NUMBER);
    Section *s = field<Section *>(renderer, SECTIONS + who * 8);
    for (int n = field<int>(renderer, SECTION_COUNT + who * 8); s && n > 0; --n, ++s) {
        if (!s->visible) continue;
        ++stats.view;
        if (sight && !sight_sees(s->x >> 4, s->y >> 4, s->z >> 4)) ++stats.unseen;
        else if (ground && land.buried(eye, s->x - 8, s->y - 8, s->z - 8, need)) ++stats.skipped;
        else continue;
        s->visible = 0;
    }
}

extern "C" void cullHook(void *renderer, void *culler)
{
    TAI_NEXT(cullHook, *cullRef, renderer, culler);
    rain_view_look(culler);
    const unsigned start = nowUs();
    skip(renderer, culler);
    const unsigned us = nowUs() - start;
    ++stats.frames;
    stats.us += us;
    if (us > stats.worstUs) stats.worstUs = us;
}
extern "C" void dirtyHook(void *renderer, int x0, int y0, int z0, int x1, int y1, int z1, void *level)
{
    land.changed(x0, z0, x1, y1, z1);
    sight_changed(x0, y0, z0, x1, y1, z1);
    TAI_NEXT(dirtyHook, *dirtyRef, renderer, x0, y0, z0, x1, y1, z1, level);
}
} // namespace

// Chunk::setPos makes each section's box from the doubles -6 and 22: 6 blocks more on every side, as old Java versions
// did. The box decides whether a section is in view and which sides of its blocks can be seen, so a third of the land's
// geometry was drawn for nothing. -1 and 17 are enough for everything that sticks out of a block.
static void tightBoxes()
{
    static const uint8_t game[] = {0xB9, 0xEE, 0x08, 0x2B, 0xB3, 0xEE, 0x06, 0x5B};     // vmov.f64 d2, #-6; vmov.f64 d5, #22
    static const uint8_t ours[] = {0xBF, 0xEE, 0x00, 0x2B, 0xB3, 0xEE, 0x01, 0x5B};     // vmov.f64 d2, #-1; vmov.f64 d5, #17
    tai_module_info_t info;
    info.size = sizeof info;
    if (taiGetModuleInfo(game_module(), &info) < 0) return;
    const bool known = !sceClibMemcmp(reinterpret_cast<const char *>(zeromGameText + 0x728830), reinterpret_cast<const char *>(game), sizeof game);
    if (!known || taiInjectData(info.modid, 0, 0x728830, ours, sizeof ours) < 0) logInfo("terrain: section boxes left as they are");
}

extern "C" void terrain_hooks(void)
{
    land.clear();
    tightBoxes();
    sight_hooks();
    dirtyRef = add_taiHookFunctionOffset(0x007C244C, (const void *)dirtyHook);
    cullRef = dirtyRef ? add_taiHookFunctionOffset(0x007C2668, (const void *)cullHook) : nullptr;
}
extern "C" void terrain_leave(void)
{
    __atomic_store_n(&fresh, 1, __ATOMIC_RELEASE);
    sight_leave();
}

extern "C" int terrain_command(const char *arg, char *out, int cap)
{
    static const char *const why[] = {"skipping", "off", "not in the Overworld", "under a roof", "in a pit"};
    const int want = !sceClibStrcmp(arg, "on") ? 1 : !sceClibStrcmp(arg, "off") ? 0 : !sceClibStrcmp(arg, "auto") ? -1 : 2;
    if (want == 2) return -1;
    __atomic_store_n(&forced, want, __ATOMIC_RELAXED);
    sceKernelDelayThread(300 * 1000);
    stats.frames = stats.us = stats.worstUs = 0;
    sceKernelDelayThread(500 * 1000);
    int n = sceClibSnprintf(out, cap, "terrain %s: %s, %u of %u sections left out and %u out of sight, %u chunk reads of %u us, "
                            "%u us per frame, worst %u\n", arg, why[stats.reason], stats.skipped, stats.view, stats.unseen, stats.reads,
                           stats.reads ? stats.readUs / stats.reads : 0, stats.frames ? stats.us / stats.frames : 0,
                            stats.worstUs);
    if (n < cap) n += sight_report(out + n, cap - n);
    return n;
}
