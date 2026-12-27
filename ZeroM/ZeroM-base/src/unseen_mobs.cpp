// Mobs, chests and signs outside the view or behind walls (sight.h) cost less (EU 1.84). At night about 60 live around the player and a handful can be seen.
// 1. LevelRenderer::renderEntities 0x817BC2F0 copies the list of all entities, sorts it by distance and asks every one
//    whether it can be seen (about 15 us each). Mobs that are clearly outside the view leave the copy at once.
// 2. The display side ticks every mob 20 times a second for its movement and animation (about 90 us each). One that was
//    outside the view in the last frame does so every second time, or every fourth beyond 24 blocks.
// 3. Chests, signs, heads, banners and other blocks with a drawing of their own (TileEntityRenderDispatcher::render
//    0x816D724A, about 34 us each) were drawn within 64 blocks in every direction. Now only those in view.
// The server has its own mobs and never rests: behaviour, damage, drops and farms stay the same.
#include <psp2/kernel/clib.h>
#include <psp2/kernel/threadmgr.h>
#include "unseen_mobs.h"
extern "C" {
#include "hooks.h"
#include "unseen_mobs_api.h"
#include "sight_api.h"
}

namespace {
struct Shared { void *ptr, *ctrl, *extra; };
struct Vector { void *proxy; Shared *first, *last, *end; };
struct Box { double v[6]; };
enum { ENTITY_LEVEL = 0xFC, ENTITY_X = 0x118, ENTITY_BOX = 0x158, ENTITY_NO_CULLING = 0x238, MOB = 0xD000000,
       RENDERER_MINECRAFT = 0xCC, MC_PLAYER = 0x34 };
const double BLOCK_RANGE = 4096;       // the ordinary 64 blocks, squared. Beacons and gateways say more: seen from afar
const double MARGIN = 2, WIDEST = 3;   // blocks. Dragons and ghasts stay as they are.

unseen::List list;
tai_hook_ref_t *entitiesOfRef, *tickRef, *blockRef;
void *culling, *level, *self;
double eye[3];
volatile bool off;
unsigned turn;
struct { unsigned frames, listed, left, ticks, rested, blocks, blocksLeft, walls; } stats;

template<class T> T &at(void *p, unsigned o) { return *reinterpret_cast<T *>(static_cast<char *>(p) + o); }
template<class F> F slot(void *obj, unsigned offset) { return at<F>(at<void *>(obj, 0), offset); }

void release(void *c)
{
    if (c && __atomic_fetch_sub(&at<int>(c, 4), 1, __ATOMIC_ACQ_REL) == 1) {
        slot<void (*)(void *)>(c, 0)(c);
        if (__atomic_fetch_sub(&at<int>(c, 8), 1, __ATOMIC_ACQ_REL) == 1) slot<void (*)(void *)>(c, 4)(c);
    }
}
bool outside(void *e)
{
    if ((uint32_t(slot<uint64_t (*)(void *)>(e, 0x30)(e)) & MOB) != MOB || at<uint8_t>(e, ENTITY_NO_CULLING)) return false;
    const Box *b = at<const Box *>(e, ENTITY_BOX);
    if (!b || b->v[3] - b->v[0] > WIDEST) return false;
    Box wide;
    for (int i = 0; i < 3; ++i) wide.v[i] = b->v[i] - MARGIN, wide.v[i + 3] = b->v[i + 3] + MARGIN;
    if (slot<int (*)(void *, const Box *)>(culling, 8)(culling, &wide)) {
        if (sight_sees_box(wide.v) || slot<int (*)(void *)>(e, 0x230)(e) & 0xFF) return false;     // isGlowing: seen through walls
        ++stats.walls;
    }
    return !(slot<int (*)(void *)>(e, 0x3DC)(e) & 0xFF);   // isLeashed: the lead may still be in view
}
// The copy of the level's entities for renderEntities. AllPlayersAreSleeping uses it too, on the server.
extern "C" void entitiesOfHook(Vector *out, void *from)
{
    TAI_NEXT(entitiesOfHook, *entitiesOfRef, out, from);
    if (!culling || from != level) return;
    Shared *keep = out->first;
    for (Shared *s = out->first; s != out->last; ++s) {
        void *e = s->ptr;
        ++stats.listed;
        if (e && e != self && outside(e)) {
            double d = 0;
            for (int i = 0; i < 3; ++i) {
                const double k = at<double>(e, ENTITY_X + 8 * i) - eye[i];
                d += k * k;
            }
            const int each = unseen::every(d);
            if (each > 1) list.add(uint32_t(e), each);
            ++stats.left;
            release(s->ctrl);
        } else {
            if (keep != s) *keep = *s;
            ++keep;
        }
    }
    out->last = keep;
}
extern "C" void blockHook(void *dispatcher, Shared *block, float part)
{
    void *b = block->ptr;
    if (culling && b) {
        ++stats.blocks;
        if (slot<double (*)(void *)>(b, 0x38)(b) == BLOCK_RANGE) {      // getViewDistance
            int pos[3];
            slot<void (*)(int *, void *)>(b, 0x3C)(pos, b);             // getBlockPos
            Box wide;
            for (int i = 0; i < 3; ++i) wide.v[i] = pos[i] - MARGIN, wide.v[i + 3] = pos[i] + 1 + MARGIN;
            if (!slot<int (*)(void *, const Box *)>(culling, 8)(culling, &wide) || !sight_sees_box(wide.v)) { ++stats.blocksLeft; return; }
        }
    }
    TAI_NEXT(blockHook, *blockRef, dispatcher, block, part);
}
extern "C" void mobTickHook(void *mob)
{
    if (level && at<void *>(mob, ENTITY_LEVEL) == level) {
        ++stats.ticks;
        const int each = list.rate(uint32_t(mob));
        if (each > 1 && unseen::rests(uint32_t(mob), turn, each)) {
            ++stats.rested;
            return;
        }
    }
    TAI_NEXT(mobTickHook, *tickRef, mob);
}
} // namespace

extern "C" void unseen_mobs_begin(void *renderer, void *culler)
{
    list.clear();
    culling = nullptr;
    void *mc = at<void *>(renderer, RENDERER_MINECRAFT);
    self = mc ? at<void *>(mc, MC_PLAYER) : nullptr;
    level = self ? at<void *>(self, ENTITY_LEVEL) : nullptr;
    if (!level || !culler || off) return;
    for (int i = 0; i < 3; ++i) eye[i] = at<double>(self, ENTITY_X + 8 * i);
    culling = culler;
    ++stats.frames;
}
extern "C" void unseen_mobs_end(void) { culling = nullptr; }
extern "C" void unseen_mobs_tick(void) { ++turn; }
extern "C" void unseen_mobs_leave(void)
{
    list.clear();
    level = nullptr;
}
extern "C" void unseen_mobs_hooks(void)
{
    entitiesOfRef = add_taiHookFunctionOffset(0x00276F1C, (const void *)entitiesOfHook);
    blockRef = add_taiHookFunctionOffset(0x006D724A, (const void *)blockHook);
    tickRef = add_taiHookFunctionOffset(0x002DB92A, (const void *)mobTickHook);
}
extern "C" int unseen_mobs_command(const char *arg, char *out, int cap)
{
    if (sceClibStrcmp(arg, "on") && sceClibStrcmp(arg, "off")) return -1;
    off = arg[1] == 'f';
    sceKernelDelayThread(300 * 1000);
    stats = {};
    sceKernelDelayThread(2000 * 1000);
    const unsigned f = stats.frames ? stats.frames : 1;
    return sceClibSnprintf(out, cap, "unseen %s: each frame %u entities, %u left out (%u behind walls), %u block drawings, %u left out; %u mob ticks in 2 s, %u rested", arg,
                           stats.listed / f, stats.left / f, stats.walls / f, stats.blocks / f, stats.blocksLeft / f, stats.ticks, stats.rested);
}
