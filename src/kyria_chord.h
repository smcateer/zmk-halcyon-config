#pragma once
#include <stdbool.h>

// One explicit modifier reference. Bypass keycode listeners which can defer
// a modifier until after the wheel has already gone out.
struct chord_ops {
    void (*control)(bool acquire);
    int (*keyboard)(void);
    void (*wheel)(int detent);
};

static inline void zoom_chord(const struct chord_ops *ops, int detent) {
    ops->control(true);
    if (!ops->keyboard()) ops->wheel(detent);
    ops->control(false);
    ops->keyboard();
}
