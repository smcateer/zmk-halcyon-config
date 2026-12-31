#pragma once
#include <stdbool.h>
#include <stdint.h>

// Fixed storage supplied by the caller. Overflow invalidates the backlog
// and schedules cleanup before any more deliveries. Never evict just one up.
#define KY_CAPACITY 64
struct fifo_index {
    uint8_t first, count;
    uint32_t reset;
};
static inline int reserve_slot(struct fifo_index *q, uint32_t sources) {
    if (q->count == KY_CAPACITY) {
        q->count = 0;
        q->reset |= sources;
        return -1;
    }
    return (q->first + q->count++) % KY_CAPACITY;
}
static inline int next_slot(struct fifo_index *q) {
    if (!q->count || q->reset) return -1;
    int i = q->first;
    q->first = (i+1) % KY_CAPACITY;
    q->count--;
    return i;
}
