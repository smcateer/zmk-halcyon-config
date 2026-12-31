#pragma once
#include "kyria_encoder_state.h"
#include "kyria_motion.h"

// One displacement frame retains the sync boundary of simultaneous axes.
enum input_kind { KY_EDGE, KY_FRAME, KY_TURN };
struct kyria_input {
    int64_t at;
    enum input_kind kind;
    uint8_t source;
    union {
        struct { uint8_t position; bool down, cancel; } edge;
        struct { int16_t x, y, wheel, pan; } frame;
        struct { bool right; int ticks; } turn;
    };
};

struct routes {
    int zoom_hold;      // defer this position until tap, -1 disables
    int precision_hold; // pass through and halve movement while down
    int fast_hold;      // pass through and select fast right encoder
};

struct resolver {
    bool held[KYRIA_POSITION_COUNT];
    struct kyria_motion gesture;
    int residual_x, residual_y;
    struct encoder_state encoders;
};

enum edge_action { KY_IGNORE, KY_FORWARD, KY_TAP };
struct decision {
    enum edge_action edge;
    struct kyria_motion_result motion;
    unsigned mode;
    bool start_alt;
};

static inline bool held_at(const struct resolver *s, int p) {
    return p >= 0 && p < KYRIA_POSITION_COUNT && s->held[p];
}

static inline struct decision resolve_active(struct resolver *s, const struct routes *r,
                                            struct kyria_input e) {
    struct decision d = {0};
    switch (e.kind) {
    case KY_EDGE: {
        unsigned p = e.edge.position;
        if (p >= KYRIA_POSITION_COUNT || s->held[p] == e.edge.down) break;
        s->held[p] = e.edge.down;
        if ((int)p == r->precision_hold) s->residual_x = s->residual_y = 0;
        if ((int)p != r->zoom_hold) {
            d.edge = KY_FORWARD;
        } else if (e.edge.cancel) {
            kyria_motion_reset(&s->gesture);
        } else if (kyria_motion_update(&s->gesture, e.edge.down, 0, 0, 0, 0, e.at).middle_tap) {
            d.edge = KY_TAP;
        }
        break;
    }
    case KY_FRAME:
        d.motion = kyria_motion_update(&s->gesture, held_at(s, r->zoom_hold),
            e.frame.x, e.frame.y, e.frame.wheel, e.frame.pan, e.at);
        if (held_at(s, r->precision_hold)) {
            d.motion.x = kyria_scale_half(d.motion.x, &s->residual_x);
            d.motion.y = kyria_scale_half(d.motion.y, &s->residual_y);
        }
        break;
    case KY_TURN:
        if (!e.turn.ticks) break;
        d.mode = encoder_turn(&s->encoders, e.turn.right, &d.start_alt);
        if (!d.mode && e.turn.right && held_at(s, r->fast_hold))
            d.mode = ENC_MODE_RIGHT_FAST_SCROLL;
        break;
    }
    return d;
}

// No gesture history changes on unmodified movement. Preserve all four axes.
static inline struct decision resolve_input(struct resolver *s, const struct routes *r,
                                           struct kyria_input e) {
    if (e.kind == KY_FRAME && !held_at(s, r->zoom_hold) && !held_at(s, r->precision_hold))
        return (struct decision){.motion = {.x = e.frame.x, .y = e.frame.y,
            .wheel = e.frame.wheel, .pan = e.frame.pan}};
    return resolve_active(s, r, e);
}

extern struct resolver kyria_state;
struct decision kyria_dispatch(struct kyria_input event);
