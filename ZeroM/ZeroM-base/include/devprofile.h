#pragma once
// Shared by the in-game sampler and the PC checks. Keep the hot path
// independent of SDK headers and avoid allocating a frame history.
#include <stdint.h>

namespace devprofile {

static const unsigned DEFAULT_MS = 5000, MAX_MS = 10000;

// An empty argument selects the default. Reject accidental huge waits and
// short windows that would provide misleading rates.
inline unsigned duration(const char *args)
{
    if (!*args) return DEFAULT_MS;
    if (*args != ' ') return 0;
    while (*args == ' ') ++args;
    unsigned n = 0;
    while (*args >= '0' && *args <= '9') {
        n = n * 10 + unsigned(*args++ - '0');
        if (n > MAX_MS) return 0;
    }
    return !*args && n >= 1000 ? n : 0;
}

// Rounding to tenths, including 60 Hz for a ten-second sample on armv7.
inline unsigned rate(unsigned count, unsigned usec)
{
    return usec ? unsigned((uint64_t(count) * 10000000 + usec / 2) / usec) : 0;
}

// A thread can run on one core at a time. Reject unsupported, reset or
// inconsistent counters. Allow 1 ms for time taken by the sampling calls.
inline int permille(uint64_t first, uint64_t last, unsigned usec)
{
    if (!usec || last < first || last - first > uint64_t(usec) + 1000) return -1;
    if (last - first >= usec) return 1000;
    return int(((last - first) * 1000 + usec / 2) / usec);
}

inline unsigned read(const unsigned &word)
{
    return __atomic_load_n(&word, __ATOMIC_RELAXED);
}
inline void publish(unsigned &word, unsigned value)
{
    __atomic_store_n(&word, value, __ATOMIC_RELAXED);
}

// One producer per lane. Durations at the boundaries are excluded from
// percentiles. A frame submitted after a pause still counts as one frame.
struct Lane {
    unsigned events, last, worst, thread;
    void reset()
    {
        publish(events, 0);
        publish(last, 0);
        publish(worst, 0);
        publish(thread, 0);
    }
    unsigned record(unsigned now)
    {
        const unsigned n = read(events);
        const unsigned gap = n ? now - read(last) : 0;
        publish(last, now);
        if (gap > read(worst)) publish(worst, gap);
        publish(events, n + 1);
        return gap;
    }
};

// Elapsed time in the ZeroM drawing path, including stalls. Keep separate
// counters for gameplay and the loader's menus. No timestamps are retained.
struct DrawTime {
    unsigned frames, total, worst;
    void reset()
    {
        publish(frames,0);
        publish(total,0);
        publish(worst,0);
    }
    void record(unsigned begin, unsigned end)
    {
        const unsigned elapsed = end - begin;
        publish(total,read(total) + elapsed);
        if (elapsed > read(worst)) publish(worst,elapsed);
        publish(frames,read(frames) + 1);
    }
    unsigned mean(unsigned count) const
    {
        return count ? (read(total) + count / 2) / count : 0;
    }
};

struct Gaps {
    static const unsigned OVERFLOW = 128;
    unsigned bins[OVERFLOW + 1];
    void reset()
    {
        for (unsigned &n : bins) publish(n, 0);
    }
    void record(unsigned gap)
    {
        const unsigned ms = gap / 1000 + (gap % 1000 != 0);
        unsigned &n = bins[ms < OVERFLOW ? ms : OVERFLOW];
        publish(n, read(n) + 1);
    }
    struct Summary { unsigned intervals, p95, over50; };
    Summary summary() const
    {
        Summary s = {};
        for (unsigned i = 0; i <= OVERFLOW; ++i) {
            const unsigned n = read(bins[i]);
            s.intervals += n;
            if (i > 50) s.over50 += n;
        }
        unsigned rank = (s.intervals * 95 + 99) / 100;
        for (unsigned i = 0; i <= OVERFLOW && rank; ++i) {
            const unsigned n = read(bins[i]);
            if (n >= rank) {
                s.p95 = i;
                break;
            }
            rank -= n;
        }
        return s;
    }
};
} // namespace devprofile
