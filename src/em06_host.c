/*
 * Copyright (c) 2026 Tadashi Kadowaki
 * SPDX-License-Identifier: MIT
 *
 * BLE mouse host (central / HID-over-GATT host).
 *
 * Connects to an external BLE mouse, subscribes to its HID Input Report(s) and
 * injects the pointer events into ZMK's pointing pipeline via the Zephyr input
 * subsystem. Because the events ride ZMK's normal mouse HID path, they are sent
 * to whichever output (BLE profile / USB) the keyboard is currently using --
 * switching the keyboard's output moves the mouse with it.
 *
 * Reconnecting to a bonded mouse connects directly to its known address
 * (bt_conn_le_create, "Initiating State"), NOT by scanning: the mouse reconnects
 * via directed advertising, which this scan config never surfaces to the scan
 * callback (root-caused with an RF sniffer to a TargetA address-type mismatch),
 * so don't switch this back to a scan-then-match. Initial/fresh pairing, where
 * the mouse's address isn't known yet, does scan, matched by HID appearance
 * (see scan_cb()).
 */

#define DT_DRV_COMPAT zmk_ble_mouse_host

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/settings/settings.h>
#include <zephyr/input/input.h>
#include <zephyr/dt-bindings/input/input-event-codes.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/att.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/logging/log.h>

#include <zmk/ble.h>
#include <zmk/ble_mouse_host.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/events/keycode_state_changed.h>
#include <dt-bindings/zmk/keys.h>
#include <zephyr/sys/atomic.h>
#include <string.h>
#include <zephyr/sys/printk.h>
#include "em06_report.h"
#include "em06_motion.h"
#if IS_ENABLED(CONFIG_ZMK_POINTING_SMOOTH_SCROLLING)
#include <zmk/pointing/resolution_multipliers.h>
#endif

LOG_MODULE_REGISTER(ble_mouse_host, CONFIG_ZMK_BLE_MOUSE_HOST_LOG_LEVEL);

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

/* The virtual input device that emits the forwarded pointer events. */
DEVICE_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                      CONFIG_KERNEL_INIT_PRIORITY_DEVICE, NULL);
static const struct device *const mh_dev = DEVICE_DT_INST_GET(0);

#define MAX_REPORTS CONFIG_ZMK_BLE_MOUSE_HOST_MAX_REPORTS
#define MAX_SUBS    (MAX_REPORTS + 1) /* + boot mouse */

/* Mouse link connection parameters: low latency for responsive pointing.
 * interval 11.25-15 ms (units of 1.25 ms), latency 0, supervision 4 s. */
#define MH_CONN_PARAM BT_LE_CONN_PARAM(9, 12, 0, 400)

/* ---- state ------------------------------------------------------------- */

enum mh_mode { MH_IDLE, MH_SCAN };

static struct bt_conn *mouse_conn;
static enum mh_mode mode;
static bool connecting;
static bool disc_started;
/* True while the current connection attempt is a fresh pairing (a scan match to
 * an unknown address), false when reconnecting to the known bonded address. Lets
 * disc_service_cb() tell "a device we scanned that turned out not to be a mouse"
 * apart from "our real bonded mouse", so it only drops the bond in the former. */
static bool pairing_attempt;

static bt_addr_le_t mouse_addr;
static bool have_bond;

/* HID-over-GATT handles discovered on the mouse. */
static uint16_t svc_end;
static uint16_t proto_handle;       /* Protocol Mode (write) */
static uint16_t map_handle;         /* Report Map (read) */
static uint16_t boot_mouse_handle;  /* Boot Mouse Input Report (notify) */
static uint16_t report_handles[MAX_REPORTS];
static int n_reports;
static bool use_boot;

static struct bt_gatt_discover_params disc;
static struct bt_gatt_subscribe_params sub[MAX_SUBS];
static struct bt_gatt_discover_params sub_disc[MAX_SUBS];
static int n_subs;
static struct bt_gatt_read_params map_read;

static uint8_t prev_buttons;
static uint8_t prev_modifiers;
static bool mh_paused;
static bool pairing_requested;
static bool report_map_valid;
static bool known_map_active;
static bool pnp_verified;
static bool hid_info_verified;
static struct bt_gatt_read_params pnp_read;
static bool link_encrypted;
static bool pairing_finished;
static unsigned map_read_retries;
static unsigned diag_security_level;
static unsigned diag_bond_complete;
static unsigned diag_map_retries;
static uint16_t diag_mtu;
static unsigned diag_preflight_step;
static unsigned diag_sub_confirmed;
static uint16_t info_handle;
static bool mtu_done;
static struct bt_gatt_exchange_params mtu_exchange;
static struct bt_gatt_read_params preflight_read;
static unsigned preflight_step;
static uint16_t preflight_handles[8];
static uint8_t preflight_expected[8];
static unsigned preflight_count;
static unsigned subscribe_next;
static void start_preflight(struct bt_conn *conn);
static atomic_t release_pending;
static atomic_t report_epoch;

uint32_t em06_scroll_epoch(void) {
    return (uint32_t)atomic_get(&report_epoch);
}
/* Diagnostic state is retained after disconnect so the cause is visible. */
static const char *diag_stage = "idle";
static const char *diag_error_at = "none";
static int diag_error;
static uint16_t diag_map_len;
static int diag_map_diff = -1;
static unsigned diag_found, diag_attempted, diag_accepted;
static atomic_t diag_scans, diag_matches, diag_links, diag_rx, diag_mouse, diag_keyboard, diag_other;
static unsigned diag_last_len;
static unsigned diag_disconnect;
static unsigned diag_peer_auth, diag_peer_key_size;

static void diag_fail(const char *where, int error) {
    diag_error_at = where;
    diag_error = error;
}


static void mh_begin(void);
static void start_discovery(struct bt_conn *conn);
static void schedule_secure_discovery(void);
static void subscribe_phase(struct bt_conn *conn);
static void clear_bond(void);

/* Never call bt_conn_le_create() (which mh_begin() may do) from within a BT
 * connection callback -- doing so re-entrantly deadlocks the device. Callbacks
 * defer via this work item; non-callback contexts (mh_thread, keymap triggers)
 * call mh_begin() directly. */
static void mh_retry_work_cb(struct k_work *work) {
    ARG_UNUSED(work);
    mh_begin();
}
static K_WORK_DEFINE(mh_retry_work, mh_retry_work_cb);
/* Same, after a pause: used when bt_conn_le_create() itself fails (e.g. -EAGAIN
 * while ZMK's split central is scanning), so we don't spin on it. */
static K_WORK_DELAYABLE_DEFINE(mh_retry_later, mh_retry_work_cb);

/* ---- settings (persist the bonded mouse address) ----------------------- */

static int mh_settings_set(const char *name, size_t len, settings_read_cb read_cb, void *cb_arg) {
    if (settings_name_steq(name, "addr", NULL)) {
        ssize_t rc = read_cb(cb_arg, &mouse_addr, sizeof(mouse_addr));
        if (rc == sizeof(mouse_addr)) {
            have_bond = true;
        }
        return 0;
    }
    return -ENOENT;
}
SETTINGS_STATIC_HANDLER_DEFINE(mouse_host, "mouse_host", NULL, mh_settings_set, NULL, NULL);

/* ---- input injection (runs on a work queue, never in the BT RX thread) -- */

struct raw_rep {
    uint16_t handle;
    uint8_t is_boot;
    atomic_val_t epoch;
    int64_t timestamp;
    uint8_t len;
    uint8_t buf[20];
};

K_MSGQ_DEFINE(rep_q, sizeof(struct raw_rep), 64, 4);

/* Positions 51..58 are reserved Halcyon module slots, M1..M8. */
static const uint8_t mouse_positions[] = {57, 55, 56, 53, 52};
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
        position_event(58, mods != 0, timestamp);
    }
}

static void emit_motion(int dx, int dy, int wheel, int pan) {
    int remaining = !!dx + !!dy + !!wheel + !!pan;
    if (dx) input_report_rel(mh_dev, INPUT_REL_X, dx, --remaining == 0, K_NO_WAIT);
    if (dy) input_report_rel(mh_dev, INPUT_REL_Y, dy, --remaining == 0, K_NO_WAIT);
    if (wheel) input_report_rel(mh_dev, INPUT_REL_WHEEL, wheel, --remaining == 0, K_NO_WAIT);
    if (pan) input_report_rel(mh_dev, INPUT_REL_HWHEEL, pan, --remaining == 0, K_NO_WAIT);
}

/* Emit complete Ctrl+= / Ctrl+- chords, as on the Number layer.
 * Never latch Ctrl across reports; always pair each press with a release. */
static void emit_zoom(int steps, atomic_val_t epoch) {
    uint32_t key = steps > 0 ? LC(EQUAL) : LC(MINUS);
    int count = steps > 0 ? steps : -steps;
    for (int i = 0; i < count; i++) {
        if (epoch != atomic_get(&report_epoch)) break;
        raise_zmk_keycode_state_changed_from_encoded(key, true, k_uptime_get());
        raise_zmk_keycode_state_changed_from_encoded(key, false, k_uptime_get());
    }
}

static void release_all_buttons(void) {
    em06_motion_reset(&motion);
    apply_buttons(0, k_uptime_get());
    apply_modifier(0, k_uptime_get());
}

static uint8_t report_map[512];
static uint16_t report_map_len;

static void parse_and_inject(const struct raw_rep *r) {
    /* The exact captured EM06 descriptor is required before subscribing.
     * Its three input payloads have distinct lengths (7, 8, 2 bytes).
     * HOGP strips the report ID; boot characteristics are never subscribed. */
    struct em06_report decoded;
    if (!em06_decode(r->buf, r->len, &decoded)) return;
    if (decoded.kind == EM06_MOUSE) {
        // M6 is a gesture: tap produces the normal middle position event;
        // held motion becomes discrete zoom chords, without a middle drag.
        apply_buttons(decoded.buttons & ~BIT(2), r->timestamp);
        struct em06_motion_result m = em06_motion_update(
            &motion, (decoded.buttons & BIT(2)) != 0, decoded.x, decoded.y,
            decoded.wheel, decoded.pan, r->timestamp);
        if (m.middle_tap) {
            position_event(56, true, r->timestamp);
            position_event(56, false, r->timestamp);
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
K_WORK_DEFINE(rep_work, rep_work_cb);

static void reset_report_state(void) {
    atomic_inc(&report_epoch);
    k_msgq_purge(&rep_q);
    atomic_set(&release_pending, 1);
    k_work_submit(&rep_work);
}

/* ---- GATT notify ------------------------------------------------------- */

static uint8_t notify_cb(struct bt_conn *conn, struct bt_gatt_subscribe_params *params,
                         const void *data, uint16_t length) {
    if (conn != mouse_conn) return BT_GATT_ITER_STOP;
    if (!data) {
        LOG_INF("mouse notification unsubscribed (handle %u)", params->value_handle);
        params->value_handle = 0;
        return BT_GATT_ITER_STOP;
    }

    struct raw_rep r = {
        .handle = params->value_handle,
        .epoch = atomic_get(&report_epoch),
        .timestamp = k_uptime_get(),
        .is_boot = (params->value_handle == boot_mouse_handle),
        .len = MIN(length, sizeof(r.buf)),
    };
    atomic_inc(&diag_rx);
    diag_last_len = length;
    if (length == 7) atomic_inc(&diag_mouse);
    else if (length == 8) atomic_inc(&diag_keyboard);
    else atomic_inc(&diag_other);
    /* Linux subscribes before reading the map. Never deliver any unvalidated
     * input, even if the peer sends notifications during initialization. */
    if ((!report_map_valid && !known_map_active) || !link_encrypted || !have_bond ||
        bt_conn_get_security(conn) < BT_SECURITY_L2) return BT_GATT_ITER_CONTINUE;
    if ((params->value_handle == report_handles[0] && length != 7) ||
        (params->value_handle == report_handles[1] && length != 8) ||
        (params->value_handle == report_handles[2] && length != 2)) return BT_GATT_ITER_CONTINUE;
    if (length != 7 && length != 8 && length != 2) return BT_GATT_ITER_CONTINUE;
    memcpy(r.buf, data, r.len);
    if (k_msgq_put(&rep_q, &r, K_NO_WAIT) == 0) {
        k_work_submit(&rep_work);
    } else {
        /* Lost state transition: fail closed, release held inputs and reconnect. */
        diag_fail("report queue", -ENOMEM);
        reset_report_state();
        bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
    }
    return BT_GATT_ITER_CONTINUE;
}

/* ---- Optional Battery Service client ---------------------------------- */

/* -1 means unavailable, while 0 is a real empty-battery measurement.
 * These requests are independent of the three HID subscriptions and run
 * only after the mouse input path is ready. No polling or extra bonding. */
static atomic_t em06_battery_pct = ATOMIC_INIT(-1);
static uint16_t battery_end, battery_handle;
static bool battery_can_notify;
static struct bt_gatt_discover_params battery_disc, battery_char_disc;
static struct bt_gatt_read_params battery_uuid_read;
static const char *battery_stage = "idle";
static int battery_error, battery_notify_status;
static struct bt_gatt_discover_params battery_ccc_disc;
static struct bt_gatt_read_params battery_read;
static struct bt_gatt_subscribe_params battery_sub;

int em06_battery_level(void) {
    return (int)atomic_get(&em06_battery_pct);
}

static bool battery_link_ready(struct bt_conn *conn) {
    return conn == mouse_conn && have_bond && link_encrypted &&
           (report_map_valid || known_map_active) &&
           bt_conn_get_security(conn) >= BT_SECURITY_L2;
}

static bool battery_update(const void *data, uint16_t len) {
    int pct = em06_decode_battery(data, len);
    if (pct < 0) return false;
    atomic_set(&em06_battery_pct, pct);
    return true;
}

static uint8_t battery_notify_cb(struct bt_conn *conn,
                                struct bt_gatt_subscribe_params *params,
                                const void *data, uint16_t len) {
    ARG_UNUSED(params);
    if (!data || !battery_link_ready(conn)) return BT_GATT_ITER_STOP;
    if (battery_update(data, len)) {
        battery_stage = "notify ok";
        battery_error = 0;
    }
    return BT_GATT_ITER_CONTINUE;
}

static void battery_sub_done(struct bt_conn *conn, uint8_t err,
                             struct bt_gatt_subscribe_params *params) {
    ARG_UNUSED(params);
    if (conn != mouse_conn) return;
    battery_notify_status = err ? -(int)err : 1;
    if (err) LOG_WRN("EM06 battery notification subscription failed: %u", err);
}

static void battery_subscribe(struct bt_conn *conn) {
    if (!battery_link_ready(conn) || !battery_can_notify ||
        battery_handle >= battery_end) return;

    memset(&battery_sub, 0, sizeof(battery_sub));
    memset(&battery_ccc_disc, 0, sizeof(battery_ccc_disc));
    battery_sub.notify = battery_notify_cb;
    battery_sub.subscribe = battery_sub_done;
    battery_sub.value = BT_GATT_CCC_NOTIFY;
    battery_sub.value_handle = battery_handle;
    battery_sub.ccc_handle = BT_GATT_AUTO_DISCOVER_CCC_HANDLE;
    battery_sub.disc_params = &battery_ccc_disc;
    battery_sub.end_handle = battery_end;
    battery_sub.min_security = BT_SECURITY_L2;
    atomic_set_bit(battery_sub.flags, BT_GATT_SUBSCRIBE_FLAG_VOLATILE);
    int err = bt_gatt_subscribe(conn, &battery_sub);
    if (err) {
        battery_notify_status = err;
        LOG_WRN("EM06 battery subscribe start failed: %d", err);
    }
}

/* Optional Read By Type fallback. No hardcoded attribute handles. */
static uint8_t battery_uuid_cb(struct bt_conn *conn, uint8_t err,
                               struct bt_gatt_read_params *params,
                               const void *data, uint16_t len) {
    ARG_UNUSED(params);
    if (!battery_link_ready(conn)) return BT_GATT_ITER_STOP;
    if (!err && battery_update(data, len)) {
        battery_stage = "uuid ok";
        battery_error = 0;
    } else {
        battery_stage = "uuid fail";
        battery_error = err ? err : -EINVAL;
    }
    battery_subscribe(conn);
    return BT_GATT_ITER_STOP;
}

static void battery_read_by_uuid(struct bt_conn *conn) {
    if (!battery_link_ready(conn)) return;
    battery_stage = "uuid read";
    memset(&battery_uuid_read, 0, sizeof(battery_uuid_read));
    battery_uuid_read.func = battery_uuid_cb;
    battery_uuid_read.handle_count = 0;
    battery_uuid_read.by_uuid.uuid = BT_UUID_BAS_BATTERY_LEVEL;
    battery_uuid_read.by_uuid.start_handle = 1;
    battery_uuid_read.by_uuid.end_handle = 0xffff;
    int err = bt_gatt_read(conn, &battery_uuid_read);
    if (err) {
        battery_stage = "uuid start";
        battery_error = err;
        battery_subscribe(conn);
    }
}

static uint8_t battery_read_cb(struct bt_conn *conn, uint8_t err,
                              struct bt_gatt_read_params *params,
                              const void *data, uint16_t len) {
    ARG_UNUSED(params);
    if (!battery_link_ready(conn)) return BT_GATT_ITER_STOP;
    if (!err && battery_update(data, len)) {
        battery_stage = "read ok";
        battery_error = 0;
        battery_subscribe(conn);
    } else {
        battery_error = err ? err : -EINVAL;
        LOG_WRN("EM06 battery read failed: %d", battery_error);
        battery_read_by_uuid(conn);
    }
    return BT_GATT_ITER_STOP;
}

static uint8_t battery_char_cb(struct bt_conn *conn,
                              const struct bt_gatt_attr *attr,
                              struct bt_gatt_discover_params *params) {
    ARG_UNUSED(params);
    if (!battery_link_ready(conn)) return BT_GATT_ITER_STOP;
    if (!attr) {
        battery_error = -ENOENT;
        battery_read_by_uuid(conn);
        return BT_GATT_ITER_STOP;
    }
    const struct bt_gatt_chrc *chrc = attr->user_data;
    battery_handle = chrc->value_handle;
    battery_can_notify = (chrc->properties & BT_GATT_CHRC_NOTIFY) != 0;
    if (chrc->properties & BT_GATT_CHRC_READ) {
        memset(&battery_read, 0, sizeof(battery_read));
        battery_read.func = battery_read_cb;
        battery_read.handle_count = 1;
        battery_read.single.handle = battery_handle;
        battery_stage = "handle read";
        int err = bt_gatt_read(conn, &battery_read);
        if (!err) return BT_GATT_ITER_STOP;
        battery_error = err;
        LOG_WRN("EM06 battery read start failed: %d", err);
    }
    battery_read_by_uuid(conn);
    return BT_GATT_ITER_STOP;
}

static uint8_t battery_service_cb(struct bt_conn *conn,
                                 const struct bt_gatt_attr *attr,
                                 struct bt_gatt_discover_params *params) {
    ARG_UNUSED(params);
    if (!battery_link_ready(conn)) return BT_GATT_ITER_STOP;
    if (!attr) {
        battery_error = -ENOENT;
        battery_read_by_uuid(conn);
        return BT_GATT_ITER_STOP;
    }
    const struct bt_gatt_service_val *service = attr->user_data;
    battery_end = service->end_handle;
    memset(&battery_char_disc, 0, sizeof(battery_char_disc));
    battery_char_disc.uuid = BT_UUID_BAS_BATTERY_LEVEL;
    battery_char_disc.func = battery_char_cb;
    battery_char_disc.start_handle = attr->handle + 1;
    battery_char_disc.end_handle = battery_end;
    battery_char_disc.type = BT_GATT_DISCOVER_CHARACTERISTIC;
    battery_stage = "char disc";
    int err = bt_gatt_discover(conn, &battery_char_disc);
    if (err) {
        battery_error = err;
        LOG_WRN("EM06 battery characteristic discovery failed: %d", err);
        battery_read_by_uuid(conn);
    }
    return BT_GATT_ITER_STOP;
}

static void start_battery_discovery(struct bt_conn *conn) {
    if (!battery_link_ready(conn)) return;
    battery_stage = "service disc";
    battery_error = battery_notify_status = 0;
    battery_handle = battery_end = 0;
    battery_can_notify = false;
    memset(&battery_disc, 0, sizeof(battery_disc));
    battery_disc.uuid = BT_UUID_BAS;
    battery_disc.func = battery_service_cb;
    battery_disc.start_handle = 1;
    battery_disc.end_handle = 0xffff;
    battery_disc.type = BT_GATT_DISCOVER_PRIMARY;
    int err = bt_gatt_discover(conn, &battery_disc);
    if (err) {
        battery_error = err;
        LOG_WRN("EM06 battery service discovery failed: %d", err);
        battery_read_by_uuid(conn);
    }
}

/* ---- GATT discovery ---------------------------------------------------- */

static void do_subscribes(struct bt_conn *conn);

static void map_retry_fn(struct k_work *work) {
    ARG_UNUSED(work);
    if (mouse_conn && link_encrypted && pairing_finished && have_bond) {
        subscribe_phase(mouse_conn);
    }
}
static K_WORK_DELAYABLE_DEFINE(map_retry, map_retry_fn);

static uint8_t read_map_cb(struct bt_conn *conn, uint8_t err,
                           struct bt_gatt_read_params *params, const void *data,
                           uint16_t length) {
    if (conn != mouse_conn) return BT_GATT_ITER_STOP;
    if (!err && data && length) {
        uint16_t cp = MIN(length, (uint16_t)(sizeof(report_map) - report_map_len));
        memcpy(report_map + report_map_len, data, cp);
        report_map_len += cp;
        return BT_GATT_ITER_CONTINUE; /* keep reading (blob) until the full map is returned */
    }

    diag_map_len = report_map_len;
    diag_map_diff = -1;
    for (unsigned i = 0; i < MIN(report_map_len, sizeof(em06_report_map)); i++) {
        if (report_map[i] != em06_report_map[i]) { diag_map_diff = i; break; }
    }
    if (err) {
        diag_fail("map read att", err);
        if (map_read_retries++ < 3) {
            diag_map_retries++;
            diag_stage = "retrying map read";
            k_work_reschedule(&map_retry, K_MSEC(700));
        } else {
            /* The live map is unavailable, not a mismatched map. Use the
             * exact profile captured on Linux only for this known EM06
             * hardware/firmware identity and checked input layout.
             * Never allow a partial or mismatching live descriptor. */
            if (em06_known_map_allowed(err, report_map_len, pnp_verified,
                                       hid_info_verified, diag_preflight_step == 8,
                                       diag_sub_confirmed == 3,
                                       link_encrypted && have_bond &&
                                       pairing_finished &&
                                       bt_conn_get_security(conn) >= BT_SECURITY_L2)) {
                known_map_active = true;
                diag_stage = "ready known map";
                LOG_WRN("EM06 using captured map; live read returned ATT 0x05");
                start_battery_discovery(conn);
            } else {
                diag_stage = "map read failed";
            }
        }
        return BT_GATT_ITER_STOP;
    }
    report_map_valid = report_map_len == sizeof(em06_report_map) &&
                       memcmp(report_map, em06_report_map, sizeof(em06_report_map)) == 0;
    if (!report_map_valid) {
        diag_fail("map mismatch", -EINVAL);
        diag_stage = "map rejected";
        LOG_ERR("EM06 report map mismatch; refusing input");
        mh_paused = true;
        pairing_requested = false;
        clear_bond();
        bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
        return BT_GATT_ITER_STOP;
    }
    known_map_active = false;
    diag_stage = "ready";
    diag_error_at = "none";
    diag_error = 0;
    start_battery_discovery(conn);
    return BT_GATT_ITER_STOP;
}

/* Validate input report references before enabling CCC notifications, as
 * observed in the Linux trace. The exact descriptor is still mandatory
 * before forwarding any data. */
static void subscribe_one(struct bt_conn *conn);

static void subscription_done(struct bt_conn *conn, uint8_t err,
                              struct bt_gatt_subscribe_params *params) {
    ARG_UNUSED(params);
    if (conn != mouse_conn) return;
    if (err) {
        diag_fail("subscribe att", err);
        diag_stage = "subscribe failed";
        return;
    }
    diag_sub_confirmed++;
    subscribe_next++;
    subscribe_one(conn);
}

static void subscribe_one(struct bt_conn *conn) {
    if (subscribe_next == (unsigned)n_reports) {
        subscribe_phase(conn);
        return;
    }
    unsigned i = subscribe_next;
    sub[i].notify = notify_cb;
    sub[i].subscribe = subscription_done;
    sub[i].value = BT_GATT_CCC_NOTIFY;
    sub[i].value_handle = report_handles[i];
    /* The captured EM06 layout places Report Reference at +1, CCC at +2.
     * The preflight verifies the reference; auto-discovery locates CCC. */
    sub[i].ccc_handle = BT_GATT_AUTO_DISCOVER_CCC_HANDLE;
    sub[i].disc_params = &sub_disc[i];
    sub[i].end_handle = report_handles[i] + 2;
    sub[i].min_security = BT_SECURITY_L2;
    atomic_set_bit(sub[i].flags, BT_GATT_SUBSCRIBE_FLAG_VOLATILE);
    diag_attempted++;
    int err = bt_gatt_subscribe(conn, &sub[i]);
    if (err) {
        diag_fail("subscribe start", err);
        diag_stage = "subscribe failed";
        return;
    }
    n_subs = i + 1;
    diag_accepted++;
}

static void do_subscribes(struct bt_conn *conn) {
    diag_stage = "subscribing";
    diag_attempted = diag_accepted = diag_sub_confirmed = 0;
    subscribe_next = n_subs = 0;
    use_boot = false;
    subscribe_one(conn);
}

static void preflight_next(struct bt_conn *conn);
static uint8_t preflight_cb(struct bt_conn *conn, uint8_t err,
                            struct bt_gatt_read_params *params, const void *data,
                            uint16_t len) {
    ARG_UNUSED(params);
    if (conn != mouse_conn) return BT_GATT_ITER_STOP;
    if (err || !data || len != preflight_expected[preflight_step]) {
        diag_fail("preflight read", err ? err : -EINVAL);
        diag_stage = "preflight failed";
        return BT_GATT_ITER_STOP;
    }
    const uint8_t *bytes = data;
    if (preflight_step == 0) {
        hid_info_verified = em06_hid_info_matches(bytes, len);
    }
    if (preflight_step == 1 && bytes[0] != 1) {
        diag_fail("protocol mode", bytes[0]);
        diag_stage = "preflight failed";
        return BT_GATT_ITER_STOP;
    }
    if (preflight_step >= 3 && (preflight_step & 1) &&
        (bytes[0] != (preflight_step - 1) / 2 || bytes[1] != 1)) {
        diag_fail("report reference", -EINVAL);
        diag_stage = "preflight failed";
        return BT_GATT_ITER_STOP;
    }
    preflight_step++;
    preflight_next(conn);
    return BT_GATT_ITER_STOP;
}

static void preflight_next(struct bt_conn *conn) {
    diag_preflight_step = preflight_step;
    if (preflight_step == preflight_count) {
        do_subscribes(conn);
        return;
    }
    preflight_read.func = preflight_cb;
    preflight_read.handle_count = 1;
    preflight_read.single.handle = preflight_handles[preflight_step];
    preflight_read.single.offset = 0;
    int err = bt_gatt_read(conn, &preflight_read);
    if (err) {
        diag_fail("preflight start", err);
        diag_stage = "preflight failed";
    }
}

static void prepare_preflight(struct bt_conn *conn) {
    diag_found = n_reports;
    diag_stage = "preflight";
    if (!info_handle || !proto_handle || !map_handle || n_reports != 3 ||
        report_handles[2] + 2 > svc_end) {
        diag_fail("hid layout", -EINVAL);
        diag_stage = "preflight failed";
        return;
    }
    preflight_handles[0] = info_handle;
    preflight_handles[1] = proto_handle;
    preflight_expected[0] = 4;
    preflight_expected[1] = 1;
    const uint8_t sizes[] = {7,8,2};
    for (unsigned i = 0; i < 3; i++) {
        preflight_handles[2+2*i] = report_handles[i];
        preflight_expected[2+2*i] = sizes[i];
        preflight_handles[3+2*i] = report_handles[i]+1;
        preflight_expected[3+2*i] = 2;
    }
    preflight_count = 8;
    preflight_step = 0;
    preflight_next(conn);
}

/* Read Device Information PnP ID by UUID, rather than trusting the
 * advertised device name. This is a compatibility identifier, not
 * cryptographic authentication. */
static uint8_t pnp_read_cb(struct bt_conn *conn, uint8_t err,
                           struct bt_gatt_read_params *params, const void *data,
                           uint16_t len) {
    ARG_UNUSED(params);
    if (conn != mouse_conn) return BT_GATT_ITER_STOP;
    pnp_verified = !err && data && em06_pnp_matches(data, len);
    if (!pnp_verified) {
        diag_fail("pnp read or match", err ? err : -EINVAL);
        diag_stage = "pnp failed";
        return BT_GATT_ITER_STOP;
    }
    prepare_preflight(conn);
    return BT_GATT_ITER_STOP;
}

static void start_preflight(struct bt_conn *conn) {
    diag_stage = "checking pnp";
    pnp_read.func = pnp_read_cb;
    pnp_read.handle_count = 0;
    pnp_read.by_uuid.uuid = BT_UUID_DIS_PNP_ID;
    pnp_read.by_uuid.start_handle = 1;
    pnp_read.by_uuid.end_handle = 0xffff;
    int err = bt_gatt_read(conn, &pnp_read);
    if (err) {
        diag_fail("pnp start", err);
        diag_stage = "pnp failed";
    }
}

/* Read the map only after the protocol and report references have been
 * checked and all three notification subscriptions acknowledged. */
static void subscribe_phase(struct bt_conn *conn) {
    diag_found = n_reports;
    diag_stage = "reading map";
    if (map_handle) {
        report_map_len = 0;
        report_map_valid = false;
        known_map_active = false;
        map_read.func = read_map_cb;
        map_read.handle_count = 1;
        map_read.single.handle = map_handle;
        map_read.single.offset = 0;
        int err = bt_gatt_read(conn, &map_read);
        if (err) {
            diag_fail("map read start", err);
            if (map_read_retries++ < 3) {
                diag_map_retries++;
                diag_stage = "retrying map read";
                k_work_reschedule(&map_retry, K_MSEC(700));
            } else {
                diag_stage = "map read failed";
            }
        }
    } else {
        diag_fail("no map", -ENOENT);
        LOG_ERR("EM06 has no report map");
        mh_paused = true;
        pairing_requested = false;
        clear_bond();
        bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
    }
}

static uint8_t disc_chrc_cb(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                            struct bt_gatt_discover_params *params) {
    if (!attr) {
        LOG_INF("HID characteristics: %d report(s), boot=%s, proto=%s, map=%s", n_reports,
                boot_mouse_handle ? "y" : "n", proto_handle ? "y" : "n", map_handle ? "y" : "n");
        start_preflight(conn);
        return BT_GATT_ITER_STOP;
    }

    struct bt_gatt_chrc *c = attr->user_data;
    if (!bt_uuid_cmp(c->uuid, BT_UUID_HIDS_INFO)) {
        info_handle = c->value_handle;
    } else if (!bt_uuid_cmp(c->uuid, BT_UUID_HIDS_PROTOCOL_MODE)) {
        proto_handle = c->value_handle;
    } else if (!bt_uuid_cmp(c->uuid, BT_UUID_HIDS_REPORT_MAP)) {
        map_handle = c->value_handle;
    } else if (!bt_uuid_cmp(c->uuid, BT_UUID_HIDS_BOOT_MOUSE_IN_REPORT)) {
        boot_mouse_handle = c->value_handle;
    } else if (!bt_uuid_cmp(c->uuid, BT_UUID_HIDS_REPORT)) {
        if ((c->properties & BT_GATT_CHRC_NOTIFY) && n_reports < MAX_REPORTS) {
            report_handles[n_reports++] = c->value_handle;
        }
    }
    return BT_GATT_ITER_CONTINUE;
}

static uint8_t disc_service_cb(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                               struct bt_gatt_discover_params *params) {
    if (!attr) {
        diag_fail("no hid service", -ENOENT);
        if (pairing_attempt) {
            /* We connected to a scan match that has no HID service -- a device
             * that advertised the mouse appearance but isn't one. Undo the bond
             * just formed with it and disconnect, so we never reconnect to it;
             * mh_begin() then idles until the user triggers pairing again. */
            LOG_WRN("pairing target has no HID service; not a mouse -- dropping it");
            clear_bond();
            bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
        } else {
            /* A real bonded mouse always has the service, so this is unexpected.
             * Leave the link up rather than risk a reconnect loop or wiping a
             * good bond on a transient glitch. */
            LOG_WRN("no HID service found on bonded mouse (unexpected)");
        }
        return BT_GATT_ITER_STOP;
    }

    diag_stage = "hid service found";
    struct bt_gatt_service_val *v = attr->user_data;
    svc_end = v->end_handle;
    LOG_INF("HID service handles %u..%u", attr->handle, svc_end);

    disc.uuid = NULL;
    disc.func = disc_chrc_cb;
    disc.start_handle = attr->handle + 1;
    disc.end_handle = svc_end;
    disc.type = BT_GATT_DISCOVER_CHARACTERISTIC;

    int err = bt_gatt_discover(conn, &disc);
    if (err) {
        diag_fail("characteristic discovery", err);
        LOG_ERR("characteristic discovery failed (err %d)", err);
    }
    return BT_GATT_ITER_STOP;
}

static void discovery_retry_fn(struct k_work *work) {
    ARG_UNUSED(work);
    if (mouse_conn && link_encrypted && pairing_finished && have_bond) {
        start_discovery(mouse_conn);
    }
}
static K_WORK_DELAYABLE_DEFINE(discovery_retry, discovery_retry_fn);

static void schedule_secure_discovery(void) {
    if (mouse_conn && link_encrypted && pairing_finished && have_bond && !disc_started) {
        diag_stage = "bonded settling";
        /* Legacy key distribution continues after encryption becomes active. */
        k_work_reschedule(&discovery_retry, K_MSEC(800));
    }
}

static void mtu_done_cb(struct bt_conn *conn, uint8_t err,
                        struct bt_gatt_exchange_params *params) {
    ARG_UNUSED(params);
    if (conn != mouse_conn) return;
    diag_mtu = bt_gatt_get_mtu(conn);
    if (err) {
        diag_fail("mtu exchange", err);
        diag_stage = "mtu failed";
        return;
    }
    mtu_done = true;
    k_work_reschedule(&discovery_retry, K_MSEC(30));
}

static void start_discovery(struct bt_conn *conn) {
    if (!mtu_done) {
        diag_stage = "exchange mtu";
        mtu_exchange.func = mtu_done_cb;
        int err = bt_gatt_exchange_mtu(conn, &mtu_exchange);
        if (err == -EALREADY) {
            mtu_done = true;
            diag_mtu = bt_gatt_get_mtu(conn);
        } else {
            if (err) {
                diag_fail("mtu start", err);
                diag_stage = "mtu failed";
            }
            return;
        }
    }
    if (disc_started) {
        return;
    }
    disc_started = true;
    diag_stage = "discovering hid";

    n_reports = 0;
    proto_handle = map_handle = boot_mouse_handle = info_handle = 0;
    /* Drop any layout parsed from a previous mouse. subscribe_phase() normally
     * clears this before re-reading the report map, but not if the (new) mouse
     * has no Report Map characteristic -- without this reset we would then keep
     * decoding with the old mouse's layout instead of falling back to boot. */
    report_map_valid = false;
    known_map_active = pnp_verified = hid_info_verified = false;

    disc.uuid = BT_UUID_HIDS;
    disc.func = disc_service_cb;
    disc.start_handle = 0x0001;
    disc.end_handle = 0xffff;
    disc.type = BT_GATT_DISCOVER_PRIMARY;

    /* Retry budget for THIS discovery episode. Reset once a discover request is
     * accepted (below) so the 5 attempts count per stuck episode, not once over
     * the whole device lifetime -- otherwise a handful of transient failures
     * spread across many reconnects would permanently exhaust the budget and a
     * later genuinely-recoverable failure would never be retried. */
    static uint8_t retry_count;

    int err = bt_gatt_discover(conn, &disc);
    if (err) {
        /* Transient failures (e.g. -ENOMEM from a momentarily exhausted ATT
         * request pool, more likely right after a fast reconnect) would
         * otherwise leave the mouse connected+secured but never subscribed --
         * connected but silently unresponsive. Retry a few times rather than
         * giving up on the first failure. */
        diag_fail("service discovery", err);
        disc_started = false;
        if (retry_count < 5) {
            retry_count++;
            LOG_WRN("service discovery failed (err %d); retrying shortly (%d/5)", err,
                    retry_count);
            k_work_reschedule(&discovery_retry, K_MSEC(300));
            return;
        }
        retry_count = 0;
        LOG_ERR("service discovery failed (err %d)", err);
        return;
    }
    retry_count = 0;
}

/* ---- scanning / connecting --------------------------------------------- */

/* Match the Mouse appearance (0x03C2) specifically -- NOT the whole 0x03C0-
 * 0x03CF HID range and NOT the HID service UUID (0x1812), both of which ZMK's
 * own keyboard advertising also carries, so a broader match connects to the
 * wrong device (e.g. the keyboard's own split half). */
/* Fresh pairing accepts only an exact advertised name, including scan response.
 * Validate the captured descriptor after connection before enabling any input. */
static bool is_em06_ad(struct bt_data *data, void *user_data) {
    static const char name[] = "ProtoArc EM06";
    bool *match = user_data;
    if ((data->type == BT_DATA_NAME_COMPLETE || data->type == BT_DATA_NAME_SHORTENED) &&
        data->data_len == sizeof(name) - 1 &&
        memcmp(data->data, name, sizeof(name) - 1) == 0) {
        *match = true;
    }
    return true;
}

/* The explicit scanner is shared with ZMK's split central, which keeps its own
 * "scanning" state: only ever stop a scan that we started (pairing), or the
 * split central would silently stop looking for its peripheral. */
static void mh_scan_stop(void) {
    if (mode == MH_SCAN) {
        bt_le_scan_stop();
        mode = MH_IDLE;
    }
}

static void connect_to(const bt_addr_le_t *addr) {
    static int last_create_err;

    connecting = true;
    diag_stage = "connecting";
    mh_scan_stop();

    int err = bt_conn_le_create(addr, BT_CONN_LE_CREATE_CONN, MH_CONN_PARAM, &mouse_conn);
    if (err) {
        diag_fail("connection create", err);
        if (err != last_create_err) {
            LOG_WRN("create connection failed (err %d); retrying in 1 s", err);
        }
        last_create_err = err;
        connecting = false;
        k_work_reschedule(&mh_retry_later, K_SECONDS(1));
        return;
    }
    last_create_err = 0;
}

static void scan_cb(const bt_addr_le_t *addr, int8_t rssi, uint8_t adv_type,
                    struct net_buf_simple *ad) {
    if (mouse_conn || connecting) {
        return;
    }

    /* Scanning only runs during fresh pairing (which clears any bond first), so
     * have_bond is false here -- reconnect to a known mouse uses direct connect,
     * not scanning (see mh_begin() / file header). Guard defensively: never
     * appearance-match while bonded. */
    if (have_bond) {
        return;
    }

    /* Fresh/initial pairing: broad-match by HID mouse appearance, since we
     * don't know the mouse's address ahead of time. Directed adverts carry no
     * AD payload and can't be appearance-matched, so they're intentionally not
     * accepted here -- a device we've never bonded to has nothing to reconnect
     * to us for anyway. */
    if (adv_type != BT_GAP_ADV_TYPE_ADV_IND && adv_type != BT_GAP_ADV_TYPE_SCAN_RSP) {
        return;
    }

    atomic_inc(&diag_scans);
    bool match = false;
    bt_data_parse(ad, is_em06_ad, &match);
    if (!match) {
        return;
    }

    char s[BT_ADDR_LE_STR_LEN];
    bt_addr_le_to_str(addr, s, sizeof(s));
    LOG_INF("found HID mouse %s (rssi %d), connecting", s, rssi);
    atomic_inc(&diag_matches);
    pairing_attempt = true; /* scanning only ever runs during fresh pairing */
    connect_to(addr);
}

static void scan_retry_fn(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(scan_retry, scan_retry_fn);

static void start_scan(void) {
    mode = MH_SCAN;
    diag_stage = "scanning";
    int err = bt_le_scan_start(BT_LE_SCAN_ACTIVE, scan_cb);
    if (err && err != -EALREADY) {
        /* A pairing scan can be requested while the BT stack is still busy
         * (e.g. -EBUSY), so a start can transiently fail. Retry shortly rather
         * than going silent until some other event (disconnect, another
         * pairing key press) happens to call mh_begin() again. */
        diag_fail("scan start", err);
        LOG_ERR("scan start failed (err %d); retrying shortly", err);
        k_work_reschedule(&scan_retry, K_MSEC(200));
    } else {
        LOG_INF("scanning for a HID mouse to pair");
    }
}

static void scan_retry_fn(struct k_work *work) {
    ARG_UNUSED(work);
    if (!mouse_conn && !connecting && mode == MH_SCAN) {
        start_scan();
    }
}

/* Set by zmk_ble_mouse_host_unpair() to stop reconnect/scan attempts until
 * zmk_ble_mouse_host_pair() is called. */
/* Set by the mouse_pair trigger, cleared when that pairing session ends. Gates
 * scanning for a NEW mouse: there is deliberately no automatic scan -- while
 * unbonded, mh_begin() idles until mouse_pair is pressed, so a boot-time scan
 * can't interfere with the split's own peripheral pairing. Reconnecting to an
 * already-bonded mouse is automatic (have_bond branch) and unaffected. */
/* Reconnect-failure log throttling: while the mouse sleeps, every 3 s attempt
 * fails; log the first failure of a streak, then one summary per
 * CONFIG_ZMK_BLE_MOUSE_HOST_RETRY_LOG_INTERVAL_SEC, and the recovery. */
static uint32_t fail_streak;      /* failed attempts since the last success */
static uint32_t fail_unlogged;    /* failures not yet reported */
static int64_t fail_logged_ms;    /* uptime of the last failure log line */

static bool fail_log_due(void) {
    const int64_t interval_ms =
        (int64_t)CONFIG_ZMK_BLE_MOUSE_HOST_RETRY_LOG_INTERVAL_SEC * 1000;
    return fail_streak == 1 || interval_ms == 0 ||
           k_uptime_get() - fail_logged_ms >= interval_ms;
}

static void fail_streak_end(void) {
    if (fail_streak > 1) {
        LOG_INF("mouse reconnected after %u failed attempt(s)", fail_streak);
    }
    fail_streak = 0;
    fail_unlogged = 0;
}

#if IS_ENABLED(CONFIG_ZMK_BLE_MOUSE_HOST_WAIT_FOR_SPLIT)
static void count_split_link(struct bt_conn *conn, void *data) {
    struct bt_conn_info info;

    if (conn == mouse_conn || bt_conn_get_info(conn, &info) != 0 ||
        info.role != BT_CONN_ROLE_CENTRAL || info.state != BT_CONN_STATE_CONNECTED) {
        return;
    }
    (*(int *)data)++;
}

/* Any central-role link other than the mouse is a split peripheral. */
static bool split_missing(void) {
    int n = 0;

    bt_conn_foreach(BT_CONN_TYPE_LE, count_split_link, &n);
    return n < CONFIG_ZMK_SPLIT_BLE_CENTRAL_PERIPHERALS;
}
#else
static bool split_missing(void) { return false; }
#endif

static void mh_begin(void) {
    static bool split_wait_logged;

    if (mouse_conn || connecting) {
        return;
    }
    if (mh_paused) {
        LOG_INF("mouse host paused; waiting for a pairing trigger");
        return;
    }
    /* The controller can't scan while initiating, and ZMK's split central must
     * scan to find a lost peripheral: hold off until the split is back.
     * on_connected() resumes us when it reconnects. */
    if (split_missing()) {
        diag_stage = "waiting for halves";
        if (!split_wait_logged) {
            LOG_INF("split peripheral not connected; holding mouse (re)connect");
            split_wait_logged = true;
        }
        return;
    }
    if (split_wait_logged) {
        LOG_INF("split peripheral connected; resuming mouse (re)connect");
        split_wait_logged = false;
    }
    if (have_bond) {
        /* Connect directly to the known bonded address (bt_conn_le_create,
         * "Initiating State") instead of scanning-then-matching -- the mouse's
         * directed reconnect adverts never reach a scan here (see file header). */
        char s[BT_ADDR_LE_STR_LEN];
        bt_addr_le_to_str(&mouse_addr, s, sizeof(s));
        if (fail_streak == 0) { /* not for each retry while the mouse sleeps */
            LOG_INF("connecting directly to bonded mouse %s", s);
        }
        pairing_attempt = false; /* reconnect to a known bond, not a fresh pair */
        connect_to(&mouse_addr);
    } else if (pairing_requested) {
        /* No bond yet, but the user just pressed mouse_pair: broad-match scan
         * by HID appearance, since we don't know the mouse's address ahead of
         * time. */
        start_scan();
    } else {
        diag_stage = "idle";
        LOG_INF("no mouse bonded; waiting for a pairing trigger");
    }
}

/* ---- connection callbacks (shared; filter to our central mouse link) --- */

/* Only this explicitly selected EM06 connection may use legacy pairing.
 * Other connections retain ZMK's global Secure Connections accept policy.
 * Keep encrypted Security Mode 1 Level 2 and 16-byte keys. */
static enum bt_security_err em06_pairing_accept(struct bt_conn *conn,
                                               const struct bt_conn_pairing_feat *feat) {
    if (conn != mouse_conn) return BT_SECURITY_ERR_PAIR_NOT_ALLOWED;
    diag_peer_auth = feat->auth_req;
    diag_peer_key_size = feat->max_enc_key_size;
    if (feat->max_enc_key_size < 16) return BT_SECURITY_ERR_AUTH_REQUIREMENT;
    return BT_SECURITY_ERR_SUCCESS;
}

static const struct bt_conn_auth_cb em06_auth = {
    .pairing_accept = em06_pairing_accept,
};

static void on_connected(struct bt_conn *conn, uint8_t err) {
    /* bt_conn_cb callbacks are GLOBAL -- they fire for every connection on the
     * device (including ZMK's own split-central link, also role CENTRAL), so
     * ignore any conn that isn't ours. connect_to() sets mouse_conn before this
     * can fire for our own attempt, so the identity check is sufficient. */
    if (conn != mouse_conn) {
        /* Not ours. If it's a new link (e.g. the split peripheral coming back),
         * a mouse (re)connect held back by split_missing() may go now. */
        if (!err && !mouse_conn && !connecting) {
            k_work_submit(&mh_retry_work);
        }
        return;
    }

    struct bt_conn_info info;
    if (bt_conn_get_info(conn, &info) != 0 || info.role != BT_CONN_ROLE_CENTRAL) {
        return; /* defensive; should be unreachable if conn == mouse_conn */
    }

    connecting = false;

    if (err) {
        diag_fail("connect callback", err);
        fail_streak++;
        fail_unlogged++;
        if (fail_log_due()) {
            if (fail_streak == 1) {
                LOG_WRN("mouse connection failed (err 0x%02x); retrying (mouse asleep?)", err);
            } else {
                LOG_WRN("mouse still unreachable: %u failed attempt(s) in the last %u s "
                        "(%u in total, last err 0x%02x)",
                        fail_unlogged,
                        (unsigned)((k_uptime_get() - fail_logged_ms) / 1000),
                        fail_streak, err);
            }
            fail_logged_ms = k_uptime_get();
            fail_unlogged = 0;
        }
        bt_conn_unref(mouse_conn);
        mouse_conn = NULL;
        k_work_submit(&mh_retry_work);
        return;
    }

    fail_streak_end();
    atomic_set(&em06_battery_pct, -1);
    link_encrypted = false;
    pairing_finished = have_bond;
    map_read_retries = 0;
    mtu_done = false;
    diag_mtu = diag_preflight_step = diag_sub_confirmed = 0;
    known_map_active = pnp_verified = hid_info_verified = false;
    atomic_inc(&diag_links);
    diag_stage = "connected securing";

    char addr[BT_ADDR_LE_STR_LEN];
    bt_addr_le_to_str(bt_conn_get_dst(conn), addr, sizeof(addr));
    LOG_INF("PAIR: connected to mouse %s (had bond: %s); securing", addr,
            have_bond ? "yes" : "no");
    int overlay = bt_conn_auth_cb_overlay(conn, &em06_auth);
    if (overlay) {
        diag_fail("auth overlay", overlay);
        bt_conn_disconnect(conn, BT_HCI_ERR_AUTH_FAIL);
        return;
    }
    int sec = bt_conn_set_security(conn, BT_SECURITY_L2);
    if (sec) {
        diag_fail("set security", sec);
        LOG_WRN("set_security failed (err %d); refusing unencrypted input", sec);
        bt_conn_disconnect(conn, BT_HCI_ERR_AUTH_FAIL);
    }
}

static void on_disconnected(struct bt_conn *conn, uint8_t reason) {
    if (conn != mouse_conn) {
        return;
    }

    diag_disconnect = reason;
    diag_stage = "disconnected";
    LOG_INF("mouse disconnected (reason 0x%02x)", reason);
    atomic_set(&em06_battery_pct, -1);
    reset_report_state();
    report_map_valid = false;
    known_map_active = pnp_verified = hid_info_verified = false;
    link_encrypted = false;
    pairing_finished = false;
    k_work_cancel_delayable(&discovery_retry);
    k_work_cancel_delayable(&map_retry);

    bt_conn_unref(mouse_conn);
    mouse_conn = NULL;
    connecting = false;
    disc_started = false;
    n_subs = 0;
    for (int i = 0; i < MAX_SUBS; i++) {
        sub[i].value_handle = 0;
    }

    k_work_submit(&mh_retry_work);
}

static void clear_bond(void) {
    atomic_set(&em06_battery_pct, -1);
    if (have_bond) {
        bt_unpair(BT_ID_DEFAULT, &mouse_addr);
    }
    settings_delete("mouse_host/addr");
    have_bond = false;
    memset(&mouse_addr, 0, sizeof(mouse_addr));
    LOG_INF("cleared stored mouse bond");
}

void zmk_ble_mouse_host_pair(void) {
    diag_stage = "pair requested";
    diag_error_at = "none";
    diag_error = 0;
    diag_map_len = 0;
    diag_map_diff = -1;
    diag_peer_auth = diag_peer_key_size = 0;
    diag_security_level = diag_bond_complete = diag_map_retries = 0;
    diag_found = diag_attempted = diag_accepted = diag_disconnect = diag_last_len = 0;
    atomic_set(&diag_scans, 0); atomic_set(&diag_matches, 0); atomic_set(&diag_links, 0);
    atomic_set(&diag_rx, 0); atomic_set(&diag_mouse, 0); atomic_set(&diag_keyboard, 0);
    atomic_set(&diag_other, 0);
    LOG_INF("PAIR: pairing trigger -- forgetting any bonded mouse and scanning");
    mh_paused = false;
    pairing_requested = true;
    clear_bond();
    if (mouse_conn) {
        /* on_disconnected() will defer to mh_begin() (via mh_retry_work),
         * which (mh_paused now false, pairing_requested now true) starts a
         * fresh scan. */
        bt_conn_disconnect(mouse_conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
    } else {
        mh_scan_stop(); /* in case a stale pairing scan is running */
        mh_begin();
    }
}

void zmk_ble_mouse_host_unpair(void) {
    LOG_INF("PAIR: unpair trigger -- forgetting the bonded mouse and pausing");
    mh_paused = true;
    pairing_requested = false;
    clear_bond();
    if (mouse_conn) {
        bt_conn_disconnect(mouse_conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
    } else {
        mh_scan_stop();
    }
}

/* Temporarily stop all radio activity (scan / reconnect-initiate / the mouse
 * link) WITHOUT forgetting the bond, then resume. Used to keep the RF quiet
 * during a timing-critical IR bit-bang (see zmk_ir_tx_active below). */
void zmk_ble_mouse_host_pause(void) {
    mh_paused = true;
    mh_scan_stop();
    if (mouse_conn) {
        /* Disconnects a live link, or cancels an in-flight reconnect-initiate
         * (the biggest RF-jitter source). on_disconnected -> mh_begin sees
         * mh_paused and idles. */
        bt_conn_disconnect(mouse_conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
    }
}

void zmk_ble_mouse_host_resume(void) {
    if (!mh_paused) {
        return;
    }
    mh_paused = false;
    mh_begin(); /* reconnect to the bond (if any) */
}

/* zmk-ir hook (weak-overridden): quiet the mouse link's RF while IR TX bit-bangs
 * the NEC waveform, so its interrupts don't jitter the timing. The hardware-PWM
 * IR backend (CONFIG_IR_TX_HW_PWM) clocks the carrier in hardware and is immune
 * to jitter, so there's nothing to quiet -- skip the pause/resume then (otherwise
 * every IR press would needlessly drop and reconnect the mouse). */
void zmk_ir_tx_active(bool active) {
#if IS_ENABLED(CONFIG_IR_TX_HW_PWM)
    ARG_UNUSED(active);
#else
    if (active) {
        zmk_ble_mouse_host_pause();
        k_msleep(30); /* let the scan/initiate/disconnect actually settle */
    } else {
        zmk_ble_mouse_host_resume();
    }
#endif
}

/* The status key can be used without a serial logging build. */
void em06_status_text(char *out, size_t size) {
    unsigned wheel_res = 1, pan_res = 1;
#if IS_ENABLED(CONFIG_ZMK_POINTING_SMOOTH_SCROLLING)
    struct zmk_pointing_resolution_multipliers res =
        zmk_pointing_resolution_multipliers_get_current_profile();
    wheel_res = res.wheel + 1;
    pan_res = res.hor_wheel + 1;
#endif
    snprintk(out, size,
        "EM06 STATUS\nStage: %s\nBond: %u Link: %u\nScan: %u Match: %u Conn: %u\n"
        "HID: %u Map: %u/166 Diff: %d Valid: %u\nSub queued: %u/%u\n"
        "RX: %u Mouse: %u Key: %u Other: %u Len: %u\nError: %s %d Disc: %u\nPeer auth: %u Key size: %u\nSec: %u Bonded: %u Retry: %u\nMTU: %u Preflight: %u Sub OK: %u\nRes: %u/%u\nPnP: %u Known map: %u\nBAS: %s %d H: %u Sub: %d Pct: %d\n",
        diag_stage, (unsigned)have_bond, (unsigned)(mouse_conn != NULL && !connecting),
        (unsigned)atomic_get(&diag_scans), (unsigned)atomic_get(&diag_matches),
        (unsigned)atomic_get(&diag_links), diag_found, diag_map_len, diag_map_diff,
        (unsigned)report_map_valid, diag_accepted, diag_attempted,
        (unsigned)atomic_get(&diag_rx), (unsigned)atomic_get(&diag_mouse),
        (unsigned)atomic_get(&diag_keyboard), (unsigned)atomic_get(&diag_other),
        diag_last_len, diag_error_at, diag_error, diag_disconnect, diag_peer_auth, diag_peer_key_size,
        diag_security_level, diag_bond_complete, diag_map_retries, diag_mtu, diag_preflight_step, diag_sub_confirmed, wheel_res, pan_res,
        (unsigned)pnp_verified, (unsigned)known_map_active,
        battery_stage, battery_error, (unsigned)battery_handle,
        battery_notify_status, em06_battery_level());
}

void zmk_ble_mouse_host_dump(void) {
    char s[BT_ADDR_LE_STR_LEN];

    LOG_INF("=== BLE mouse host ===");
    if (have_bond) {
        bt_addr_le_to_str(&mouse_addr, s, sizeof(s));
        LOG_INF("  bonded mouse: %s", s);
    } else {
        LOG_INF("  bonded mouse: (none)");
    }

    if (mouse_conn) {
        bt_addr_le_to_str(bt_conn_get_dst(mouse_conn), s, sizeof(s));
        LOG_INF("  connection: CONNECTED to %s", s);
    } else if (mh_paused) {
        LOG_INF("  connection: paused (unpaired -- press mouse_pair to resume)");
    } else if (connecting) {
        LOG_INF("  connection: connecting...");
    } else if (mode == MH_SCAN) {
        LOG_INF("  connection: scanning...");
    } else {
        LOG_INF("  connection: idle");
    }

    LOG_INF("  EM06 report map: %s", report_map_valid ? "verified" : "not verified");
    LOG_INF("  subscriptions: %d, protocol: %s", n_subs, use_boot ? "boot" : "report");
}

static void on_security_changed(struct bt_conn *conn, bt_security_t level,
                                enum bt_security_err err) {
    if (conn != mouse_conn) {
        return;
    }
    if (err) {
        diag_fail("security changed", err);
        /* The peer rejected our keys -- typically because its pairing was
         * removed on its side. Drop the stale bond and re-pair from scratch.
         * Defense in depth: only clear the stored bond if this connection is
         * actually to that bonded address. scan_cb() should never connect us
         * to anything else while have_bond is true, but if it somehow did, a
         * security failure with an unrelated peer must NOT wipe the real
         * mouse's bond. */
        bool is_bonded_peer = have_bond && !bt_addr_le_cmp(bt_conn_get_dst(conn), &mouse_addr);
        if (is_bonded_peer || !have_bond) {
            LOG_WRN("mouse security failed (err %d); clearing stale bond to re-pair", err);
            clear_bond();
        } else {
            LOG_WRN("security failed (err %d) with a peer that isn't our bonded mouse; "
                     "leaving the stored bond alone",
                     err);
        }
        bt_conn_disconnect(conn, BT_HCI_ERR_AUTH_FAIL); /* triggers rescan via disconnect */
        return;
    }
    diag_security_level = level;
    LOG_INF("PAIR: security established, level %d (encrypted)", level);
    if (level >= BT_SECURITY_L2) {
        link_encrypted = true;
        diag_stage = pairing_finished ? "encrypted" : "waiting for bond";
        schedule_secure_discovery();
    }
}

BT_CONN_CB_DEFINE(mh_conn_cb) = {
    .connected = on_connected,
    .disconnected = on_disconnected,
    .security_changed = on_security_changed,
};

/* ---- pairing completion (additional info callback; multiple allowed) --- */

static void on_pairing_complete(struct bt_conn *conn, bool bonded) {
    if (conn != mouse_conn) {
        return; /* ignore host pairing */
    }

    if (!bonded) {
        diag_fail("not bonded", -EACCES);
        LOG_ERR("EM06 did not bond; disconnecting");
        bt_conn_disconnect(conn, BT_HCI_ERR_AUTH_FAIL);
        return;
    }
    bt_addr_le_copy(&mouse_addr, bt_conn_get_dst(conn));
    have_bond = true;
    pairing_finished = true;
    diag_bond_complete++;
    pairing_requested = false; /* pairing session complete; back to reconnect-only */
    int err = settings_save_one("mouse_host/addr", &mouse_addr, sizeof(mouse_addr));
    if (err) diag_fail("save bond", err);
    schedule_secure_discovery();

    char s[BT_ADDR_LE_STR_LEN];
    bt_addr_le_to_str(&mouse_addr, s, sizeof(s));
    LOG_INF("PAIR: bonded & %s mouse %s (settings save: %s)", bonded ? "saved" : "NOT-bonded", s,
            err ? "FAILED" : "ok");
}

static struct bt_conn_auth_info_cb mh_auth_info_cb = {
    .pairing_complete = on_pairing_complete,
};

/* ---- startup ----------------------------------------------------------- */

static void mh_thread(void *a, void *b, void *c) {
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);

    bt_conn_auth_info_cb_register(&mh_auth_info_cb);

    while (!bt_is_ready()) {
        k_sleep(K_MSEC(200));
    }
    /* Let ZMK's BLE init / advertising settle before we add a central role.
     * Not load-bearing for reconnect timing (that's handled by connecting
     * directly to the known address, not by racing a scan window -- see the
     * file header comment), just a safety margin before touching the BT
     * stack. */
    k_sleep(K_MSEC(1000));

#if IS_ENABLED(CONFIG_ZMK_BLE_MOUSE_HOST_FORGET_ON_BOOT)
    /* Free all BLE host profiles (and re-advertise) so a host can pair freshly,
     * even without a &bt BT_CLR key in the keymap. Leaves the mouse bond intact
     * so the mouse keeps working. */
    LOG_WRN("FORGET_ON_BOOT: clearing all BLE host profiles for fresh host pairing");
    zmk_ble_clear_all_bonds();
#endif

    if (have_bond) {
        char s[BT_ADDR_LE_STR_LEN];
        bt_addr_le_to_str(&mouse_addr, s, sizeof(s));
        LOG_INF("PAIR: starting with stored bond %s", s);
    } else {
        LOG_INF("PAIR: starting with no stored bond");
    }
    mh_begin();
}

K_THREAD_DEFINE(mh_tid, 2048, mh_thread, NULL, NULL, NULL, K_LOWEST_APPLICATION_THREAD_PRIO, 0,
                2000);

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
