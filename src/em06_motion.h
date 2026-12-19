/* Experimental EM06 gesture processing, independent of Zephyr. */
#pragma once
#include <stdint.h>
#include <stdbool.h>

#define EM06_MIDDLE_TAP_MS 280
#define EM06_ZOOM_COUNTS_PER_TICK 96
#define EM06_ZOOM_MAX_STEPS_PER_REPORT 4
#define EM06_ZOOM_DEADZONE 12

struct em06_motion {
    int wheel_remainder, pan_remainder;
    int zoom_y, travel;
    int64_t middle_at;
    bool middle_down, moved;
};

struct em06_motion_result {
    int x, y, wheel, pan, zoom_steps;
    bool middle_tap;
};

/* Signed remainder preserves small movements and cancels direction reversals. */
static inline int em06_scale_half(int v, int *remainder) {
    int sum = v + *remainder;
    int out = sum / 2;
    *remainder = sum - 2 * out;
    return out;
}

static inline struct em06_motion_result em06_motion_update(
    struct em06_motion *state, bool middle, int x, int y,
    int wheel, int pan, int64_t timestamp) {
    struct em06_motion_result out = {0};
    if (middle) {
        if (!state->middle_down) {
            state->middle_at = timestamp;
            state->zoom_y = state->travel = 0;
            state->moved = false;
        }
        state->middle_down = true;
        if (!state->moved) {
            state->travel += (x < 0 ? -x : x) + (y < 0 ? -y : y);
            state->moved = state->travel >= EM06_ZOOM_DEADZONE;
        }
        state->zoom_y -= y; /* up = zoom in */
        out.zoom_steps = state->zoom_y / EM06_ZOOM_COUNTS_PER_TICK;
        state->zoom_y -= out.zoom_steps * EM06_ZOOM_COUNTS_PER_TICK;
        /* Bound shortcut bursts to avoid monopolizing the work queue. */
        if (out.zoom_steps > EM06_ZOOM_MAX_STEPS_PER_REPORT)
            out.zoom_steps = EM06_ZOOM_MAX_STEPS_PER_REPORT;
        if (out.zoom_steps < -EM06_ZOOM_MAX_STEPS_PER_REPORT)
            out.zoom_steps = -EM06_ZOOM_MAX_STEPS_PER_REPORT;
        // No pointer movement or ordinary scroll during a middle hold.
        return out;
    }
    if (state->middle_down) {
        out.middle_tap = !state->moved &&
                         timestamp - state->middle_at < EM06_MIDDLE_TAP_MS;
        state->middle_down = state->moved = false;
        state->zoom_y = state->travel = 0;
    }
    out.x = x;
    out.y = y;
    out.wheel = em06_scale_half(wheel, &state->wheel_remainder);
    out.pan = em06_scale_half(pan, &state->pan_remainder);
    return out;
}

/* A lost connection never synthesizes a middle click. */
static inline void em06_motion_reset(struct em06_motion *state) {
    *state = (struct em06_motion){0};
}
