#pragma once
#include <string.h>

// One script thread submits one command and waits for its result before
// continuing. A pending command must never survive a timed-out script and
// then run on the next world. Only the server can claim and run it.
struct DevRequest {
    enum State { IDLE, QUEUED, RUNNING, READY };
    unsigned state;
    char command[96], result[768]; // 40 server inventory slots with id, count, damage and tag flag

    bool submit(const char *line)
    {
        unsigned old = __atomic_load_n(&state, __ATOMIC_ACQUIRE);
        if (old == RUNNING || old == QUEUED || !line || strlen(line) >= sizeof command) return false;
        memcpy(command, line, strlen(line) + 1);
        result[0] = 0;
        __atomic_store_n(&state, QUEUED, __ATOMIC_RELEASE);
        return true;
    }
    bool claim()
    {
        if (__atomic_load_n(&state, __ATOMIC_RELAXED) != QUEUED) return false;
        unsigned expect = QUEUED;
        return __atomic_compare_exchange_n(&state, &expect, RUNNING, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED);
    }
    bool cancel()
    {
        unsigned expect = QUEUED;
        return __atomic_compare_exchange_n(&state, &expect, IDLE, false, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED);
    }
    void finish() { __atomic_store_n(&state, READY, __ATOMIC_RELEASE); }
    const char *response() const
    {
        return __atomic_load_n(&state, __ATOMIC_ACQUIRE) == READY ? result : nullptr;
    }
};
