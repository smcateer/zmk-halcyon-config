/*
 * Copyright (c) 2026 Tadashi Kadowaki
 * SPDX-License-Identifier: MIT
 *
 */
#define DT_DRV_COMPAT zmk_ble_mouse_host
#include <zephyr/device.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/matrix.h>
#include "../config/kyria.h"
#include "kyria_output.h"
#include "kyria_metrics.h"
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <string.h>
#include <zmk/ble_mouse_host.h>
#include "em06_report.h"
#include "em06_internal.h"

#include "em06_adapter.h"
#include "kyria_time.h"
#include "kyria_fifo.h"
#include "kyria_work.h"
static int64_t pressed_ticks[KYRIA_POSITION_COUNT];
#include "kyria_replay.h"
static struct em06_buttons buttons;
static atomic_t release_pending;
static atomic_t report_epoch;

uint32_t em06_scroll_epoch(void) {
    return (uint32_t)atomic_get(&report_epoch);
}
/* ---- input injection (runs on a work queue, never in the BT RX thread) -- */

struct raw_rep {
    atomic_val_t epoch;
    int64_t timestamp;
    uint32_t arrived;
    uint8_t len;
    uint8_t buf[8];
};

K_MSGQ_DEFINE(rep_q, sizeof(struct raw_rep), KY_CAPACITY, 4);

BUILD_ASSERT(ZMK_KEYMAP_LEN == KYRIA_POSITION_COUNT, "Expected combined Kyria/EM06 layout");

static uint32_t current_epoch;
static void deliver(struct kyria_input e) {
    e.at = e.kind == KY_EDGE ? edge_time(pressed_ticks, e.edge.position, e.edge.down, e.at)
                             : k_ticks_to_ms_floor64(e.at);
#ifdef CONFIG_KYRIA_REPLAY
    if (e.kind == KY_EDGE) replay_physical(e.edge.position, e.edge.down);
#endif
#ifdef CONFIG_KYRIA_DIAGNOSTIC
    kyria_dispatch(e);
#else
    uint32_t start = k_cycle_get_32();
    struct decision d = kyria_dispatch(e);
    if (e.kind == KY_FRAME) {
        kyria_output_frame(d.motion, current_epoch);
        kyria_sample(KY_OUTPUT, start);
    }
#endif
}

static void rep_work_cb(struct k_work *work) {
    // One complete report per turn. Give split, timeout and status work a turn.
    struct raw_rep r;
    if (atomic_cas(&release_pending, 1, 0)) {
        em06_adapt(&buttons, NULL, ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL, k_uptime_ticks(), deliver);
#ifndef CONFIG_KYRIA_DIAGNOSTIC
        kyria_output_reset();
#endif
    }
    if (k_msgq_get(&rep_q, &r, K_NO_WAIT)) return;
    kyria_sample(KY_WAIT, r.arrived);
    struct em06_report decoded;
    current_epoch = r.epoch;
    if (!atomic_get(&release_pending) && r.epoch == atomic_get(&report_epoch) &&
        em06_decode(r.buf, r.len, &decoded))
    {
        kyria_begin_input(r.arrived, NULL);
        em06_adapt(&buttons, &decoded, ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL, r.timestamp, deliver);
        kyria_end_input();
    }
    kyria_yield(work, k_msgq_num_used_get(&rep_q) != 0);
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
    r.arrived = k_cycle_get_32();
    memcpy(r.buf, data, len);
    int rc = k_msgq_put(&rep_q, &r, K_NO_WAIT);
    kyria_submit(&rep_work, k_msgq_num_used_get(&rep_q), rc, false);
    return rc ? -ENOMEM : 0;
}
