#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "../config/kyria.h"

// Quantise a duration once. Keep ZMK's absolute millisecond time base.
static inline int64_t edge_time(int64_t *pressed, unsigned p, bool down, int64_t ticks) {
    if (down) pressed[p] = ticks;
    return k_ticks_to_ms_floor64(pressed[p]) + k_ticks_to_ms_floor64(ticks - pressed[p]);
}
