// Select the binding at detent time, before the behaviour queue can delay it.
#define DT_DRV_COMPAT zmk_behavior_kyria_encoder_action

#include <stdlib.h>
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/keymap.h>
#include <dt-bindings/zmk/keys.h>
#include <dt-bindings/zmk/pointing.h>

#include "kyria_input.h"
#include "kyria_modes.h"

#include <zmk/behavior_queue.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/virtual_key_position.h>
#include <zephyr/drivers/sensor.h>
#include "behavior_sensor_rotate_common.h"

struct encoder_config {
    const char *key_press_dev;
    const char *mouse_scroll_dev;
    uint8_t nav_layer;
    int16_t base_scroll;
    uint8_t fast_multiplier;
};

struct output {
    bool enabled;
    bool mouse;
    uint32_t code;
};

static struct output key(uint32_t code) {
    return (struct output){.enabled = true, .mouse = false, .code = code};
}

static struct output wheel(uint32_t code) {
    return (struct output){.enabled = true, .mouse = true, .code = code};
}

static struct output select_output(const struct encoder_config *cfg, uint32_t rotation, unsigned mode) {
    const bool right = rotation >= ENC_RIGHT_CW;
    const bool clockwise = (rotation % 2) == 0;
    const int16_t step = cfg->base_scroll;
    const int16_t fast = step * cfg->fast_multiplier;

    switch (mode) {
    case ENC_MODE_LEFT_TAB:
        return key(clockwise ? TAB : LS(TAB));
    case ENC_MODE_LEFT_CTRL_TAB:
        return key(clockwise ? LC(TAB) : LS(LC(TAB)));
    case ENC_MODE_RIGHT_NAV_PAGE:
        return key(clockwise ? PG_DN : PG_UP);
    case ENC_MODE_RIGHT_NAV_VERTICAL:
        return key(clockwise ? DOWN : UP);
    case ENC_MODE_RIGHT_HORIZONTAL_SCROLL:
        return wheel(clockwise ? MOVE_X(step) : MOVE_X(-step));
    case ENC_MODE_RIGHT_FAST_SCROLL:
        return wheel(clockwise ? MOVE_Y(-fast) : MOVE_Y(fast));
    default:
        break;
    }

    /* Respect ordinary layers when no encoder mode is held. Non-NAV
     * non-BASE layers have no rotation output, matching the old keymap. */
    const zmk_keymap_layer_id_t top =
        zmk_keymap_layer_index_to_id(zmk_keymap_highest_layer_active());
    if (top == cfg->nav_layer) {
        return right ? key(clockwise ? RIGHT : LEFT) : (struct output){0};
    }
    if (top == zmk_keymap_layer_default()) {
        return right ? wheel(clockwise ? MOVE_Y(-step) : MOVE_Y(step))
                     : key(clockwise ? LG(LC(RIGHT)) : LG(LC(LEFT)));
    }
    return (struct output){0};
}

static struct behavior_sensor_rotate_data sensor_data;

static int process(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event,
                   enum behavior_sensor_binding_process_mode processing) {
    int index = ZMK_SENSOR_POSITION_FROM_VIRTUAL_KEY_POSITION(event.position);
    int ticks = sensor_data.triggers[index][event.layer];
    sensor_data.triggers[index][event.layer] = 0;
    if (processing != BEHAVIOR_SENSOR_BINDING_PROCESS_MODE_TRIGGER || !ticks)
        return ZMK_BEHAVIOR_TRANSPARENT;

    unsigned rotation = ticks > 0 ? binding->param1 : binding->param2;
    struct decision route = kyria_dispatch((struct kyria_input){
        .kind = KY_TURN, .source = index, .at = event.timestamp,
        .turn = {rotation >= ENC_RIGHT_CW, ticks}});
    unsigned mode = route.mode;
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    const struct encoder_config *cfg = dev->config;
    struct output out = select_output(cfg, rotation, mode);
    if (!out.enabled) return ZMK_BEHAVIOR_OPAQUE;
    kyria_mode_action();

    if (route.start_alt) raise_zmk_keycode_state_changed_from_encoded(LALT, true, event.timestamp);
    struct zmk_behavior_binding target = {
        .behavior_dev = out.mouse ? cfg->mouse_scroll_dev : cfg->key_press_dev,
        .param1 = out.code,
    };
    event.source = ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL;
    for (int i = 0; i < abs(ticks); i++) {
        // Alt must still be down for every Tab, even during a fast turn and release.
        if (mode == ENC_MODE_LEFT_TAB) {
            zmk_behavior_invoke_binding(&target, event, true);
            zmk_behavior_invoke_binding(&target, event, false);
        } else {
            if (zmk_behavior_queue_add(&event, target, true, DT_INST_PROP(0, tap_ms)) < 0) break;
            if (zmk_behavior_queue_add(&event, target, false, 0) < 0) {
                zmk_behavior_invoke_binding(&target, event, false);
                break;
            }
        }
    }
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api action_api = {
    .sensor_binding_accept_data = zmk_behavior_sensor_rotate_common_accept_data,
    .sensor_binding_process = process,
};

#define ACTION_INST(n)                                                                          \
    static const struct encoder_config config_##n = {                                           \
        .key_press_dev = DEVICE_DT_NAME(DT_INST_PHANDLE(n, key_press)),                         \
        .mouse_scroll_dev = DEVICE_DT_NAME(DT_INST_PHANDLE(n, mouse_scroll)),                   \
        .nav_layer = DT_INST_PROP(n, nav_layer),                                                \
        .base_scroll = DT_INST_PROP(n, base_scroll),                                            \
        .fast_multiplier = DT_INST_PROP(n, fast_multiplier),                                    \
    };                                                                                          \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, &sensor_data, &config_##n, POST_KERNEL,                      \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &action_api);

DT_INST_FOREACH_STATUS_OKAY(ACTION_INST)
