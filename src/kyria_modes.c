#include "kyria_modes.h"

uint8_t modes_effective(const struct kyria_modes *s) {
    return s->temporary ? s->temporary : s->persistent;
}

static void return_home(struct kyria_modes *s) {
    *s = (struct kyria_modes){.persistent = s->persistent};
}

void modes_select(struct kyria_modes *s, uint8_t layer) {
    // Replacing a selection also invalidates its old timeout and key-up.
    return_home(s);
    s->temporary = layer;
    s->held = true;
}

void modes_release(struct kyria_modes *s, uint8_t layer, int64_t now, int timeout) {
    if (!s->held || layer != s->temporary) return;
    if (s->used) {
        return_home(s);
    } else {
        s->held = false;
        s->expires = now + timeout;
    }
}

void modes_toggle(struct kyria_modes *s, uint8_t layer) {
    s->persistent = s->persistent == layer ? 0 : layer;
    return_home(s);
}

void modes_action(struct kyria_modes *s) {
    if (!s->temporary) return;
    if (s->held) s->used = true;
    else return_home(s);
}

void modes_expire(struct kyria_modes *s, int64_t now) {
    if (s->expires && now >= s->expires) return_home(s);
}
