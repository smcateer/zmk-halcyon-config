/*
 * Kyria firmware and battery diagnostic typing behavior.
 *
 * Prints build metadata followed by battery levels into the focused application:
 * LEFT   [########----]  67%
 * RIGHT  [##########--]  83%
 *
 * The function-layer trigger is on the left half, so the event's split
 * source identifies the LEFT peripheral. The other of the two slots is RIGHT;
 * this avoids assuming the halves were paired in a particular order.
 *
 * A level of zero is also ZMK's disconnected/unavailable sentinel. Display
 * "--%" in that case rather than misrepresenting it as a measured empty cell.
 */

#define DT_DRV_COMPAT zmk_behavior_kyria_battery

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>
#include "kyria_build_info.h"
#include <zephyr/logging/log.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/behavior_queue.h>
#include <zmk/hid.h>
#include <zmk/split/central.h>
#include <dt-bindings/zmk/keys.h>
#if IS_ENABLED(CONFIG_ZMK_BLE_MOUSE_HOST)
#include <zmk/ble_mouse_host.h>
#endif

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include "kyria_text.h"
#define BAR_WIDTH 12
#define BUILD_HEADER "KYRIA\nBranch: " KYRIA_BUILD_BRANCH "\nCommit: " KYRIA_BUILD_COMMIT \
                     "\nBuilt: " KYRIA_BUILD_TIME "\nBattery:\n"

BUILD_ASSERT(sizeof(BUILD_HEADER) - 1 + 3 * (sizeof("RIGHT  [############]  100%\n") - 1) <= 384,
             "Kyria diagnostic exceeds text buffer");

static void type_line(const char *label, int pct) {
    kyria_text_write(label);
    kyria_text_char('[');

    /* Round percentage to the closest of the 12 bar segments. */
    unsigned filled = pct < 0 ? 0 : ((unsigned)pct * BAR_WIDTH + 50) / 100;
    if (filled > BAR_WIDTH) {
        filled = BAR_WIDTH;
    }
    for (unsigned i = 0; i < BAR_WIDTH; i++) {
        kyria_text_char(i < filled ? '#' : '-');
    }
    kyria_text_write("]  ");

    if (pct < 0) {
        kyria_text_write("--");
    } else if (pct >= 100) {
        kyria_text_write("100");
    } else {
        if (pct >= 10) {
            kyria_text_char('0' + pct / 10);
        }
        kyria_text_char('0' + pct % 10);
    }

    kyria_text_write("%\n");
}

static int on_pressed(struct zmk_behavior_binding *binding,
                      struct zmk_behavior_binding_event event) {
    const unsigned left_slot = event.source;
    const unsigned right_slot = left_slot == 0 ? 1 : 0;
    uint8_t left = 0, right = 0;

    if (left_slot >= ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT ||
        ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT != 2) {
        return ZMK_BEHAVIOR_OPAQUE;
    }

    zmk_split_central_get_peripheral_battery_level(left_slot, &left);
    zmk_split_central_get_peripheral_battery_level(right_slot, &right);

    ARG_UNUSED(binding);
    if (!kyria_text_begin()) return ZMK_BEHAVIOR_OPAQUE;
    kyria_text_write(BUILD_HEADER);
    type_line("LEFT   ", left ? left : -1);
    type_line("RIGHT  ", right ? right : -1);
#if IS_ENABLED(CONFIG_ZMK_BLE_MOUSE_HOST)
    type_line("EM06   ", em06_battery_level());
#endif

    kyria_text_start();
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_released(struct zmk_behavior_binding *binding,
                       struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding);
    ARG_UNUSED(event);
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api api = {
    .binding_pressed = on_pressed,
    .binding_released = on_released,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif
};

#define INST(n)                                                                                \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, NULL, POST_KERNEL,                             \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);

DT_INST_FOREACH_STATUS_OKAY(INST)
