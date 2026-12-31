#pragma once
#include "em06_report.h"
#include "kyria_input.h"

struct em06_buttons { uint8_t native, side; };
typedef void (*input_sink)(struct kyria_input);

// HID bit order. The side switch is the sole keyboard assignment.
static const uint8_t mouse_positions[] = {M6, M4, M5, M2, M1};

static inline void em06_edges(uint8_t *prev, uint8_t bits, const uint8_t *map,
                              struct kyria_input e, input_sink send) {
    uint8_t changed = *prev ^ bits;
    *prev = bits;
    for (unsigned i = 0; changed; i++, changed >>= 1) {
        if (!(changed & 1)) continue;
        e.edge.position = map[i];
        e.edge.down = (bits >> i) & 1;
        send(e);
    }
}

static inline void em06_adapt(struct em06_buttons *b, const struct em06_report *r,
                              uint8_t source, int64_t at, input_sink send) {
    struct kyria_input e = {.kind = KY_EDGE, .source = source, .at = at};
    const uint8_t side[] = {M7};
    if (!r) {
        e.edge.cancel = true;
        em06_edges(&b->native, 0, mouse_positions, e, send);
        em06_edges(&b->side, 0, side, e, send);
    } else if (r->kind == EM06_KEYBOARD) {
        em06_edges(&b->side, r->modifiers & 1, side, e, send);
    } else if (r->kind == EM06_MOUSE) {
        em06_edges(&b->native, r->buttons & 31, mouse_positions, e, send);
        if (r->x || r->y || r->wheel || r->pan)
            send((struct kyria_input){.kind = KY_FRAME, .source = source, .at = at,
                .frame = {r->x, r->y, r->wheel, r->pan}});
    }
}
