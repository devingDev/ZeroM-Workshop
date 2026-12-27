#pragma once
#include <stdint.h>

// EU 1.84 LevelData. Both the Extras menu and dev console use this on the server thread.
// Daylight is separate from simulation time (machine timing, effects and scheduled ticks).
namespace daylight {
struct Change { int before, after, tickDelta; };
static inline int64_t atHour(int64_t now, bool night)
{
    int64_t phase = now % 24000;
    if (phase < 0) phase += 24000;
    return now - phase + (night ? 18000 : 6000);
}

struct Clock {
    void *level, *levelData;
    int64_t (*ticks)(void *);
    int64_t (*day)(void *);
    void (*forceDayTime)(void *,int64_t);

    bool set(bool night, Change &out) const
    {
        int64_t now = day(levelData), target = atHour(now,night);
        if (target == now) {
            out = {int(now%24000),int(now%24000),0};
            return true;
        }
        int64_t before = ticks(levelData);
        // TimeCommand::execute calls Level::forceDayTime at 81465722.
        // This queues a time update for the next 20-tick sync when the
        // native daylight cycle is off. No packet is sent by this call.
        forceDayTime(level,target);
        int64_t after = day(levelData);
        out = {int(now%24000),int(after%24000),int(ticks(levelData)-before)};
        return after == target;
    }
};

static inline void *overworldData(uintptr_t text, uintptr_t data, void **overworld = nullptr)
{
    if (!text || !data) return nullptr;
    void *server = *reinterpret_cast<void **>(data + (0x81DABBB0u - 0x81DA4000u));
    auto level = reinterpret_cast<void *(*)(void *,int)>(text + 0x807E85u);
    void *over = server ? level(server,0) : nullptr;
    if (overworld) *overworld = over;
    return over ? *reinterpret_cast<void **>(static_cast<char *>(over)+0x158) : nullptr;
}

// To any time, forward or back. Synced like the two fixed hours below.
static inline int64_t dayTime(void *levelData)
{
    return reinterpret_cast<int64_t (*)(void *)>((*static_cast<void ***>(levelData))[14])(levelData);
}
static inline bool moveTo(uintptr_t text, uintptr_t data, int64_t target)
{
    void *over = nullptr;
    if (!overworldData(text,data,&over)) return false;
    reinterpret_cast<void (*)(void *,int64_t)>(text + 0x279365u)(over,target);
    return true;
}
static inline bool set(uintptr_t text, uintptr_t data, bool night, Change &out)
{
    void *over = nullptr, *ld = overworldData(text,data,&over);
    if (!ld) return false;
    Clock clock = {over,ld,
        reinterpret_cast<int64_t (*)(void *)>((*static_cast<void ***>(ld))[13]),
        reinterpret_cast<int64_t (*)(void *)>(text + 0x2A4C9Bu),
        reinterpret_cast<void (*)(void *,int64_t)>(text + 0x279365u)};
    return clock.set(night,out);
}
}
