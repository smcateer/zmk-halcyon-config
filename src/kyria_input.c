#include <zephyr/kernel.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/keymap.h>
#include <zmk/events/keycode_state_changed.h>
#include <dt-bindings/zmk/keys.h>
#include "kyria_input.h"
#include "kyria_metrics.h"
#include "../config/input_routes.h"
#include "kyria_text.h"
#include "kyria_zoom.h"

static struct resolver kyria_state;

bool kyria_arm(unsigned id, unsigned position, int64_t at) {
    return id < ARRAY_SIZE(studio_holds) && map_arm(&kyria_state,position,studio_holds[id],at,true);
}

enum release_action kyria_finish(unsigned position, int64_t at, int term) {
    return map_finish(&kyria_state,position,at,term);
}

bool kyria_neutral(void) {
    for (unsigned p=0; p<KYRIA_POSITION_COUNT; p++)
        if (kyria_state.held[p]) return false;
    return kyria_state.count==0 && !kyria_state.locked.map;
}

static void apply_keys(struct kyria_input e, const struct decision *d) {
    if (e.kind==KY_EDGE && !e.edge.down && e.edge.position<KYRIA_POSITION_COUNT) {
        uint32_t *key=&kyria_state.owned_key[e.edge.position];
        if (*key) {
            raise_zmk_keycode_state_changed_from_encoded(*key,false,e.at);
            *key=0;
        }
    }
    if (d->hold_code && d->key_owner<KYRIA_POSITION_COUNT &&
        kyria_state.held[d->key_owner] && !kyria_state.owned_key[d->key_owner]) {
        kyria_state.owned_key[d->key_owner]=d->hold_code;
        raise_zmk_keycode_state_changed_from_encoded(d->hold_code,true,e.at);
    }
    if (d->tap_code) {
        raise_zmk_keycode_state_changed_from_encoded(d->tap_code,true,e.at);
        raise_zmk_keycode_state_changed_from_encoded(d->tap_code,false,e.at);
    }
}

// Physical adapters and dedicated replay enter here. Combo replay and synthetic keycodes
// never re-enter it. All three producers run on the system workqueue.
struct decision kyria_dispatch(struct kyria_input e) {
    uint32_t start = k_cycle_get_32();
    // M5 release, disconnect, replay cleanup or intervening key/button/turn.
    // Only a subsequent zoom step may acquire Ctrl again.
    if (e.kind != KY_FRAME) kyria_zoom_end();
    e.layer = zmk_keymap_layer_index_to_id(zmk_keymap_highest_layer_active());
    struct decision d = resolve_input(&kyria_state, &layout_routes, e);
    kyria_sample(KY_ROUTE, start);
    apply_keys(e,&d);
    if (e.kind != KY_EDGE) return d;
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_KYRIA_STATUS)
    if (e.edge.down && d.edge == KY_IGNORE) kyria_type_cancel();
#endif
    if (d.end_alt) raise_zmk_keycode_state_changed_from_encoded(LALT, false, e.at);
    if (d.edge == KY_TAP) {
        raise_zmk_position_state_changed((struct zmk_position_state_changed){
            .position = e.edge.position, .source = e.source, .state = true, .timestamp = e.at});
    }
    if (d.edge != KY_IGNORE)
        raise_zmk_position_state_changed((struct zmk_position_state_changed){
            .position = e.edge.position, .source = e.source, .state = e.edge.down, .timestamp = e.at});
    kyria_sample(KY_POSITION, start);
    return d;
}
