#define DT_DRV_COMPAT zmk_behavior_kyria_zoom
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/endpoints.h>
#include <zmk/hid.h>
#include <dt-bindings/zmk/hid_usage_pages.h>
#include "kyria_chord.h"
#include "kyria_modes.h"
#include <dt-bindings/zmk/keys.h>
#if IS_ENABLED(CONFIG_ZMK_POINTING_SMOOTH_SCROLLING)
#include <zmk/pointing/resolution_multipliers.h>
#endif
#include "../config/kyria.h"
#include "kyria_zoom.h"

static void control(bool acquire) {
    // HID modifier bit zero is left Ctrl. ZMK counts explicit owners.
    if (acquire) zmk_hid_register_mod(0);
    else zmk_hid_unregister_mod(0);
}

static int keyboard(void) {
    return zmk_endpoint_send_report(HID_USAGE_KEY);
}

static void wheel(int detent) {
    struct zmk_hid_mouse_report *report = zmk_hid_get_mouse_report();
    struct zmk_hid_mouse_report_body saved = report->body;
    zmk_hid_mouse_movement_set(0, 0);
    zmk_hid_mouse_scroll_set(0, detent);
    zmk_endpoint_send_mouse_report();
    report->body = saved;
}

static const struct chord_ops ops = {control, keyboard, wheel};
static bool rolling;

static int zoom_detent(int direction) {
    int detent = 1;
#if IS_ENABLED(CONFIG_ZMK_POINTING_SMOOTH_SCROLLING)
    detent += zmk_pointing_resolution_multipliers_get_current_profile().wheel;
#endif
    kyria_mode_action();
    return direction * detent;
}

void kyria_zoom_step(int direction) {
    zoom_chord(&ops, zoom_detent(direction));
}

void kyria_zoom_roll(int direction) {
    zoom_roll(&ops, &rolling, zoom_detent(direction));
}

void kyria_zoom_end(void) {
    zoom_end(&ops, &rolling);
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
