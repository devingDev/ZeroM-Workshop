#include "../include/devrequest.h"
#include <cassert>
#include <cstdio>
#include <thread>
#include <atomic>
#define sceClibSnprintf snprintf
#include "../include/devbag.h"

int main()
{
    DevRequest q = {};
    int rows = 0;
    auto full = [&](int i) {
        assert(i == rows++);
        return devbag::Item{1150,64,32767,true};
    };
    assert(devbag::format(q.result,sizeof q.result,80,full));
    assert(rows == 40 && strstr(q.result," 39=1150x64:32767*"));
    assert(!devbag::format(q.result,sizeof q.result,35,full) && !q.result[0]);
    rows = 0;
    assert(!devbag::format(q.result,22,36,full) && !q.result[0]);
    assert(devbag::format(q.result,sizeof q.result,40,[](int i) {
        return i == 1 ? devbag::Item{258,1,3,false} : i == 36 ? devbag::Item{313,1,7,true} : devbag::Item{};
    }));
    assert(!strcmp(q.result,"bag: 1=258x1:3 36=313x1:7*"));
    puts("PASS  Compact server inventory, 40 slots, short buffers, armour and tag flags");
    assert(!q.claim() && !q.response());
    assert(q.submit("give 265 1") && q.cancel());
    assert(!q.claim()); // server finally wakes up after the script has failed
    char tooLong[97] = {};
    memset(tooLong, 'x', sizeof tooLong - 1);
    assert(!q.submit(tooLong));
    assert(q.submit("day") && !q.submit("night") && q.claim());
    assert(!q.cancel() && !q.claim() && !q.submit("night"));
    strcpy(q.result, "day");
    q.finish();
    assert(!strcmp(q.response(), "day"));

    std::atomic<bool> stop(false);
    unsigned completed = 0, cancelled = 0;
    std::thread tick([&] {
        while (!stop.load()) {
            if (q.claim()) {
                ++completed;
                strcpy(q.result, q.command);
                q.finish();
            } else std::this_thread::yield();
        }
    });
    for (unsigned i = 0; i < 5000; ++i) {
        char value[24];
        snprintf(value, sizeof value, "request %u", i);
        assert(q.submit(value));
        if ((i % 2) && q.cancel()) ++cancelled;
        else {
            while (!q.response()) std::this_thread::yield();
            assert(!strcmp(q.response(), value));
        }
    }
    stop.store(true);
    tick.join();
    assert(cancelled + completed == 5000);
    puts("PASS  5000 server request races, timeout cancellation, late ticks, result visibility and no repeats");
}
