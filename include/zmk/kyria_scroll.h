/* Signed, per-axis conversion from source counts to negotiated HID counts. */
#pragma once
#include <stdint.h>
#include <stdbool.h>

struct kyria_scroll_axis {
    int remainder;
    unsigned multiplier, endpoint;
    uint32_t epoch;
    bool initialized;
};

/* Source divisor 2 means each incoming count represents half a detent.
 * Feature value 0..15 maps linearly to multiplier 1..16. */
static inline int16_t kyria_scroll_scale(struct kyria_scroll_axis *axis,
                                         int32_t value, unsigned divisor,
                                         unsigned multiplier, unsigned endpoint,
                                         uint32_t epoch) {
    if (!axis->initialized || axis->multiplier != multiplier ||
        axis->endpoint != endpoint || axis->epoch != epoch) {
        *axis = (struct kyria_scroll_axis){.multiplier = multiplier,
            .endpoint = endpoint, .epoch = epoch, .initialized = true};
    }
    int64_t total = (int64_t)value * multiplier + axis->remainder;
    int64_t out = total / divisor;
    axis->remainder = (int)(total - out * divisor);
    if (out > INT16_MAX) return INT16_MAX;
    if (out < INT16_MIN) return INT16_MIN;
    return (int16_t)out;
}
