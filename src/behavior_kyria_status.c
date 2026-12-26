#define DT_DRV_COMPAT zmk_behavior_kyria_status
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include "kyria_status.h"
#include "kyria_modes.h"
#include "kyria_text.h"
#if IS_ENABLED(CONFIG_ZMK_BLE_MOUSE_HOST)
#include <zmk/ble_mouse_host.h>
#endif

// Keep report construction off the split event thread's stack.
static char message[KYRIA_TEXT_CAPACITY];
static K_MUTEX_DEFINE(report_lock);

static int press(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    kyria_mode_action();
    if (k_mutex_lock(&report_lock, K_NO_WAIT)) return ZMK_BEHAVIOR_OPAQUE;
#if IS_ENABLED(CONFIG_ZMK_BLE_MOUSE_HOST)
    if (binding->param1 == STATUS_EM06) zmk_ble_mouse_host_dump();
#endif
    int n = kyria_format_status(binding->param1, event.source, message, sizeof(message));
    if (n > 0 && (size_t)n < sizeof(message)) kyria_type(message);
    k_mutex_unlock(&report_lock);
    return ZMK_BEHAVIOR_OPAQUE;
}

static int release(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding);
    ARG_UNUSED(event);
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api api = {.binding_pressed = press, .binding_released = release};
BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);
