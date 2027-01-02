/* devstate.cpp: the game's state as a few lines of text, for the PC (vita.py state / dev state).
 * Much cheaper to read than a screenshot, and exact. Example:
 *   ui: L1 UIScene_HUD | L3 UIScene_CreativeMenu
 *   player: pos 12.5 64.0 -30.2 dim 0 hp 20.0 slot 2 held 1003x1
 *   hotbar: 276x1 0 1003x1 ...      (item id x count, :aux when not 0; 0 = empty)
 *   tick: 0.05 s ago
 * Snapshots are taken on the game's own threads (UILayer::render hook, MultiplayerLocalPlayer::tick
 * hook) and only hold pointers that stay valid for the whole game (RTTI names, Item objects), so
 * formatting them later from the devcmd thread is safe. */
extern "C" {
#include <psp2/kernel/clib.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/io/devctl.h>
#include <psp2/io/fcntl.h>
#include <psp2/appmgr.h>
#include <psp2/power.h>
#include <taihen.h>
#include <string.h>
#include <stdarg.h>
#include "devstate.h"
extern SceClibMspace mspace;             /* mem.c, private loader arena */
}
#include "devprofile.h"
#include "devtarget.h"
#include "devlook.h"
#include "devui.h"
#include "player.h"
#include "../../common/include/block_labels.h"
#include "../../common/include/item_index.h"
extern "C" uint32_t zeromGameText;
extern "C" void *getService(const char *name);

namespace {

/* ---- UI: one entry per UILayer seen by the render hook ---- */
devui::Layers layers;

const void *classOf(void *object)
{
    return object ? *static_cast<void **>(object) : nullptr;
}

const char *rttiName(const void *table)
{
    if (!table) return "null";
    if ((uintptr_t)table < 0x81000000u || (uintptr_t)table > 0x82000000u) return "?";
    void *const *vt = static_cast<void *const *>(table);
    const char *n = reinterpret_cast<const char *const *>(vt[-1])[1];
    while (*n >= '0' && *n <= '9') n++;
    return n;
}

/* vector<UIScene*> in this build: {proxy, first, last, end} */
devui::Stack readStack(void *vec)
{
    void **first = *reinterpret_cast<void ***>((char *)vec + 4);
    void **last = *reinterpret_cast<void ***>((char *)vec + 8);
    if (!first || last < first || last - first > 64) return {};
    int count = last - first;
    return {first,count < devui::MAX_SCENES ? count : devui::MAX_SCENES};
}

// Only dev commands may wait. Copy the names and raw diagnostic words while
// the rendering thread owns the layer, never walk retired objects here.
unsigned readLayer(int i, devui::Snapshot &copy)
{
    unsigned stamp;
    while (!layers.read(i,copy,stamp)) sceKernelDelayThread(100);
    return stamp;
}

/* ---- player ---- */
struct PlayerSnap {
    unsigned tickUs;
    double x, y, z;
    int dim, slot;
    float hp, yaw, pitch;
    void *item[9];   /* Item* per hotbar slot, NULL = empty */
    int count[9], aux[9];
} lastPlayer;
unsigned lastTick, snapshotLock;

// The command thread only needs one coherent snapshot. Never delay the
// client if the command thread is copying the previous 9-slot hotbar.
static PlayerSnap readPlayer()
{
    while (__atomic_exchange_n(&snapshotLock,1,__ATOMIC_ACQUIRE))
        sceKernelDelayThread(100);
    PlayerSnap copy = lastPlayer;
    __atomic_store_n(&snapshotLock,0,__ATOMIC_RELEASE);
    return copy;
}

/* Item id = index in the game's Item::byId table (vector<Item*> at 0x81DC00B4 +0x7C/+0x80). */
extern "C" uint32_t zeromGameData;   /* gamemodloader.c: data segment base (IDA 0x81DA4000) */
int itemId(void *item)
{
    if (!zeromGameData) return -1;
    char *tbl = reinterpret_cast<char *>(zeromGameData + (0x81DC00B4u - 0x81DA4000u));
    void **first = *reinterpret_cast<void ***>(tbl + 0x7C);
    void **last = *reinterpret_cast<void ***>(tbl + 0x80);
    static zitems::ItemIdIndex ids = {};
    return ids.find(item,first,last);
}

unsigned nowUs() { return sceKernelGetProcessTimeLow(); }

// The command thread arms the recorder, snapshots the counters and sleeps.
// No file I/O or reporting takes place in a game hook.
enum { DISPLAY_LANE, CLIENT_LANE, SERVER_LANE, LANE_COUNT };
enum { OFF, ARM, MEASURE };
static unsigned profilePhase;
static devprofile::Lane lanes[LANE_COUNT];
static devprofile::Gaps displayGaps;
static devprofile::DrawTime drawTimes[2];
inline bool observe(unsigned index, unsigned now = 0)
{
    unsigned phase = __atomic_load_n(&profilePhase, __ATOMIC_ACQUIRE);
    if (phase == OFF) return false;
    devprofile::Lane &lane = lanes[index];
    if (!devprofile::read(lane.thread)) {
        int uid = sceKernelGetThreadId();
        if (uid > 0) devprofile::publish(lane.thread, (unsigned)uid);
    }
    if (phase != MEASURE) return false;
    unsigned gap = lane.record(index == SERVER_LANE ? nowUs() : now);
    if (index == DISPLAY_LANE && devprofile::read(lane.events) > 1) displayGaps.record(gap);
    return true;
}

} // namespace

extern "C" int devstate_item_id(void *item) { return itemId(item); }

extern "C" void devstate_on_ui_layer(void *layer)
{
    if (!layer) return;
    layers.observe(nowUs(),layer,readStack(layer),readStack((char *)layer + 0x10),classOf,rttiName);
}

// One writer (the display hook). Publish a single completed sample for dev state.
static unsigned frameSample;
extern "C" unsigned devstate_frame(void)
{
    static unsigned start, frames, last, worst;
    unsigned now = nowUs();
    unsigned startDraw = observe(DISPLAY_LANE, now) ? now : 0;
    if (!start || now - last > 2000000u) {
        start = last = now;
        frames = worst = 0;
        __atomic_store_n(&frameSample, 0, __ATOMIC_RELAXED);
        return startDraw;
    }
    unsigned gap = now - last;
    last = now;
    if (gap > worst) worst = gap;
    ++frames;
    unsigned elapsed = now - start;
    if (elapsed >= 2000000u) {
        unsigned tenths = frames * 10000000u / elapsed;
        __atomic_store_n(&frameSample, (tenths << 16) | (worst / 1000), __ATOMIC_RELAXED);
        start = now;
        frames = worst = 0;
    }
    return startDraw;
}

extern "C" void devstate_drawn(unsigned start, int panel)
{
    unsigned end = nowUs();
    if (__atomic_load_n(&profilePhase,__ATOMIC_ACQUIRE) == MEASURE)
        drawTimes[panel != 0].record(start,end);
}

static volatile int lookPending = 0;
static float lookYaw, lookPitch;
extern "C" void devstate_look(float yaw, float pitch)
{
    lookYaw = yaw;
    lookPitch = pitch;
    __sync_synchronize();
    lookPending = 1;
}

// Only an integer crosses into the display hook. Use the game's own pick so
// partial blocks, entities, reach and exact corner hits match interaction.
static int target;
static devlook::Latest<devlook::Pick> pickBoard;
static devlook::Latest<devlook::Status> statusBoard;
static devlook::Picker picker;  // client thread
static int nativeTarget(Player *p, int *where, int *face)
{
    if (!zeromGameText || !zeromGameData) return 0;
    // Minecraft::GetInstance at 817AF29A loads this data word.
    const void *game = *reinterpret_cast<const void **>(zeromGameData + (0x81DABBA8u - 0x81DA4000u));
    auto stateAt = reinterpret_cast<devtarget::StateAt>(zeromGameText + (0x8126A50Bu - 0x81000000u));
    const void *side = nullptr;
    int found = devtarget::selectedBlock(p, p->getLevel(), game, stateAt, where, &side);
    const void *const *sides = reinterpret_cast<const void *const *>(zeromGameData + (0x81DBDDC8u - 0x81DA4000u));
    *face = -1;
    for (int i = 0; found && i < 6; ++i)
        if (sides[i] == side) *face = i;
    return found;
}
extern "C" int devstate_hud(void)
{
    unsigned tick = __atomic_load_n(&lastTick,__ATOMIC_ACQUIRE), now = nowUs();
    return tick && now - tick < devui::REPORT_US && layers.hud(now);
}
// At 5-6 FPS controller polls can consistently miss the short HUD window.
// Navigation can use a recent report. A craft also needs a newer gameplay
// frame since the last quote. Menus and missing world ticks invalidate both.
extern "C" unsigned devstate_browsing(void)
{
    unsigned tick = __atomic_load_n(&lastTick,__ATOMIC_ACQUIRE), now = nowUs(), frame = 0;
    if (!tick || now - tick >= devui::CHOOSER_US || !layers.hud(now,devui::CHOOSER_US,&frame)) return 0;
    return frame;
}
extern "C" int devstate_left(void)
{
    return !__atomic_load_n(&lastTick,__ATOMIC_ACQUIRE) || layers.menu(nowUs());
}
extern "C" int devstate_paused(void) { return layers.paused(nowUs()); }
extern "C" int devstate_container(void)
{
    return devstate_in_world() ? layers.container(nowUs()) : 0;
}
// One copy of the name tables serves the HUD and mod panels on all threads.
extern "C" const char *packBlockLabel(int code);
#include "workshop_ids.h"
extern "C" WorkshopIds workshopIds;
static inline int workshopState(int code) { return wsState(workshopIds.blockSymbols, code); }
extern "C" const char *zerom_block_name(int code)
{
    if (code >= 253 * 16) {
        const char *custom = packBlockLabel(code);
        if (custom) return custom;
    }
    return blockLabel(workshopState(code));
}

// The native HUD reports the actual count after culling distant bosses.
// Publish an integer only. The display code never touches game UI objects.
static int bossBars;

extern "C" int devstate_boss_bars(void)
{
    return __atomic_load_n(&bossBars,__ATOMIC_RELAXED);
}

extern "C" void devstate_on_boss_bars(int count)
{
    __atomic_store_n(&bossBars,count,__ATOMIC_RELAXED);
}

extern "C" const char *target_label(void)
{
    return zerom_block_name(devtarget::labelCode(__atomic_load_n(&target, __ATOMIC_RELAXED)));
}

// Server tick. Ask once for a new block, then twice a second. Looking at
// anything without live state returns before touching the world.
extern "C" void devstate_describe(void *server)
{
    static uint32_t described;
    static unsigned age;
    devlook::Pick pick;
    if (!server || !pickBoard.read(pick) || pick.code <= 0) return;
    ServerPlayer *p = static_cast<ServerPlayer *>(server);
    int dim = *reinterpret_cast<int *>((char *)server + 0x248);
    // A host runs this for every player. A distant guest must not answer.
    if (!p->getLevel() || !devlook::near(pick, dim, p->getX(), p->getY(), p->getZ())) return;
    if (pick.id == described && ++age < 10) return;
    described = pick.id;
    age = 0;
    devlook::Status status = {pick.id, STATUS_NONE, {}};
    WandStatusFn wand = reinterpret_cast<WandStatusFn>(getService(BLOCK_STATUS_WAND));
    if (wand) status.tone = wand(server, pick.x, pick.y, pick.z, pick.face, status.text, sizeof status.text);
    const int symbol = workshopState(pick.code);
    BlockStatusFn describe = status.tone || !devlook::described(symbol) ? nullptr :
        reinterpret_cast<BlockStatusFn>(getService(symbol >> 4 == ZM_BLOCK_KITCHEN || symbol >> 4 == ZM_BLOCK_FORGE ? BLOCK_STATUS_KITCHEN : BLOCK_STATUS_MACHINES));
    if (describe)
        status.tone = describe(p->getLevel(), pick.x, pick.y, pick.z, pick.code, status.text, sizeof status.text);
    status.text[sizeof status.text - 1] = 0;
    statusBoard.write(status);
}

extern "C" int target_details(char *out)
{
    devlook::Pick pick;
    if (!pickBoard.read(pick) || pick.code <= 0) return STATUS_NONE;
    int grown = devlook::growth(workshopState(pick.code));
    if (grown >= 0) {
        if (grown == 100) sceClibSnprintf(out, BLOCK_STATUS_SIZE, "Fully grown");
        else sceClibSnprintf(out, BLOCK_STATUS_SIZE, "Growth %d%%", grown);
        return grown == 100 ? STATUS_GOOD : STATUS_INFO;
    }
    devlook::Status status;
    if (!statusBoard.read(status) || status.id != pick.id) return STATUS_NONE;
    memcpy(out, status.text, sizeof status.text);
    return status.tone;
}

extern "C" void devstate_on_local_tick(void *localPlayer)
{
    Player *p = static_cast<Player *>(localPlayer);
    if (!p) {
        devstate_on_boss_bars(0);
        __atomic_store_n(&lastTick,0,__ATOMIC_RELEASE);
        __atomic_store_n(&target,0,__ATOMIC_RELAXED);
        picker.update(pickBoard, devlook::Pick());
        return;
    }
    PlayerSnap ps = {};
    bool changedLook = lookPending != 0;
    if (changedLook) {   /* dev "look": Entity yRot +0x148 (0 = south/+Z, 90 = west, 180 = north, 270 = east), xRot +0x14C */
        *reinterpret_cast<float *>((char *)p + 0x148) = lookYaw;
        *reinterpret_cast<float *>((char *)p + 0x14C) = lookPitch;
        lookPending = 0;
    }
    ps.x = p->getX(); ps.y = p->getY(); ps.z = p->getZ();
    ps.dim = *reinterpret_cast<int *>((char *)p + 0x248);           /* Entity::dimension (changeDimension) */
    char *inv = *reinterpret_cast<char **>((char *)p + 0x60C);      /* Player::inventory */
    ps.slot = inv ? *reinterpret_cast<int *>(inv + 0x80) : -1;      /* Inventory::selected */
    for (int i = 0; i < 9; i++) {
        ps.item[i] = NULL;
        char *items = inv ? *reinterpret_cast<char **>(inv + 4) : NULL;   /* 12-byte shared_ptrs */
        char *ii = items ? *reinterpret_cast<char **>(items + 12 * i) : NULL;
        if (ii && *reinterpret_cast<int *>(ii + 8) > 0) {          /* ItemInstance: +8 count */
            ps.item[i] = *reinterpret_cast<void **>(ii + 0x10);     /* +0x10 Item* */
            ps.count[i] = *reinterpret_cast<int *>(ii + 8);
            ps.aux[i] = *reinterpret_cast<int *>(ii + 0x1C);        /* +0x1C aux/damage */
        }
    }
    ps.hp = p->getHealth();
    ps.yaw = *reinterpret_cast<float *>((char *)p + 0x148);
    ps.pitch = *reinterpret_cast<float *>((char *)p + 0x14C);
    // A scripted turn takes effect after this tick's pick.
    int cell[3] = {};
    int face = -1;
    int found = changedLook ? 0 : nativeTarget(p, cell, &face);
    __atomic_store_n(&target, found, __ATOMIC_RELAXED);
    picker.update(pickBoard, {0, found & 0xffff, ps.dim, cell[0], cell[1], cell[2], face});
    ps.tickUs = nowUs();
    if (!__atomic_exchange_n(&snapshotLock,1,__ATOMIC_ACQUIRE)) {
        lastPlayer = ps;
        __atomic_store_n(&snapshotLock,0,__ATOMIC_RELEASE);
    }
    __atomic_store_n(&lastTick,ps.tickUs,__ATOMIC_RELEASE);
    observe(CLIENT_LANE, ps.tickUs);
}

extern "C" void devstate_on_server_tick(void) { observe(SERVER_LANE); }

extern "C" int devstate_ui_has(const char *sub)
{
    unsigned now = nowUs();
    for (int i = 0; i < devui::MAX_LAYERS; i++) {
        devui::Snapshot s;
        unsigned age = devui::elapsed(now,readLayer(i,s));
        if (!s.layer || age > devui::REPORT_US) continue;
        for (int k = 0; k < s.nScenes; k++) if (strstr(s.scenes[k], sub)) return 1;
        for (int k = 0; k < s.nComps; k++) if (strstr(s.comps[k], sub)) return 1;
    }
    return 0;
}

extern "C" int devstate_in_world(void)
{
    unsigned stamp = __atomic_load_n(&lastTick,__ATOMIC_ACQUIRE);
    return stamp && nowUs() - stamp < 1000000;
}

static int appendf(char *buf, int len, int cap, const char *fmt, ...) __attribute__((format(printf, 4, 5)));
static int appendf(char *buf, int len, int cap, const char *fmt, ...)
{
    if (len >= cap - 1) return len;
    va_list ap;
    va_start(ap, fmt);
    int n = sceClibVsnprintf(buf + len, cap - len, fmt, ap);
    va_end(ap);
    return n < 0 ? len : (len + n >= cap ? cap - 1 : len + n);
}

#include "devprofile.inc"

static int fmtItem(const PlayerSnap &ps, char *buf, int len, int cap, int i)
{
    if (!ps.item[i]) return appendf(buf, len, cap, " 0");
    len = appendf(buf, len, cap, " %dx%d", itemId(ps.item[i]), ps.count[i]);
    return ps.aux[i] ? appendf(buf, len, cap, ":%d", ps.aux[i]) : len;
}

extern "C" int devstate_snapshot(const char **text, int rawLayers)
{
    static char buf[1536];
    int len = 0;
    const int cap = sizeof(buf);
    unsigned now = nowUs();

    len = appendf(buf, len, cap, "ui:");
    int shown = 0;
    for (int i = 0; i < devui::MAX_LAYERS; i++) {
        devui::Snapshot s;
        unsigned age = devui::elapsed(now,readLayer(i,s));
        if (!s.layer || age > devui::REPORT_US || (!s.nScenes && !s.nComps)) continue;
        len = appendf(buf, len, cap, "%s L%d", shown++ ? " |" : "", i);
        for (int k = 0; k < s.nScenes; k++) len = appendf(buf, len, cap, " %s", s.scenes[k]);
        if (s.nComps) {
            len = appendf(buf, len, cap, " (");
            for (int k = 0; k < s.nComps; k++) len = appendf(buf, len, cap, k ? " %s" : "%s", s.comps[k]);
            len = appendf(buf, len, cap, ")");
        }
    }
    len = appendf(buf, len, cap, shown ? "\n" : " (nothing rendered)\n");
    if (rawLayers) {   /* "state raw": the layer objects' first words, to check the layout */
        for (int i = 0; i < devui::MAX_LAYERS; i++) {
            devui::Snapshot s;
            unsigned age = devui::elapsed(now,readLayer(i,s));
            // Empty layers can exhaust the reply before the player state.
            // Keep only layers with current scene or component data.
            if (!s.layer || age > devui::REPORT_US || (!s.nScenes && !s.nComps)) continue;
            len = appendf(buf,len,cap,"raw L%d %08X age %ums:",i,(unsigned)(uintptr_t)s.layer,age/1000);
            for (unsigned word : s.raw) len = appendf(buf,len,cap," %08X",word);
            len = appendf(buf, len, cap, "\n");
        }
    }

    const PlayerSnap ps = readPlayer();
    if (!ps.tickUs) {
        len = appendf(buf, len, cap, "player: none (no world loaded since ZeroM started)\n");
    } else {
        /* %f of doubles: sceClibVsnprintf handles them; print with one decimal */
        len = appendf(buf, len, cap, "player: pos %.1f %.1f %.1f look %.0f %.0f dim %d hp %.1f slot %d held", ps.x, ps.y,
                      ps.z, (double)ps.yaw, (double)ps.pitch, ps.dim, (double)ps.hp, ps.slot);
        len = (ps.slot >= 0 && ps.slot < 9) ? fmtItem(ps, buf, len, cap, ps.slot) : appendf(buf, len, cap, " ?");
        len = appendf(buf, len, cap, "\nhotbar:");
        for (int i = 0; i < 9; i++) len = fmtItem(ps, buf, len, cap, i);
        unsigned age = nowUs() - ps.tickUs;
        len = appendf(buf, len, cap, "\ntick: %u.%02u s ago%s\n", age / 1000000, (age / 10000) % 100,
                      age > 1000000 ? " (not in a world / paused)" : "");
    }

    if (devstate_in_world()) {
        int bars = devstate_boss_bars();
        if (bars) len = appendf(buf, len, cap, "boss bars: %d\n", bars);
        int pick = __atomic_load_n(&target, __ATOMIC_RELAXED);
        int code = pick & 0xffff;
        const char *label = zerom_block_name(devtarget::labelCode(pick));
        if (code > 0)
            len = appendf(buf, len, cap, "target: %d:%d %s\n", code >> 4, code & 15, label ? label : "(unlabelled)");
        else
            len = appendf(buf, len, cap, "target: none\n");
        char details[BLOCK_STATUS_SIZE];
        if (target_details(details)) len = appendf(buf, len, cap, "details: %s\n", details);
    }
    if (const int *p = static_cast<const int *>(getService("extras.pointer.v1")))      // the last bag, chest or machine screen
        if (p[3]) len = appendf(buf, len, cap, "pointer: %d %d section %d, tick %d, helped %d\n", p[0], p[1], p[2], p[3], p[4]);
    unsigned sample = __atomic_load_n(&frameSample, __ATOMIC_RELAXED);
    unsigned fps = sample >> 16;
    if (sample)
        len = appendf(buf, len, cap, "display: %u.%u fps, longest gap %u ms\n", fps / 10, fps % 10, sample & 65535);
    SceKernelFreeMemorySizeInfo mem = {};
    mem.size = sizeof mem;
    if (sceKernelGetFreeMemorySize(&mem) >= 0)
        len = appendf(buf, len, cap, "free: user %d KiB, CDRAM %d KiB\n", mem.size_user / 1024, mem.size_cdram / 1024);
    *text = buf;
    return len;
}

extern "C" int devstate_write(const char *path, int rawLayers)
{
    const char *buf;
    int len = devstate_snapshot(&buf, rawLayers);
    SceUID fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
    if (fd < 0) return fd;
    int n = sceIoWrite(fd, buf, len);
    return sceIoClose(fd) < 0 || n != len ? -1 : len;
}
