#define DT_DRV_COMPAT zmk_behavior_kyria_encoder_mode
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/events/keycode_state_changed.h>
#include <dt-bindings/zmk/keys.h>
#include "kyria_encoder_state.h"

struct encoder_state kyria_encoders;

static int on_pressed(struct zmk_behavior_binding *binding,
                      struct zmk_behavior_binding_event event) {
    unsigned mode = binding->param1;
    if (!mode || mode >= ARRAY_SIZE(kyria_encoders.keys)) return -EINVAL;
    kyria_encoders.keys[mode] = (struct encoder_key){.down = true, .pressed_at = event.timestamp};
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_released(struct zmk_behavior_binding *binding,
                       struct zmk_behavior_binding_event event) {
    unsigned mode = binding->param1;
    if (!mode || mode >= ARRAY_SIZE(kyria_encoders.keys)) return -EINVAL;
    enum release_action action = encoder_release(&kyria_encoders, mode, event.timestamp,
                                                 DT_INST_PROP(0, tapping_term_ms));
    if (action == RELEASE_ALT) {
        raise_zmk_keycode_state_changed_from_encoded(LALT, false, event.timestamp);
    } else if (action == TAP && binding->param2) {
        raise_zmk_keycode_state_changed_from_encoded(binding->param2, true, event.timestamp);
        raise_zmk_keycode_state_changed_from_encoded(binding->param2, false, event.timestamp);
    }
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api mode_api = {
    .binding_pressed = on_pressed,
    .binding_released = on_released,
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &mode_api);
