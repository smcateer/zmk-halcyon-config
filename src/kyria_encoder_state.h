#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "../config/kyria.h"

struct encoder_key {
    int64_t pressed_at;
    bool down;
    bool turned;
};

struct encoder_state {
    struct encoder_key keys[ENC_MODE_RIGHT_HORIZONTAL_SCROLL + 1];
};

static inline unsigned encoder_turn(struct encoder_state *state, bool right, bool *start_alt) {
    // Retain priority for simultaneous holds. Only the selected key consumes its tap.
    static const unsigned left_modes[] = {ENC_MODE_LEFT_CTRL_TAB, ENC_MODE_LEFT_TAB};
    static const unsigned right_modes[] = {
        ENC_MODE_RIGHT_NAV_PAGE, ENC_MODE_RIGHT_NAV_VERTICAL,
        ENC_MODE_RIGHT_HORIZONTAL_SCROLL, ENC_MODE_RIGHT_FAST_SCROLL};
    const unsigned *modes = right ? right_modes : left_modes;
    unsigned n = (right ? sizeof(right_modes) : sizeof(left_modes)) / sizeof(unsigned);
    *start_alt = false;
    for (unsigned i = 0; i < n; i++) {
        struct encoder_key *key = &state->keys[modes[i]];
        if (!key->down) continue;
        *start_alt = modes[i] == ENC_MODE_LEFT_TAB && !key->turned;
        key->turned = true;
        return modes[i];
    }
    return 0;
}

enum release_action { SILENT, TAP, RELEASE_ALT };

static inline enum release_action encoder_release(struct encoder_state *state, unsigned mode,
                                                   int64_t now, int term) {
    struct encoder_key key = state->keys[mode];
    state->keys[mode] = (struct encoder_key){0};
    if (!key.down) return SILENT;
    if (key.turned) return mode == ENC_MODE_LEFT_TAB ? RELEASE_ALT : SILENT;
    return now - key.pressed_at < term ? TAP : SILENT;
}

extern struct encoder_state kyria_encoders;
