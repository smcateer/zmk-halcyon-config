/*
 * Copyright (c) 2026 Tadashi Kadowaki
 * SPDX-License-Identifier: MIT
 *
 */
#define DT_DRV_COMPAT zmk_ble_mouse_host
#include <zephyr/device.h>
#include <zephyr/input/input.h>
#include <zephyr/dt-bindings/input/input-event-codes.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/matrix.h>
#include "../config/kyria.h"
#include "em06_motion.h"
#include "kyria_zoom.h"
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_KYRIA_STATUS)
#include "kyria_text.h"
#endif
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <string.h>
#include <zmk/ble_mouse_host.h>
#include "em06_report.h"
#include "em06_internal.h"

static const struct device *const mh_dev = DEVICE_DT_INST_GET(0);

static uint8_t prev_buttons;
static uint8_t prev_modifiers;
static atomic_t release_pending;
static atomic_t report_epoch;

uint32_t em06_scroll_epoch(void) {
    return (uint32_t)atomic_get(&report_epoch);
}
/* ---- input injection (runs on a work queue, never in the BT RX thread) -- */

struct raw_rep {
    atomic_val_t epoch;
    int64_t timestamp;
    uint8_t len;
    uint8_t buf[8];
};

K_MSGQ_DEFINE(rep_q, sizeof(struct raw_rep), 64, 4);

/* Dedicated EM06 positions M0..M7 come from the combined physical layout.
 * HID report bit order is left, right, middle, back, forward; it is
 * independent of the physical EM06 button addresses. */
BUILD_ASSERT(ZMK_KEYMAP_LEN == KYRIA_POSITION_COUNT, "Expected combined Kyria/EM06 layout");
static const uint8_t mouse_positions[] = {M6, M4, M5, M2, M1};
static struct em06_motion motion;
static void position_event(uint8_t position, bool pressed, int64_t timestamp) {
    raise_zmk_position_state_changed((struct zmk_position_state_changed){
        .source = ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL,
        .position = position, .state = pressed, .timestamp = timestamp,
    });
}

static void apply_buttons(uint8_t buttons, int64_t timestamp) {
    uint8_t changed = (buttons ^ prev_buttons) & 0x1f;
    prev_buttons = buttons;
    for (int b = 0; b < 5; b++) {
        if (changed & BIT(b)) {
            position_event(mouse_positions[b], (buttons & BIT(b)) != 0, timestamp);
        }
    }
}

static void apply_modifier(uint8_t mods, int64_t timestamp) {
    mods &= 1; /* only the dedicated side button is mapped */
    if (mods != prev_modifiers) {
        prev_modifiers = mods;
        position_event(M7, mods != 0, timestamp);
    }
}

static void emit_motion(int dx, int dy, int wheel, int pan) {
    int remaining = !!dx + !!dy + !!wheel + !!pan;
    if (dx) input_report_rel(mh_dev, INPUT_REL_X, dx, --remaining == 0, K_NO_WAIT);
    if (dy) input_report_rel(mh_dev, INPUT_REL_Y, dy, --remaining == 0, K_NO_WAIT);
    if (wheel) input_report_rel(mh_dev, INPUT_REL_WHEEL, wheel, --remaining == 0, K_NO_WAIT);
    if (pan) input_report_rel(mh_dev, INPUT_REL_HWHEEL, pan, --remaining == 0, K_NO_WAIT);
}

static void emit_zoom(int steps, atomic_val_t epoch) {
    int direction = steps > 0 ? 1 : -1;
    while (steps && epoch == atomic_get(&report_epoch)) {
        kyria_zoom_step(direction);
        steps -= direction;
    }
}

static void release_all_buttons(void) {
    em06_motion_reset(&motion);
    apply_buttons(0, k_uptime_get());
    apply_modifier(0, k_uptime_get());
}

static void parse_and_inject(const struct raw_rep *r) {
    /* The exact captured EM06 descriptor is required before subscribing.
     * Its three input payloads have distinct lengths (7, 8, 2 bytes).
     * HOGP strips the report ID; boot characteristics are never subscribed. */
    struct em06_report decoded;
    if (!em06_decode(r->buf, r->len, &decoded)) return;
    if (decoded.kind == EM06_MOUSE) {
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_KYRIA_STATUS)
        // M5 only produces a position event on tap release. Interrupt at press.
        if ((decoded.buttons & BIT(2)) && !motion.middle_down) kyria_type_cancel();
#endif
        // M5 is a gesture: tap produces the normal middle position event;
        // held motion becomes discrete zoom chords, without a middle drag.
        apply_buttons(decoded.buttons & ~BIT(2), r->timestamp);
        struct em06_motion_result m = em06_motion_update(
            &motion, (decoded.buttons & BIT(2)) != 0, decoded.x, decoded.y,
            decoded.wheel, decoded.pan, r->timestamp);
        if (m.middle_tap) {
            position_event(M5, true, r->timestamp);
            position_event(M5, false, r->timestamp);
        }
        if (m.zoom_steps) emit_zoom(m.zoom_steps, r->epoch);
#if !IS_ENABLED(CONFIG_ZMK_POINTING_SMOOTH_SCROLLING)
        m.wheel = em06_scale_half(m.wheel, &motion.wheel_remainder);
        m.pan = em06_scale_half(m.pan, &motion.pan_remainder);
#endif
        emit_motion(m.x, m.y, m.wheel, m.pan);
    } else if (decoded.kind == EM06_KEYBOARD) {
        apply_modifier(decoded.modifiers, r->timestamp);
    }
    /* Consumer controls and all keyboard keycodes are deliberately ignored. */
}

static void rep_work_cb(struct k_work *work) {
    ARG_UNUSED(work);
    struct raw_rep r;
    for (;;) {
        if (atomic_cas(&release_pending, 1, 0)) release_all_buttons();
        if (k_msgq_get(&rep_q, &r, K_NO_WAIT) != 0) break;
        if (r.epoch == atomic_get(&report_epoch)) parse_and_inject(&r);
    }
}
static K_WORK_DEFINE(rep_work, rep_work_cb);

void em06_input_reset(void) {
    atomic_inc(&report_epoch);
    k_msgq_purge(&rep_q);
    atomic_set(&release_pending, 1);
    k_work_submit(&rep_work);
}

int em06_input_submit(const void *data, uint8_t len, int64_t timestamp, uint32_t epoch) {
    struct raw_rep r = {.epoch = (atomic_val_t)epoch, .timestamp = timestamp, .len = len};
    if (len > sizeof(r.buf)) return -EINVAL;
    memcpy(r.buf, data, len);
    if (k_msgq_put(&rep_q, &r, K_NO_WAIT)) return -ENOMEM;
    k_work_submit(&rep_work);
    return 0;
}
