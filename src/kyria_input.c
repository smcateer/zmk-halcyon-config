#include <zephyr/kernel.h>
#include <zmk/events/position_state_changed.h>
#include "kyria_input.h"
#include "kyria_metrics.h"
#include "../config/input_routes.h"
#include "kyria_text.h"

struct resolver kyria_state;

// Only physical adapters call this. Combo replay and synthetic keycodes
// never re-enter it. All three producers run on the system workqueue.
struct decision kyria_dispatch(struct kyria_input e) {
    uint32_t start = k_cycle_get_32();
    struct decision d = resolve_input(&kyria_state, &layout_routes, e);
    kyria_sample(KY_ROUTE, start);
    if (e.kind != KY_EDGE) return d;
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_KYRIA_STATUS)
    if (e.edge.down && d.edge == KY_IGNORE) kyria_type_cancel();
#endif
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

