// One active non-Base layer. ZMK remembers the binding at key-down for release.
#define DT_DRV_COMPAT zmk_behavior_kyria_mode
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/keymap.h>
#include <zmk/events/keycode_state_changed.h>
#include <dt-bindings/zmk/keys.h>
#include "kyria_modes.h"

static struct kyria_modes state;
static K_MUTEX_DEFINE(mode_lock);
static void expire(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(timeout_work, expire);

// Caller holds mode_lock. Recheck the current deadline even if an older
// callback was already queued when another thumb replaced its selection.
static void apply(void) {
    int64_t now = k_uptime_get();
    modes_expire(&state, now);
    if (state.expires) {
        k_work_reschedule(&timeout_work, K_MSEC(state.expires - now));
    } else {
        k_work_cancel_delayable(&timeout_work);
    }
    uint8_t layer = modes_effective(&state);
    uint8_t current = zmk_keymap_layer_index_to_id(zmk_keymap_highest_layer_active());
    if (layer != current) zmk_keymap_layer_to(layer, true);
}

static void expire(struct k_work *work) {
    ARG_UNUSED(work);
    k_mutex_lock(&mode_lock, K_FOREVER);
    apply();
    k_mutex_unlock(&mode_lock);
}

void kyria_mode_action(void) {
    k_mutex_lock(&mode_lock, K_FOREVER);
    if (state.temporary) {
        modes_action(&state);
        if (!state.held) apply();
    }
    k_mutex_unlock(&mode_lock);
}

// As with sticky layers, resolve hold-taps before consuming the one-shot.
// This also leaves Shift's separate lazy sticky-key behaviour intact.
static int on_keycode(const zmk_event_t *eh) {
    const struct zmk_keycode_state_changed *ev = as_zmk_keycode_state_changed(eh);
    if (ev && ev->state) kyria_mode_action();
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(kyria_mode_keys, on_keycode);
ZMK_SUBSCRIPTION(kyria_mode_keys, zmk_keycode_state_changed);

struct mode_config { bool toggle; int timeout_ms; };

static int press(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    const struct mode_config *cfg = zmk_behavior_get_binding(binding->behavior_dev)->config;
    if (binding->param1 >= ZMK_KEYMAP_LAYERS_LEN) return -EINVAL;
    uint8_t layer = binding->param1;
    if (!cfg->toggle && !layer) return -EINVAL;
    k_mutex_lock(&mode_lock, K_FOREVER);
    if (cfg->toggle) modes_toggle(&state, layer);
    else modes_select(&state, layer);
    apply();
    k_mutex_unlock(&mode_lock);
    if (!layer) {
        // LU1 retains the existing Caps Word cancellation keystroke.
        raise_zmk_keycode_state_changed_from_encoded(K_CANCEL, true, event.timestamp);
        raise_zmk_keycode_state_changed_from_encoded(K_CANCEL, false, event.timestamp);
    }
    return ZMK_BEHAVIOR_OPAQUE;
}

static int release(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    const struct mode_config *cfg = zmk_behavior_get_binding(binding->behavior_dev)->config;
    if (!cfg->toggle) {
        k_mutex_lock(&mode_lock, K_FOREVER);
        modes_release(&state, binding->param1, event.timestamp, cfg->timeout_ms);
        apply();
        k_mutex_unlock(&mode_lock);
    }
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api api = {.binding_pressed = press, .binding_released = release};
#define MODE_INSTANCE(n)                                                                \
    static const struct mode_config cfg_##n = {                                         \
        .toggle = DT_INST_PROP(n, toggle), .timeout_ms = DT_INST_PROP(n, timeout_ms)};  \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, &cfg_##n, POST_KERNEL,                  \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);
DT_INST_FOREACH_STATUS_OKAY(MODE_INSTANCE)

#ifdef CONFIG_KYRIA_REPLAY
// Abort or a failed mode test must not strand the next real press on a layer.
void kyria_replay_base(void) {
    k_mutex_lock(&mode_lock, K_FOREVER);
    state = (struct kyria_modes){0};
    apply();
    k_mutex_unlock(&mode_lock);
}
#endif

struct kyria_modes kyria_mode_snapshot(void) {
    k_mutex_lock(&mode_lock, K_FOREVER);
    struct kyria_modes result = state;
    k_mutex_unlock(&mode_lock);
    return result;
}
