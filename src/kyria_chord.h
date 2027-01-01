#pragma once
#include <stdbool.h>

// One explicit modifier reference. Bypass keycode listeners which can defer
// a modifier until after the wheel has already gone out.
struct chord_ops {
    void (*control)(bool acquire);
    int (*keyboard)(void);
    void (*wheel)(int detent);
};

static inline void zoom_end(const struct chord_ops *ops, bool *active) {
    if (!*active) return;
    *active = false;
    ops->control(false);
    ops->keyboard();
}

static inline void zoom_roll(const struct chord_ops *ops, bool *active, int detent) {
    if (!*active) {
        ops->control(true);
        *active = true;
        if (ops->keyboard()) {
            zoom_end(ops, active);
            return;
        }
    }
    ops->wheel(detent);
}

static inline void zoom_chord(const struct chord_ops *ops, int detent) {
    bool active = false;
    zoom_roll(ops, &active, detent);
    zoom_end(ops, &active);
}
