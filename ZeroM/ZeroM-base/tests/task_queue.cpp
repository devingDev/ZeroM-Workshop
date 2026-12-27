#include <atomic>
#include <cassert>
#include <climits>
#include <cstdio>
#include <thread>

typedef void (*ZeroMTask)(void*);
#include "../include/task_queue.h"

static TaskSlot slots[16];
static TaskQueue queue = TASK_QUEUE_INIT(slots);
static unsigned portals;

static void repeat(void *arg)
{
    assert(arg == &portals);
    if (++portals < 100) assert(!taskSubmit(&queue,repeat,arg));
}

static const unsigned producers = 4, count = 10000;
struct Job { unsigned source, id; };
static Job jobs[producers][count];
static unsigned nextJob[producers];
static void consume(void *arg)
{
    auto *job = static_cast<Job *>(arg);
    assert(job->source < producers && job->id == nextJob[job->source]++);
}

int main()
{
    assert(taskSubmit(&queue,nullptr,nullptr) == -1);
    // Both counters must wrap inside the first batch.
    queue.head = queue.tail = UINT_MAX-8;
    assert(!taskSubmit(&queue,repeat,&portals));
    for (unsigned i=0; i<15; ++i) {
        jobs[0][i] = {0,i};
        assert(!taskSubmit(&queue,consume,&jobs[0][i]));
    }
    assert(taskSubmit(&queue,repeat,&portals) == -1);
    for (unsigned frame=1; frame<=100; ++frame) {
        taskRunBatch(&queue);
        assert(portals == frame && nextJob[0] == 15);
    }
    assert(queue.head == queue.tail);
    nextJob[0] = 0;

    std::atomic<unsigned> done(0);
    std::thread threads[producers];
    for (unsigned i=0; i<producers; ++i) threads[i] = std::thread([&,i]() {
        for (unsigned j=0; j<count; ++j) {
            jobs[i][j] = {i,j};
            while (taskSubmit(&queue,consume,&jobs[i][j]) != 0) std::this_thread::yield();
        }
        ++done;
    });
    while (done.load() < producers) {
        taskRunBatch(&queue);
        std::this_thread::yield();
    }
    for (auto &t : threads) t.join();
    taskRunBatch(&queue);
    for (unsigned actual : nextJob) assert(actual == count);
    assert(queue.head == queue.tail);
    puts("PASS  100 portal ticks, full queue and index wrap, 4 concurrent producers, 40,000 ordered tasks");
}
