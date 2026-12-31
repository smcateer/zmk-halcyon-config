#pragma once
#include <stdbool.h>
#include <stdint.h>

// Layer zero is Base. A zero temporary means no excursion.
struct kyria_modes {
    uint8_t persistent;
    uint8_t temporary;
    bool held;
    bool used;
    int64_t expires;
};

uint8_t modes_effective(const struct kyria_modes *s);
void modes_select(struct kyria_modes *s, uint8_t layer);
void modes_release(struct kyria_modes *s, uint8_t layer, int64_t now, int timeout);
void modes_toggle(struct kyria_modes *s, uint8_t layer);
void modes_action(struct kyria_modes *s);
void modes_expire(struct kyria_modes *s, int64_t now);

// For actions that don't immediately produce keyboard events.
void kyria_mode_action(void);

// Snapshot on demand for programmable bindings. No lock on plain motion.
struct kyria_modes kyria_mode_snapshot(void);
