#define DT_DRV_COMPAT zmk_behavior_kyria_zoom
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/endpoints.h>
#include <zmk/hid.h>
#include <zmk/events/keycode_state_changed.h>
#include <dt-bindings/zmk/keys.h>
#if IS_ENABLED(CONFIG_ZMK_POINTING_SMOOTH_SCROLLING)
#include <zmk/pointing/resolution_multipliers.h>
#endif
#include "../config/kyria.h"
#include "kyria_zoom.h"

// Send the wheel synchronously between the two modifier events. An asynchronous
// input_report_rel could arrive after Ctrl-up. Preserve held mouse buttons.
void kyria_zoom_step(int direction) {
    int detent = 1;
#if IS_ENABLED(CONFIG_ZMK_POINTING_SMOOTH_SCROLLING)
    detent += zmk_pointing_resolution_multipliers_get_current_profile().wheel;
#endif
    raise_zmk_keycode_state_changed_from_encoded(LCTRL, true, k_uptime_get());
    struct zmk_hid_mouse_report *report = zmk_hid_get_mouse_report();
    struct zmk_hid_mouse_report_body saved = report->body;
    zmk_hid_mouse_movement_set(0, 0);
    zmk_hid_mouse_scroll_set(0, direction * detent);
    zmk_endpoint_send_mouse_report();
    report->body = saved;
    raise_zmk_keycode_state_changed_from_encoded(LCTRL, false, k_uptime_get());
}

static int press(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    ARG_UNUSED(event);
    kyria_zoom_step(binding->param1 == ZOOM_IN ? 1 : -1);
    return ZMK_BEHAVIOR_OPAQUE;
}

static int release(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding);
    ARG_UNUSED(event);
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api zoom_api = {
    .binding_pressed = press,
    .binding_released = release,
};
BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &zoom_api);
