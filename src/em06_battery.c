/*
 * Copyright (c) 2026 Tadashi Kadowaki
 * SPDX-License-Identifier: MIT
 *
 */
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/logging/log.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <string.h>
#include <zmk/ble_mouse_host.h>
#include "em06_report.h"
#include "em06_internal.h"

LOG_MODULE_DECLARE(ble_mouse_host, CONFIG_ZMK_BLE_MOUSE_HOST_LOG_LEVEL);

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
    if (!data || !em06_battery_link_ready(conn)) return BT_GATT_ITER_STOP;
    if (battery_update(data, len)) {
        battery_stage = "notify ok";
        battery_error = 0;
    }
    return BT_GATT_ITER_CONTINUE;
}

static void battery_sub_done(struct bt_conn *conn, uint8_t err,
                             struct bt_gatt_subscribe_params *params) {
    ARG_UNUSED(params);
    if (!em06_battery_link_ready(conn)) return;
    battery_notify_status = err ? -(int)err : 1;
    if (err) LOG_WRN("EM06 battery notification subscription failed: %u", err);
}

static void battery_subscribe(struct bt_conn *conn) {
    if (!em06_battery_link_ready(conn) || !battery_can_notify ||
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
    if (!em06_battery_link_ready(conn)) return BT_GATT_ITER_STOP;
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
    if (!em06_battery_link_ready(conn)) return;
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
    if (!em06_battery_link_ready(conn)) return BT_GATT_ITER_STOP;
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
    if (!em06_battery_link_ready(conn)) return BT_GATT_ITER_STOP;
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
    if (!em06_battery_link_ready(conn)) return BT_GATT_ITER_STOP;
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

void em06_battery_start(struct bt_conn *conn) {
    if (!em06_battery_link_ready(conn)) return;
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

void em06_battery_reset(void) {
    atomic_set(&em06_battery_pct, -1);
}

struct em06_bas_status em06_battery_status(void) {
    return (struct em06_bas_status){battery_stage, battery_error, battery_handle, battery_notify_status};
}
