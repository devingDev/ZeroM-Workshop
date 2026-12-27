// Developer timing of the scheduled work: Pipez "Status (log)" prints it and starts again.
struct WorkTime { const char *name; uint32_t runs, us, worst; };
static WorkTime workTimes[] = {{"pull pipes"},{"importers"},{"exporters"},{"machine inserts"},{"machine pulls"}};
enum { WORK_PULL, WORK_IMPORT, WORK_EXPORT, WORK_INSERT, WORK_TAKE };
struct WorkTimer {
    WorkTime &w;
    uint32_t start;
    explicit WorkTimer(int kind) : w(workTimes[kind]), start(sceKernelGetProcessTimeLow()) {}
    ~WorkTimer()
    {
        const uint32_t us = sceKernelGetProcessTimeLow() - start;
        ++w.runs;
        w.us += us;
        if (us > w.worst) w.worst = us;
    }
};
static uint32_t workSince;
static void logWork()
{
    const uint32_t now = sceKernelGetProcessTimeLow(), ms = (now - workSince) / 1000;
    for (auto &w : workTimes) {
        if (w.runs) LOG("work %s: %u runs, %u us each, worst %u, %u us per second",w.name,w.runs,w.us / w.runs,w.worst,
                        ms ? (unsigned)((uint64_t)w.us * 1000 / ms) : 0u);
        w.runs = w.us = w.worst = 0;
    }
    workSince = now;
}
