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
#include "em06_battery_policy.h"
#include <string.h>
#include <zmk/ble_mouse_host.h>
#include "em06_report.h"
#include "em06_internal.h"

LOG_MODULE_DECLARE(ble_mouse_host, CONFIG_ZMK_BLE_MOUSE_HOST_LOG_LEVEL);

/* ---- Optional Battery Service client ---------------------------------- */

#define EMPTY_CACHE {.status = {.percentage = -1, .stage = "idle", .source = "none"}}
static struct battery_cache cache = EMPTY_CACHE;
static K_MUTEX_DEFINE(bas_lock);
static struct bt_conn *active;
static bool subscribing;
static bool reading;
static void refresh(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(poll_work, refresh);
static uint16_t battery_end, battery_handle;
static bool battery_can_notify;
static struct bt_gatt_discover_params battery_disc, battery_char_disc;
static struct bt_gatt_read_params battery_uuid_read;
static struct bt_gatt_discover_params battery_ccc_disc;
static struct bt_gatt_read_params battery_read;
static struct bt_gatt_subscribe_params battery_sub;

struct em06_battery_status em06_get_battery(void) {
    k_mutex_lock(&bas_lock, K_FOREVER);
    struct em06_battery_status copy = cache.status;
    k_mutex_unlock(&bas_lock);
    return copy;
}

static void complete(struct bt_conn *conn, const char *stage, const char *source,
                     int pct, int error, bool notification) {
    k_mutex_lock(&bas_lock, K_FOREVER);
    if (active == conn) {
        if (!notification) reading = false;
        cache.status.stage = stage;
        unsigned delay = battery_sample(&cache, pct, source, k_uptime_get(), error, notification);
        if (delay) k_work_reschedule(&poll_work, K_SECONDS(delay));
    }
    k_mutex_unlock(&bas_lock);
}

static uint8_t battery_notify_cb(struct bt_conn *conn,
                                struct bt_gatt_subscribe_params *params,
                                const void *data, uint16_t len) {
    ARG_UNUSED(params);
    if (!data || !em06_battery_link_ready(conn)) return BT_GATT_ITER_STOP;
    int pct = em06_decode_battery(data, len);
    if (pct >= 0) complete(conn, "notify ok", "notify", pct, 0, true);
    return BT_GATT_ITER_CONTINUE;
}

static void battery_sub_done(struct bt_conn *conn, uint8_t err,
                             struct bt_gatt_subscribe_params *params) {
    ARG_UNUSED(params);
    if (!em06_battery_link_ready(conn)) return;
    k_mutex_lock(&bas_lock, K_FOREVER);
    if (active == conn) cache.status.notify_status = err ? -(int)err : 1;
    k_mutex_unlock(&bas_lock);
    if (err) LOG_WRN("EM06 battery notification subscription failed: %u", err);
}

static void battery_subscribe(struct bt_conn *conn) {
    if (!em06_battery_link_ready(conn) || !battery_can_notify ||
        battery_handle >= battery_end) return;

    if (subscribing) return;
    subscribing = true;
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
        subscribing = false;
        k_mutex_lock(&bas_lock, K_FOREVER);
        if (active == conn) cache.status.notify_status = err;
        k_mutex_unlock(&bas_lock);
        LOG_WRN("EM06 battery subscribe start failed: %d", err);
    }
}

/* Optional Read By Type fallback. No hardcoded attribute handles. */
static uint8_t battery_uuid_cb(struct bt_conn *conn, uint8_t err,
                               struct bt_gatt_read_params *params,
                               const void *data, uint16_t len) {
    ARG_UNUSED(params);
    if (!em06_battery_link_ready(conn)) return BT_GATT_ITER_STOP;
    int pct = err ? -1 : em06_decode_battery(data, len);
    complete(conn, pct >= 0 ? "uuid ok" : "uuid fail", "uuid", pct,
             pct >= 0 ? 0 : (err ? err : -EINVAL), false);
    battery_subscribe(conn);
    return BT_GATT_ITER_STOP;
}

static void battery_read_by_uuid(struct bt_conn *conn) {
    if (!em06_battery_link_ready(conn)) return;

    memset(&battery_uuid_read, 0, sizeof(battery_uuid_read));
    battery_uuid_read.func = battery_uuid_cb;
    battery_uuid_read.handle_count = 0;
    battery_uuid_read.by_uuid.uuid = BT_UUID_BAS_BATTERY_LEVEL;
    battery_uuid_read.by_uuid.start_handle = 1;
    battery_uuid_read.by_uuid.end_handle = 0xffff;
    int err = bt_gatt_read(conn, &battery_uuid_read);
    if (err) {
        complete(conn, "uuid start", "uuid", -1, err, false);
        battery_subscribe(conn);
    }
}

static uint8_t battery_read_cb(struct bt_conn *conn, uint8_t err,
                              struct bt_gatt_read_params *params,
                              const void *data, uint16_t len) {
    ARG_UNUSED(params);
    if (!em06_battery_link_ready(conn)) return BT_GATT_ITER_STOP;
    int pct = err ? -1 : em06_decode_battery(data, len);
    if (pct >= 0) {
        complete(conn, "read ok", "handle", pct, 0, false);
        battery_subscribe(conn);
    } else {
        battery_read_by_uuid(conn);
    }
    return BT_GATT_ITER_STOP;
}

static void read_level(struct bt_conn *conn) {
    if (battery_handle && battery_read.func) {
        int err = bt_gatt_read(conn, &battery_read);
        if (!err) return;
    }
    battery_read_by_uuid(conn);
}

static void refresh(struct k_work *work) {
    ARG_UNUSED(work);
    k_mutex_lock(&bas_lock, K_FOREVER);
    struct bt_conn *conn = active && !reading ? bt_conn_ref(active) : NULL;
    if (conn) reading = true;
    k_mutex_unlock(&bas_lock);
    if (!conn) return;
    if (em06_battery_link_ready(conn)) read_level(conn);
    else complete(conn, "link unavailable", "none", -1, -ENOTCONN, false);
    bt_conn_unref(conn);
}

static uint8_t battery_char_cb(struct bt_conn *conn,
                              const struct bt_gatt_attr *attr,
                              struct bt_gatt_discover_params *params) {
    ARG_UNUSED(params);
    if (!em06_battery_link_ready(conn)) return BT_GATT_ITER_STOP;
    if (!attr) {
        battery_read_by_uuid(conn);
        return BT_GATT_ITER_STOP;
    }
    const struct bt_gatt_chrc *chrc = attr->user_data;
    battery_handle = chrc->value_handle;
    battery_can_notify = (chrc->properties & BT_GATT_CHRC_NOTIFY) != 0;
    k_mutex_lock(&bas_lock, K_FOREVER);
    if (active == conn) cache.status.handle = battery_handle;
    k_mutex_unlock(&bas_lock);
    memset(&battery_read, 0, sizeof(battery_read));
    if (chrc->properties & BT_GATT_CHRC_READ) {
        battery_read.func = battery_read_cb;
        battery_read.handle_count = 1;
        battery_read.single.handle = battery_handle;
    }
    read_level(conn);
    return BT_GATT_ITER_STOP;
}

static uint8_t battery_service_cb(struct bt_conn *conn,
                                 const struct bt_gatt_attr *attr,
                                 struct bt_gatt_discover_params *params) {
    ARG_UNUSED(params);
    if (!em06_battery_link_ready(conn)) return BT_GATT_ITER_STOP;
    if (!attr) {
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
    int err = bt_gatt_discover(conn, &battery_char_disc);
    if (err) {
        LOG_WRN("EM06 battery characteristic discovery failed: %d", err);
        battery_read_by_uuid(conn);
    }
    return BT_GATT_ITER_STOP;
}

void em06_battery_start(struct bt_conn *conn) {
    if (!em06_battery_link_ready(conn)) return;
    k_mutex_lock(&bas_lock, K_FOREVER);
    if (active || !em06_battery_link_ready(conn)) {
        k_mutex_unlock(&bas_lock);
        return;
    }
    active = bt_conn_ref(conn);
    reading = true;
    subscribing = false;
    cache.status.stage = "service disc";
    k_mutex_unlock(&bas_lock);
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
        LOG_WRN("EM06 battery service discovery failed: %d", err);
        battery_read_by_uuid(conn);
    }
}

void em06_battery_reset(void) {
    k_mutex_lock(&bas_lock, K_FOREVER);
    struct bt_conn *old = active;
    active = NULL;
    reading = false;
    k_work_cancel_delayable(&poll_work);
    cache = (struct battery_cache)EMPTY_CACHE;
    k_mutex_unlock(&bas_lock);
    if (old) bt_conn_unref(old);
}
