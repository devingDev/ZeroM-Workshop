// Included by devstate.cpp. All SDK calls here run on the developer command thread.
namespace {

struct PoolFloor {
    SceKernelFreeMemorySizeInfo low;
    unsigned samples;
    void take()
    {
        SceKernelFreeMemorySizeInfo m = {};
        m.size = sizeof m;
        if (sceKernelGetFreeMemorySize(&m) < 0) return;
        if (!samples || low.size_user > m.size_user) low.size_user = m.size_user;
        if (!samples || low.size_cdram > m.size_cdram) low.size_cdram = m.size_cdram;
        if (!samples || low.size_phycont > m.size_phycont) low.size_phycont = m.size_phycont;
        ++samples;
    }
};

// One thread can own more than one hook. Identify duplicate thread IDs in
// the report. These counters include all the work that thread performs.
struct CpuSnap {
    SceKernelSystemInfo sys;
    SceInt64 wall;
    struct Run { unsigned uid; uint64_t ticks; } runs[LANE_COUNT];
    int cpuMHz, gpuMHz, sysResult;
    void take()
    {
        cpuMHz = scePowerGetArmClockFrequency();
        gpuMHz = scePowerGetGpuClockFrequency();
        for (unsigned i = 0; i < LANE_COUNT; ++i) {
            unsigned id = devprofile::read(lanes[i].thread);
            if (!id) continue;
            SceKernelThreadInfo info = {};
            info.size = sizeof info;
            if (sceKernelGetThreadInfo(id, &info) == 0) runs[i] = {id, info.runClocks};
        }
        sys.size = sizeof sys;
        sysResult = sceKernelGetSystemInfo(&sys);
        wall = sceKernelGetSystemTimeWide();
    }
};

int percent(char *out, int n, int cap, const char *key, int value)
{
    if (value < 0) return appendf(out, n, cap, " %s=na", key);
    return appendf(out, n, cap, " %s=%d.%d%%", key, value / 10, value % 10);
}

int writeCpu(char *out, int n, int cap, const CpuSnap &a, const CpuSnap &b, unsigned elapsed)
{
    const char *const names[] = {"display", "local", "server"};
    n = appendf(out, n, cap, "thread CPU (one core):");
    for (unsigned i = 0; i < LANE_COUNT; ++i) {
        const auto &start = a.runs[i], &end = b.runs[i];
        unsigned j = 0;
        if (start.uid && start.uid == end.uid)
            for (; j < i; ++j)
                if (start.uid == a.runs[j].uid && end.uid == b.runs[j].uid) break;
        if (j < i && start.uid && start.uid == end.uid)
            n = appendf(out, n, cap, " %s=same-as-%s", names[i], names[j]);
        else
            n = percent(out, n, cap, names[i], !start.uid || start.uid != end.uid ? -1 :
                        devprofile::permille(start.ticks, end.ticks, elapsed));
    }
    n = appendf(out, n, cap, "\nCPU idle (system):");
    // Vita affinity constants use bits 16..19. Also accept a plain index mask.
    unsigned common = a.sys.activeCpuMask & b.sys.activeCpuMask;
    unsigned mask = (common | (common >> 16)) & 15;
    if (a.sysResult < 0 || b.sysResult < 0) {
        mask = 0;
        n = appendf(out, n, cap, " unavailable (%08X/%08X)", unsigned(a.sysResult), unsigned(b.sysResult));
    } else if (!mask) {
        n = appendf(out, n, cap, " unavailable (mask %08X/%08X)", a.sys.activeCpuMask, b.sys.activeCpuMask);
    }
    for (unsigned i = 0; i < 4; ++i) {
        if (!(mask & (1u << i))) continue;
        const auto &s = a.sys.cpuInfo[i], &e = b.sys.cpuInfo[i];
        const char name[] = {char('0' + i), 0};
        bool silent = !s.idleClock && !e.idleClock && s.threadSwitchCount == e.threadSwitchCount;
        n = percent(out, n, cap, name, silent ? -1 : devprofile::permille(s.idleClock, e.idleClock, elapsed));
    }
    n = appendf(out, n, cap, "\nclock MHz (start/end):");
    if (a.cpuMHz > 0 && b.cpuMHz > 0) n = appendf(out, n, cap, " CPU=%d/%d", a.cpuMHz, b.cpuMHz);
    if (a.gpuMHz > 0 && b.gpuMHz > 0) n = appendf(out, n, cap, " GPU=%d/%d", a.gpuMHz, b.gpuMHz);
    return appendf(out, n, cap, "\n");
}

int writeMemory(char *out, int n, int cap, const PoolFloor &pool)
{
    if (pool.samples) {
        const auto &m = pool.low;
        n = appendf(out, n, cap, "free pool minima KiB (%u reads): user=%d CDRAM=%d phycont=%d\n",
                    pool.samples, m.size_user / 1024, m.size_cdram / 1024, m.size_phycont / 1024);
    }
    if (mspace) {
        SceClibMspaceStats stats = {};
        sceClibMspaceMallocStats(mspace, &stats);
        if (stats.capacity && stats.current_in_use <= stats.capacity)
            n = appendf(out, n, cap, "ZeroM heap B: used=%u peak=%u spare=%u capacity=%u\n",
                        stats.current_in_use, stats.peak_in_use,
                        stats.capacity - stats.current_in_use, stats.capacity);
    }
    // Ask only about our own four modules. memsz includes uninitialized data,
    // excludes allocator blocks, per-thread stacks and mapping/page overhead.
    n = appendf(out, n, cap, "module segments B:");
    const char *const modules[] = {"ZeroM", "mekanismmod", "pipezmod", "extrasmod"};
    for (const char *name : modules) {
        tai_module_info_t tai = {};
        tai.size = sizeof tai;
        SceKernelModuleInfo m = {};
        m.size = sizeof m;
        if (taiGetModuleInfo(name, &tai) < 0 || sceKernelGetModuleInfo(tai.modid, &m) < 0) {
            n = appendf(out, n, cap, " %s=na", name);
            continue;
        }
        unsigned bytes = 0;
        for (const auto &seg : m.segments) bytes += seg.memsz;
        n = appendf(out, n, cap, " %s=%u", name, bytes);
    }
    n = appendf(out, n, cap, "\nstorage MiB (free/total):");
    const char *const drives[] = {"ux0:", "ur0:"};
    for (const char *drive : drives) {
        SceIoDevInfo d = {};
        int io = sceIoDevctl(drive, 0x3001, nullptr, 0, &d, sizeof d);
        uint64_t total = 0, free = 0;
        int app = 0;
        if (io >= 0 && d.max_size > 0 && d.free_size >= 0 && d.free_size <= d.max_size) {
            total = d.max_size;
            free = d.free_size;
        } else {
            app = sceAppMgrGetDevInfo(drive, &total, &free);
        }
        if (app == 0 && total > 0 && free <= total)
            n = appendf(out, n, cap, " %s%u/%u", drive, unsigned(free >> 20), unsigned(total >> 20));
        else
            n = appendf(out, n, cap, " %sna(%08X/%08X)", drive, unsigned(io), unsigned(app));
    }
    return appendf(out, n, cap, "\n");
}
} // namespace

extern "C" unsigned devstate_profile_ms(const char *args)
{
    return devprofile::duration(args);
}

extern "C" void devstate_profile(char *out, int cap, unsigned ms, const volatile int *running)
{
    // No pointers to a player, scene, level or game heap cross this boundary.
    for (auto &lane : lanes) lane.reset();
    for (auto &draw : drawTimes) draw.reset();
    displayGaps.reset();
    __atomic_store_n(&profilePhase, ARM, __ATOMIC_RELEASE);
    sceKernelDelayThread(200000); // learn thread IDs without timing the warmup
    CpuSnap start = {}, end = {};
    PoolFloor pools = {};
    pools.take();
    start.take();
    __atomic_store_n(&profilePhase, MEASURE, __ATOMIC_RELEASE);
    while (*running && ms) {
        const unsigned part = ms > 250 ? 250 : ms;
        sceKernelDelayThread(part * 1000);
        pools.take();
        ms -= part;
    }
    __atomic_store_n(&profilePhase, OFF, __ATOMIC_RELEASE);
    end.take();
    if (!*running || start.wall < 0 || end.wall <= start.wall || end.wall - start.wall > 15000000) {
        appendf(out, 0, cap, "perf: sample interrupted\n");
        return;
    }
    unsigned elapsed = unsigned(end.wall - start.wall);
    unsigned rates[LANE_COUNT];
    for (unsigned i = 0; i < LANE_COUNT; ++i)
        rates[i] = devprofile::rate(devprofile::read(lanes[i].events), elapsed);
    int n = appendf(out, 0, cap, "perf %u ms: %u.%u display fps, %u.%u local ticks/s, %u.%u server player ticks/s\n",
                    elapsed / 1000, rates[0]/10, rates[0]%10, rates[1]/10, rates[1]%10, rates[2]/10, rates[2]%10);
    auto gaps = displayGaps.summary();
    if (gaps.intervals)
        n = appendf(out, n, cap, "display gaps: p95=%u%s ms worst=%u ms over50=%u/%u\n",
                    gaps.p95, gaps.p95 == devprofile::Gaps::OVERFLOW ? "+" : "",
                    (devprofile::read(lanes[DISPLAY_LANE].worst) + 999) / 1000, gaps.over50, gaps.intervals);
    for (unsigned i = 0; i < 2; ++i) {
        const auto &draw = drawTimes[i];
        unsigned count = devprofile::read(draw.frames);
        if (count)
            n = appendf(out,n,cap,"ZeroM draw %s: %u frames mean=%u us max=%u us\n",
                        i ? "panel" : "HUD",count,draw.mean(count),devprofile::read(draw.worst));
    }
    n = writeCpu(out, n, cap, start, end, elapsed);
    writeMemory(out, n, cap, pools);
}
