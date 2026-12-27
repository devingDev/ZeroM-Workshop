#pragma once

// A menu, mod callback or game hook can all produce work. One thread
// consumes a snapshot of each queue per frame or tick. Callbacks run with
// the queue unlocked and may enqueue more work for the next snapshot.
// Include after the ZeroMTask declaration in gamemod.h.
typedef struct {
    ZeroMTask fn;
    void *arg;
} TaskSlot;

typedef struct {
    TaskSlot *slots;
    unsigned capacity, head, tail;
    int lock;
} TaskQueue;

#define TASK_QUEUE_INIT(slots) { slots, sizeof(slots)/sizeof((slots)[0]), 0, 0, 0 }

static int taskSubmit(TaskQueue *q, ZeroMTask task, void *arg)
{
    if (!task) return -1;
    while (__atomic_exchange_n(&q->lock,1,__ATOMIC_ACQUIRE))
        ;
    unsigned head = __atomic_load_n(&q->head,__ATOMIC_RELAXED);
    int full = head - __atomic_load_n(&q->tail,__ATOMIC_ACQUIRE) >= q->capacity;
    if (!full) {
        TaskSlot *slot = &q->slots[head % q->capacity];
        slot->fn = task;
        slot->arg = arg;
        __atomic_store_n(&q->head,head+1,__ATOMIC_RELEASE);
    }
    __atomic_store_n(&q->lock,0,__ATOMIC_RELEASE);
    return full ? -1 : 0;
}

static void taskRunBatch(TaskQueue *q)
{
    const unsigned end = __atomic_load_n(&q->head,__ATOMIC_ACQUIRE);
    unsigned tail = __atomic_load_n(&q->tail,__ATOMIC_RELAXED);
    while (tail != end) {
        TaskSlot next = q->slots[tail % q->capacity];
        __atomic_store_n(&q->tail,++tail,__ATOMIC_RELEASE);
        next.fn(next.arg);
    }
}
