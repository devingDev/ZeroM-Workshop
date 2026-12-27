// Host validation of the same counter math and report formatter used on Vita.
#include "../include/devprofile.h"
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace {
enum { DISPLAY_LANE, CLIENT_LANE, SERVER_LANE, LANE_COUNT };
enum { OFF, ARM, MEASURE };
unsigned profilePhase;
devprofile::Lane lanes[LANE_COUNT];
devprofile::Gaps displayGaps;
devprofile::DrawTime drawTimes[2];
typedef int64_t SceInt64;
struct SceKernelSystemInfo {
    unsigned size, activeCpuMask;
    struct Cpu { uint64_t idleClock; unsigned threadSwitchCount; } cpuInfo[4];
};
struct SceKernelThreadInfo { unsigned size; uint64_t runClocks; };
struct SceKernelFreeMemorySizeInfo { int size, size_user, size_cdram, size_phycont; };
struct SceClibMspaceStats { unsigned capacity, peak_in_use, current_in_use; };
struct tai_module_info_t { unsigned size, modid; };
struct SceKernelModuleInfo { unsigned size; struct { unsigned memsz; } segments[4]; };
struct SceIoDevInfo { int64_t max_size, free_size; };

bool mspace = true, available = true;
unsigned now, polls;
int scePowerGetArmClockFrequency() { return 333; }
int scePowerGetGpuClockFrequency() { return 166; }
int sceKernelGetThreadInfo(unsigned uid, SceKernelThreadInfo *info)
{
    if (!available) return -1;
    info->runClocks = now / (uid == 1 ? 2 : 5);
    return 0;
}
int sceKernelGetSystemInfo(SceKernelSystemInfo *sys)
{
    if (!available) return -1;
    sys->activeCpuMask = 0x70000;
    sys->cpuInfo[0].idleClock = now / 4;
    sys->cpuInfo[1].idleClock = now;
    sys->cpuInfo[2].idleClock = now * 2; // invalid
    return 0;
}
SceInt64 sceKernelGetSystemTimeWide() { return now; }
void sceKernelDelayThread(unsigned us)
{
    if (profilePhase == ARM) {
        assert(us == 200000);
        lanes[DISPLAY_LANE].thread = lanes[CLIENT_LANE].thread = 1;
        lanes[SERVER_LANE].thread = 2;
        now += us;
        return;
    }
    assert(profilePhase == MEASURE && us <= 250000);
    for (unsigned i = 0; i < us; i += 10000) {
        if ((now + i) % 20000 == 0) {
            unsigned gap = lanes[DISPLAY_LANE].record(now + i);
            if (gap) displayGaps.record(gap);
            int panel = available && (now + i) % 100000 == 0;
            drawTimes[panel].record(now+i, now+i + (panel ? 4000 : 210));
        }
        if ((now + i) % 50000 == 0) {
            lanes[CLIENT_LANE].record(now + i);
            lanes[SERVER_LANE].record(now + i);
        }
    }
    now += us;
}
int sceKernelGetFreeMemorySize(SceKernelFreeMemorySizeInfo *m)
{
    if (!available) return -1;
    m->size_user = (++polls == 3 ? 2 : 3) << 20;
    return 0;
}
void sceClibMspaceMallocStats(bool, SceClibMspaceStats *m) { *m = {2048, 1600, 100}; }
int taiGetModuleInfo(const char *, tai_module_info_t *) { return available ? 0 : -1; }
int sceKernelGetModuleInfo(unsigned, SceKernelModuleInfo *m)
{
    m->segments[0].memsz = 512;
    m->segments[1].memsz = 128;
    return 0;
}
int sceIoDevctl(const char *drive, unsigned cmd, void *, int, SceIoDevInfo *d, int len)
{
    assert(cmd == 0x3001 && len == int(sizeof *d));
    if (strcmp(drive, "ux0:") != 0) return -1;
    d->max_size = int64_t(64) << 30;
    d->free_size = int64_t(60) << 30;
    return 0;
}
int sceAppMgrGetDevInfo(const char *drive, uint64_t *total, uint64_t *free)
{
    assert(!strcmp(drive, "ur0:"));
    if (!available) return -2;
    *total = uint64_t(2560) << 20;
    *free = uint64_t(325) << 20;
    return 0;
}
int appendf(char *dst, int n, int cap, const char *format, ...)
{
    if (n >= cap - 1) return n;
    va_list ap;
    va_start(ap, format);
    int count = vsnprintf(dst + n, cap - n, format, ap);
    va_end(ap);
    return n + count < cap ? n + count : cap - 1;
}
} // namespace

#include "../src/devprofile.inc"

int main()
{
    assert(devstate_profile_ms("") == 5000);
    assert(devstate_profile_ms(" 1000") == 1000);
    assert(devstate_profile_ms(" 10000") == 10000);
    const char *bad[] = {" 999", " 10001", " 2345x", " -1", " 1234567890123456", " ", " 1234 4567"};
    for (const char *s : bad) assert(!devstate_profile_ms(s));
    assert(devprofile::rate(600, 10000000) == 600);
    assert(devprofile::rate(0, 0) == 0);
    assert(devprofile::permille(1, 0, 10000) == -1);
    assert(devprofile::permille(1000, 5500, 5000) == 900);
    assert(devprofile::permille(0, 5001, 5000) == 1000);
    assert(devprofile::permille(0, 10000, 5000) == -1);
    devprofile::Lane lane = {};
    lane.record(0xfffffff0u);
    assert(lane.record(0x10u) == 32 && lane.worst == 32);
    devprofile::DrawTime draw = {};
    assert(draw.mean(0) == 0);
    draw.record(0xfffffff0u,0x10u);
    draw.record(1000,1033);
    assert(draw.mean(draw.frames) == 33 && draw.total == 65 && draw.worst == 33);
    draw.reset();
    assert(!draw.total && !draw.frames && !draw.worst);
    devprofile::Gaps g = {};
    assert(!g.summary().intervals);
    for (unsigned i = 0; i < 19; ++i) g.record(16667);
    g.record(50001);
    assert(g.summary().p95 == 17 && g.summary().over50 == 1);
    g.record(50000);
    assert(g.summary().p95 == 50 && g.summary().over50 == 1);
    g.reset();
    g.record(450000);
    assert(g.summary().p95 == g.OVERFLOW);

    int run = 1;
    char report[1024];
    devstate_profile(report, sizeof report, 5000, &run);
    assert(profilePhase == OFF && now == 5200000);
    assert(strstr(report, "5000 ms: 50.0 display fps, 20.0 local ticks/s, 20.0 server player ticks/s"));
    assert(strstr(report, "p95=20 ms worst=20 ms over50=0/249"));
    assert(strstr(report, "ZeroM draw HUD: 200 frames mean=210 us max=210 us"));
    assert(strstr(report, "ZeroM draw panel: 50 frames mean=4000 us max=4000 us"));
    assert(strstr(report, "display=50.0% local=same-as-display server=20.0%"));
    assert(strstr(report, "0=25.0% 1=100.0% 2=na"));
    assert(strstr(report, "CPU=333/333 GPU=166/166"));
    assert(strstr(report, "(21 reads): user=2048 CDRAM=0 phycont=0"));
    assert(strstr(report, "spare=1948 capacity=2048"));
    assert(strstr(report, "ZeroM=640"));
    assert(strstr(report, "ux0:61440/65536 ur0:325/2560\n"));
    available = mspace = false;
    devstate_profile(report, sizeof report, 1000, &run);
    assert(strstr(report, "display=na local=na server=na"));
    assert(strstr(report, "CPU idle (system): unavailable"));
    assert(!strstr(report, "draw panel") && strstr(report, "ZeroM draw HUD: 50 frames"));
    assert(strstr(report, "ur0:na(FFFFFFFF/FFFFFFFE)"));
    assert(!strstr(report, "ZeroM heap") && !strstr(report, "free pool minima"));
    run = 0;
    devstate_profile(report, sizeof report, 5000, &run);
    assert(profilePhase == OFF && strstr(report, "interrupted"));
    puts("PASS  Vita profiler bounds, clock wrap, p95, thread sharing, memory floors, units and unavailable counters");
    puts("PASS  HUD and panel draw measurements, simulated mixed frames, counter reset and clock rollover");
}
