#ifndef VITANUM_TRACE_QUEUE_H
#define VITANUM_TRACE_QUEUE_H
#include <stdatomic.h>
#include <string.h>
/* One game/render producer, one low-priority file-writer consumer. Never
 * wait for the writer or overwrite an unread record. 32-bit atomics only. */
#if ATOMIC_INT_LOCK_FREE != 2
#error Trace queue requires lock-free unsigned atomics
#endif
#define VITANUM_TRACE_CAPACITY 32u
#define VITANUM_TRACE_LINE_BYTES 384u
typedef struct { unsigned stream; char text[VITANUM_TRACE_LINE_BYTES]; } VitanumTraceLine;
typedef struct {
    _Atomic unsigned writeIndex, readIndex, dropped;
    VitanumTraceLine lines[VITANUM_TRACE_CAPACITY];
} VitanumTraceQueue;
static int VitanumTraceQueue_Push(VitanumTraceQueue *q, unsigned stream, const char *text)
{
    unsigned w = atomic_load_explicit(&q->writeIndex, memory_order_relaxed);
    unsigned rd = atomic_load_explicit(&q->readIndex, memory_order_acquire);
    if (w - rd >= VITANUM_TRACE_CAPACITY) {
        atomic_fetch_add_explicit(&q->dropped, 1u, memory_order_relaxed);
        return 0;
    }
    VitanumTraceLine *line = &q->lines[w % VITANUM_TRACE_CAPACITY];
    size_t n = 0;
    while (n + 1 < VITANUM_TRACE_LINE_BYTES && text[n]) ++n;
    line->stream = stream;
    memcpy(line->text, text, n); line->text[n] = 0;
    atomic_store_explicit(&q->writeIndex, w + 1u, memory_order_release);
    return 1;
}
static int VitanumTraceQueue_Pop(VitanumTraceQueue *q, VitanumTraceLine *line)
{
    unsigned rd = atomic_load_explicit(&q->readIndex, memory_order_relaxed);
    unsigned w = atomic_load_explicit(&q->writeIndex, memory_order_acquire);
    if (rd == w) return 0;
    *line = q->lines[rd % VITANUM_TRACE_CAPACITY];
    atomic_store_explicit(&q->readIndex, rd + 1u, memory_order_release);
    return 1;
}
#endif
