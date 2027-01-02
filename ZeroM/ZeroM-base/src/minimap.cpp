// The game side of the minimap (EU 1.84). Reads the client's own level on the client tick, like
// MapItem::update 0x812A83E6 does on the server. ClientChunkCache::getChunk never loads or
// generates: a missing chunk gives a blank stand-in. Do not use hasChunk, the client always says yes.
extern "C" {
#include <psp2/kernel/clib.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/io/fcntl.h>
void *getService(const char *name);
}
#include "minimap.h"
#include "minimap_api.h"
#include "map_info.h"
#include "../../BeyondMod/src/places.h"
// One block with sixteen looks has a single map colour in the game: silver and grey for the Moon, orange and red for Mars, pink for the meadow.
static const unsigned char BEYOND_COLORS[16] = {22, 21, 18, 17, 15, 28, 26, 4, 20, 8, 23, 18, 26, 8, 8, 24};
#include "player.h"
#include "workshop_ids.h"
extern "C" WorkshopIds workshopIds;
static inline int workshopState(int code) { return wsState(workshopIds.blockSymbols, code); }

namespace {
using namespace minimap;
template<class T> T &field(void *o, unsigned off) { return *reinterpret_cast<T *>(static_cast<char *>(o) + off); }
template<class F> F vslot(void *o, int slot) { return reinterpret_cast<F>((*static_cast<void ***>(o))[slot]); }
struct BlockPos { int x, y, z; };

const unsigned PLAYER_LEVEL = 0xFC, PLAYER_DIM = 0x248, PLAYER_YAW = 0x148, LEVEL_CHUNKS = 0x148, COLOR_ID = 4;
const int CACHE_GET_CHUNK = 11, CHUNK_HEIGHT = 20, CHUNK_STATE = 28, CHUNK_IS_EMPTY = 63, STATE_MAP_COLOR = 8;
const unsigned CHUNK_BIOMES = 4, LEVEL_DATA = 0x158;   // LevelChunk::getBiome 0x81297230
const int DATA_DAY_TIME = 14;
enum { TOP_LOOK = 6, CAVE_LOOK = 24 };

Map map;
Mark marks[MARKS];          // world positions, written by the server tick, only for the dimension the player is in
int forced, facing;        // forced: dev "map on" shows it without the Extras switch
// Stop reading after this long. The rest waits for the next tick.
const unsigned TICK_US = 300;
const int NETHER = -1;

// The Extras switch, off by default. Missing without Extras.
bool enabled()
{
    static const bool *setting;
    if (!setting) setting = static_cast<const bool *>(getService("extras.minimap.v1"));
    return __atomic_load_n(&forced, __ATOMIC_RELAXED) || (setting && __atomic_load_n(setting, __ATOMIC_RELAXED));
}
// The line under the map: its own switch, on by default. Written by the client tick, read by the display hook.
struct Info { int x, y, z, minute, night, biome; } info;
bool infoEnabled()
{
    static const bool *setting;
    if (!setting) setting = static_cast<const bool *>(getService("extras.mapInfo.v1"));
    return setting && __atomic_load_n(setting, __ATOMIC_RELAXED);
}
void set(int &to, int value) { __atomic_store_n(&to, value, __ATOMIC_RELAXED); }
int get(const int &from) { return __atomic_load_n(&from, __ATOMIC_RELAXED); }
unsigned nowUs() { return sceKernelGetProcessTimeLow(); }
int ifloor(double v) { int i = (int)v; return v < 0 && (double)i != v ? i - 1 : i; }

// One tick's view of the level. Chunks are looked up once per run of 16 cells.
struct Reader {
    void *level, *cache, *chunk;
    int chunkX, chunkZ, eye, lookups;
    bool cave;

    int colorAt(const BlockPos &pos)
    {
        ++lookups;
        void *state = vslot<void *(*)(void *, const BlockPos *)>(chunk, CHUNK_STATE)(chunk, &pos);
        if (!state) return 0;
        const int key = workshopState(field<int>(state, 8));        // id << 4 | data
        if (key >> 4 == ZM_BLOCK_BEYOND) return BEYOND_COLORS[key & 15];
        void *color = vslot<void *(*)(void *, void *, const BlockPos *)>(state, STATE_MAP_COLOR)(state, level, &pos);
        return color ? field<int>(color, COLOR_ID) : 0;
    }
    Column operator()(int x, int z)
    {
        int cx = x >> 4, cz = z >> 4;
        if (!chunk || cx != chunkX || cz != chunkZ) {
            chunk = vslot<void *(*)(void *, int, int)>(cache, CACHE_GET_CHUNK)(cache, cx, cz);
            chunkX = cx;
            chunkZ = cz;
            if (chunk && vslot<int (*)(void *)>(chunk, CHUNK_IS_EMPTY)(chunk) & 255) chunk = nullptr;
        }
        if (!chunk) return {-1, 0};
        int h = vslot<int (*)(void *, int, int)>(chunk, CHUNK_HEIGHT)(chunk, x & 15, z & 15);
        if (h <= 0) return {-1, 0};
        int y = h, look = TOP_LOOK;
        if (cave) {
            y = eye;
            look = CAVE_LOOK;
            BlockPos pos = {x, y, z};
            if (colorAt(pos)) return {29, 255};   // rock at eye level reads as a wall
            --y;
        }
        for (; look > 0 && y >= 0; --look, --y) {
            BlockPos pos = {x, y, z};
            int id = colorAt(pos);
            if (id) return {id, y + 1};
        }
        return {0, 0};
    }
};

// ---- benchmark: written by the client tick, read by the command thread afterwards ----
struct Bench {
    enum { BINS = 1024, STEP = 10 };
    int on, cave, columns, ticks;      // on: 1 = measuring
    unsigned bins[BINS + 1], total, worst, lookups, read;
} bench;

void record(unsigned us, int lookups, int columns)
{
    unsigned bin = us / Bench::STEP;
    ++bench.bins[bin < Bench::BINS ? bin : Bench::BINS];
    bench.total += us;
    if (us > bench.worst) bench.worst = us;
    bench.lookups += lookups;
    bench.read += columns;
    ++bench.ticks;
}
unsigned percentile(int percent)
{
    unsigned rank = (bench.ticks * percent + 99) / 100;
    for (unsigned i = 0; i <= Bench::BINS; ++i) {
        if (bench.bins[i] >= rank) return (i + 1) * Bench::STEP;
        rank -= bench.bins[i];
    }
    return 0;
}
int number(const char *&p)
{
    while (*p == ' ') ++p;
    int n = 0;
    while (*p >= '0' && *p <= '9' && n < 100000) n = n * 10 + *p++ - '0';
    return n;
}
bool word(const char *&p, const char *w)
{
    while (*p == ' ') ++p;
    int n = 0;
    while (w[n] && p[n] == w[n]) ++n;
    if (w[n] || (p[n] && p[n] != ' ')) return false;
    p += n;
    return true;
}
} // namespace

static void publish(int kind, bool on, int x, int z)
{
    __atomic_store_n(&marks[kind].x, x, __ATOMIC_RELAXED);
    __atomic_store_n(&marks[kind].z, z, __ATOMIC_RELAXED);
    __atomic_store_n(&marks[kind].on, on, __ATOMIC_RELEASE);
}

static void readInfo(void *level, void *cache, int x, int y, int z)
{
    set(info.x, x);
    set(info.y, y);
    set(info.z, z);
    if (void *data = field<void *>(level, LEVEL_DATA)) {
        const long long time = vslot<long long (*)(void *)>(data, DATA_DAY_TIME)(data);
        set(info.minute, minuteOfDay(time));
        set(info.night, nightTime(time));
    }
    void *chunk = vslot<void *(*)(void *, int, int)>(cache, CACHE_GET_CHUNK)(cache, x >> 4, z >> 4);
    if (!chunk || vslot<int (*)(void *)>(chunk, CHUNK_IS_EMPTY)(chunk) & 255) return;
    const unsigned char *biomes = field<const unsigned char *>(chunk, CHUNK_BIOMES);
    set(info.biome, biomes ? biomes[(x & 15) | (z & 15) << 4] : -1);
}

extern "C" void minimap_local_tick(void *player)
{
    if (!player) {
        map.ready = false;
        publish(HOME, false, 0, 0);   // the next world has its own
        publish(DEATH, false, 0, 0);
        return;
    }
    const bool measuring = __atomic_load_n(&bench.on, __ATOMIC_ACQUIRE);
    if (!measuring && !enabled()) {
        map.ready = false;   // start clean when it is switched on again
        return;
    }
    void *level = field<void *>(player, PLAYER_LEVEL);
    void *cache = level ? field<void *>(level, LEVEL_CHUNKS) : nullptr;
    if (!cache) return;
    Player *p = static_cast<Player *>(player);
    Reader read = {level, cache, nullptr, 0, 0, ifloor(p->getY()) + 1, 0,
                   bench.cave || field<int>(player, PLAYER_DIM) == NETHER};   // under a roof, look around instead
    const unsigned start = nowUs();
    __atomic_store_n(&facing, octant(field<float>(player, PLAYER_YAW)), __ATOMIC_RELAXED);
    if (infoEnabled()) readInfo(level, cache, ifloor(p->getX()), ifloor(p->getY()), ifloor(p->getZ()));
    map.centre(ifloor(p->getX()), ifloor(p->getZ()), field<int>(player, PLAYER_DIM), read.cave);
    const int limit = bench.columns ? bench.columns : SIZE;
    const int done = map.update([&](int x, int z) { return read(x, z); }, [&](int done) {
        return done < limit && ((done & 3) || !done || nowUs() - start < TICK_US);
    });
    if (measuring) {
        record(nowUs() - start, read.lookups, done);
    }
}

// Player +0x6FC: BlockPos * of the bed, set at 813359B6 from SpawnX/Y/Z. Level +0x158: LevelData,
// whose slots 6 and 8 give the world spawn. The death position lives in the Workshop's world record,
// {set, dimension, x, y, z}, so it is saved with the world and never mixes two worlds.
extern "C" void minimap_server_tick(void *player)
{
    static bool dead;
    static unsigned ticks;
    if (!player) return;
    Player *p = static_cast<Player *>(player);
    const bool alive = p->getHealth() > 0, died = !alive && !dead;
    dead = !alive;
    if (!died && (!enabled() || ++ticks % 10)) return;
    void *level = field<void *>(player, PLAYER_LEVEL);
    if (!level) return;
    const int dim = field<int>(player, PLAYER_DIM), x = ifloor(p->getX()), y = ifloor(p->getY()), z = ifloor(p->getZ());
    auto record = reinterpret_cast<int *(*)(void *)>(getService("workshop.death.v1"));
    int *death = record ? record(level) : nullptr;
    if (death) {
        if (died) {
            const int now[] = {1, dim, x, y < 0 ? 0 : y, z};
            for (int i = 0; i < 5; ++i) death[i] = now[i];
        } else if (alive && death[0] && death[1] == dim && reached(death[2] - x, death[3] - y, death[4] - z)) {
            death[0] = 0;
        }
        publish(DEATH, death[0] && death[1] == dim, death[2], death[4]);
    }
    const BlockPos *bed = field<const BlockPos *>(player, 0x6FC);
    void *data = field<void *>(level, 0x158);
    if (bed) publish(HOME, dim == 0, bed->x, bed->z);
    else if (data) publish(HOME, dim == 0, vslot<int (*)(void *)>(data, 6)(data), vslot<int (*)(void *)>(data, 8)(data));
}

extern "C" int minimap_height(void)
{
    return enabled() && __atomic_load_n(&map.ready, __ATOMIC_RELAXED) ? BOX : 0;
}

// The Moon, Mars and the dreams lie far out in the End. A dream does not say where it is.
static const char *placeName(int biome, int x, int z)
{
    const int place = biome == 9 ? beyond::placeAt(x,z) : 0;
    return place == beyond::MOON ? "Moon" : place == beyond::MARS ? "Mars" : place ? "???" : biomeName(biome);
}
extern "C" int minimap_info(char *where, char *when, int cap)
{
    if (!infoEnabled()) return 0;
    const int minute = get(info.minute);
    sceClibSnprintf(where, cap, "%d %d %d", get(info.x), get(info.y), get(info.z));
    sceClibSnprintf(when, cap, "%d:%02d  %s", minute / 60, minute % 60, placeName(get(info.biome),get(info.x),get(info.z)));
    return get(info.night) ? 2 : 1;
}

// Two equal scanlines. The display buffer is uncached: whole aligned 64-byte writes are what it
// takes quickly.
static void copyPair(uint32_t *a, uint32_t *b, const uint32_t *row)
{
    if (((uintptr_t)a | (uintptr_t)b) & 63) {
        sceClibMemcpy(a, row, BOX * 4);
        sceClibMemcpy(b, row, BOX * 4);
        return;
    }
    unsigned lines = BOX / 16;
    __asm__ volatile(
        "1: vldmia %[row]!, {d0-d7}\n\t"
        "vstmia %[a]!, {d0-d7}\n\t"
        "vstmia %[b]!, {d0-d7}\n\t"
        "subs %[lines], %[lines], #1\n\t"
        "bne 1b"
        : [row] "+r"(row), [a] "+r"(a), [b] "+r"(b), [lines] "+r"(lines)
        : : "d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7", "cc", "memory");
}

extern "C" void minimap_draw(uint32_t *base, int pitch, int width, int height)
{
    if (!base || pitch < width || width < 600 || height < BOX) return;
    static uint32_t row[BOX] __attribute__((aligned(64)));
    uint32_t *out = base + ((width - BOX - MARGIN) & ~15);
    int cx = __atomic_load_n(&map.x, __ATOMIC_RELAXED), cz = __atomic_load_n(&map.z, __ATOMIC_RELAXED);
    int way = __atomic_load_n(&facing, __ATOMIC_RELAXED);
    Mark shown[MARKS];
    for (int i = 0; i < MARKS; ++i) {
        shown[i].on = __atomic_load_n(&marks[i].on, __ATOMIC_ACQUIRE);
        shown[i].x = __atomic_load_n(&marks[i].x, __ATOMIC_RELAXED) - cx;
        shown[i].z = __atomic_load_n(&marks[i].z, __ATOMIC_RELAXED) - cz;
        place(shown[i].x, shown[i].z);
    }
    for (int line = 0; line < SIZE; ++line, out += SCALE * pitch) {
        if (line && line < SIZE - 1) paintLine(map, cx, cz, line, way, row, shown);
        else for (uint32_t &px : row) px = FRAME;
        copyPair(out, out + pitch, row);
    }
}
