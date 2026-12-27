// The game side of the sight rules (EU 1.84), see sight.h.
// Chunk::rebuild 0x817289DA(chunk, ...) builds the geometry of one section on a thread of its own: +0 level, +4 x, y, z.
// The sides that are joined are worked out there, so the game thread only follows them from the player's section.
extern "C" {
#include <psp2/kernel/clib.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include "hooks.h"
#include "sight_api.h"
}
#include "land_reader.h"
#include "sight.h"

namespace {
using namespace land_reader;
sight::Map map;
sight::Reach reach;
sight::Stack buildStack, lookStack;
tai_hook_ref_t *rebuildRef;
void *owner;                    // the level the map belongs to
int building;                   // buildStack is in use
unsigned opened, closed;        // counts of changed sections
uint32_t known[1024];           // block states already asked: address, bit 0 = solid

struct { int x, y, z, stale, dimension; unsigned exits, opened, closed; bool valid; sight::Cells solid, visited; } eye;
struct { unsigned sections, buildUs, finds, findUs, reads, readUs; } stats;
unsigned frame;
bool seeing;                    // reach belongs to the frame being drawn. eye.valid: it can be used again

unsigned nowUs() { return sceKernelGetProcessTimeLow(); }
int ifloor(double v) { int i = (int)v; return v < 0 && (double)i != v ? i - 1 : i; }

bool read(void *level, int cx, int cy, int cz, sight::Cells &cells)
{
    Blocks land = {level, field<void *>(level, LEVEL_CHUNKS)};
    void *c = land.cache ? land.chunk(cx, cz) : nullptr;
    if (!c) return false;
    const auto stateAt = vslot<void *(*)(void *, const Pos *)>(c, CHUNK_STATE);
    cells.clear();
    for (int y = 0; y < 16; ++y)
        for (int z = 0; z < 16; ++z)
            for (int x = 0; x < 16; ++x) {
                const Pos p = {cx * 16 + x, cy * 16 + y, cz * 16 + z};
                void *state = stateAt(c, &p);
                const uint32_t at = (uint32_t)state;
                uint32_t &k = known[(at >> 3 ^ at >> 13) & 1023];
                uint32_t v = __atomic_load_n(&k, __ATOMIC_RELAXED);
                if (!at || (v & ~1u) != at) {
                    v = at | (land.solidState(state, p) ? 1 : 0);
                    __atomic_store_n(&k, v, __ATOMIC_RELAXED);
                }
                if (v & 1) cells.set(x, y, z);
            }
    return true;
}

void put(void *level, int cx, int cy, int cz, unsigned links)
{
    const unsigned before = map.get(cx, cy, cz, 0);
    if (__atomic_load_n(&owner, __ATOMIC_ACQUIRE) != level || !map.put(cx, cy, cz, 0, links)) return;
    __atomic_fetch_add(links & ~before ? &opened : &closed, 1, __ATOMIC_RELEASE);
}

extern "C" int rebuildHook(void *chunk, int a, int b, int c)
{
    void *level = field<void *>(chunk, 0);
    const int cx = field<int>(chunk, 4) >> 4, cy = field<int>(chunk, 8) >> 4, cz = field<int>(chunk, 12) >> 4;
    unsigned links = sight::ALL_LINKS;
    const bool ours = level && cy >= 0 && cy < sight::HEIGHT;
    if (ours) {
        const unsigned start = nowUs();
        if (__atomic_load_n(&owner, __ATOMIC_ACQUIRE) != level) {
            map.clear();
            __atomic_store_n(&owner, level, __ATOMIC_RELEASE);
        }
        sight::Cells cells;
        if (read(level, cx, cy, cz, cells)) {
            while (__atomic_exchange_n(&building, 1, __ATOMIC_ACQUIRE)) sceKernelDelayThread(100);
            links = sight::links(cells, buildStack);
            __atomic_store_n(&building, 0, __ATOMIC_RELEASE);
        }
        ++stats.sections;
        stats.buildUs += nowUs() - start;
        put(level, cx, cy, cz, links | map.get(cx, cy, cz, 0));     // a new gap counts before it can be seen
    }
    const int r = TAI_NEXT(rebuildHook, *rebuildRef, chunk, a, b, c);
    if (ours) {
        put(level, cx, cy, cz, links);                              // a new wall only once it is drawn
        sight_changed(cx * 16, cy * 16, cz * 16, cx * 16, cy * 16, cz * 16);
    }
    return r;
}
} // namespace

extern "C" void sight_hooks(void) { rebuildRef = add_taiHookFunctionOffset(0x007289DA, (const void *)rebuildHook); }
extern "C" void sight_leave(void)
{
    __atomic_store_n(&owner, nullptr, __ATOMIC_RELEASE);
    __atomic_store_n(&eye.stale, 1, __ATOMIC_RELEASE);
}
extern "C" void sight_changed(int x0, int y0, int z0, int x1, int y1, int z1)
{
    if (x1 >> 4 >= eye.x && x0 >> 4 <= eye.x && y1 >> 4 >= eye.y && y0 >> 4 <= eye.y && z1 >> 4 >= eye.z && z0 >> 4 <= eye.z)
        __atomic_store_n(&eye.stale, 1, __ATOMIC_RELEASE);
}
extern "C" int sight_look(void *player, void *level, int dimension, double px, double py, double pz)
{
    const int VIEW_MODE = 392;          // LocalPlayer::GetThirdPersonView: 0 only when looking out of the player's eyes
    const int x = ifloor(px), y = ifloor(py), z = ifloor(pz), cx = x >> 4, cy = y >> 4, cz = z >> 4;
    ++frame;
    seeing = false;
    if (dimension != eye.dimension) {   // a new level can lie at the address of an old one
        __atomic_store_n(&owner, nullptr, __ATOMIC_RELEASE);
        eye.dimension = dimension;
    }
    if (!rebuildRef || y < 0 || y > 255 || __atomic_load_n(&owner, __ATOMIC_ACQUIRE) != level ||
        vslot<int (*)(void *, int)>(player, VIEW_MODE)(player, 0)) return eye.valid = false;
    bool find = !eye.valid || cx != eye.x || cy != eye.y || cz != eye.z;
    if (__atomic_exchange_n(&eye.stale, 0, __ATOMIC_ACQ_REL) || find) {
        const unsigned start = nowUs();
        eye.x = cx; eye.y = cy; eye.z = cz;
        if (!read(level, cx, cy, cz, eye.solid)) return eye.valid = false;
        eye.visited.clear();
        eye.exits = 0;
        find = true;
        ++stats.reads;
        stats.readUs += nowUs() - start;
    }
    if (eye.solid.get(x & 15, y & 15, z & 15)) return eye.valid = false;    // the head is inside a block
    if (find || !eye.visited.get(x & 15, y & 15, z & 15)) {
        sight::Cells c = eye.solid;
        const unsigned exits = sight::flood(c, x & 15, y & 15, z & 15, lookStack);
        for (int j = 0; j < 16; ++j) for (int k = 0; k < 16; ++k) eye.visited.row[j][k] = c.row[j][k] & ~eye.solid.row[j][k];
        find |= exits != eye.exits;
        eye.exits = exits;
    }
    const unsigned nowOpened = __atomic_load_n(&opened, __ATOMIC_ACQUIRE), nowClosed = __atomic_load_n(&closed, __ATOMIC_ACQUIRE);
    // A section takes about 100 ms to build, so a gap found two frames late is still found before it is drawn.
    if (find || (nowOpened != eye.opened && frame % 3 == 0) || (nowClosed != eye.closed && !(frame & 7))) {
        const unsigned start = nowUs();
        reach.find(map, 0, cx, cy, cz, eye.exits);
        eye.opened = nowOpened;
        eye.closed = nowClosed;
        ++stats.finds;
        stats.findUs += nowUs() - start;
    }
    return seeing = eye.valid = true;
}
extern "C" int sight_sees(int cx, int cy, int cz) { return !seeing || reach.has(cx, cy, cz); }
extern "C" int sight_sees_box(const double *box)
{
    if (!seeing) return 1;
    int lo[3], hi[3];
    for (int i = 0; i < 3; ++i) { lo[i] = ifloor(box[i]) >> 4; hi[i] = ifloor(box[i + 3]) >> 4; }
    for (int x = lo[0]; x <= hi[0]; ++x)
        for (int z = lo[2]; z <= hi[2]; ++z)
            for (int y = lo[1]; y <= hi[1]; ++y) if (reach.has(x, y, z)) return 1;
    return 0;
}
extern "C" void sight_rest(void) { seeing = false; }
extern "C" int sight_report(char *out, int cap)
{
    const int n = sceClibSnprintf(out, cap, "sight: %s, exits %02X, %u sections read in %u us each, %u searches of %u us, %u looks around of %u us",
                                  seeing ? "on" : "off", eye.exits, stats.sections, stats.sections ? stats.buildUs / stats.sections : 0,
                                  stats.finds, stats.finds ? stats.findUs / stats.finds : 0, stats.reads, stats.reads ? stats.readUs / stats.reads : 0);
    stats = {};
    return n;
}
