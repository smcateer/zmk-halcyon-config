#include <zephyr/kernel.h>
#include <zmk/split/transport/central.h>
#include <zmk/events/position_state_changed.h>
#include "kyria_input.h"
#include "../config/input_routes.h"
#include "kyria_text.h"

struct resolver kyria_state;

// Only physical adapters call this. Combo replay and synthetic keycodes
// never re-enter it. All three producers run on the system workqueue.
struct decision kyria_dispatch(struct kyria_input e) {
    struct decision d = resolve_input(&kyria_state, &layout_routes, e);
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
    return d;
}

// Intercept only the active transport's physical edges, before ZMK capture.
// Preserve transport selection, battery, sensor and input handling upstream.
extern const struct zmk_split_transport_central *active_transport;
int __real_zmk_split_transport_central_peripheral_event_handler(
    const struct zmk_split_transport_central *, uint8_t, struct zmk_split_transport_peripheral_event);
int __wrap_zmk_split_transport_central_peripheral_event_handler(
    const struct zmk_split_transport_central *transport, uint8_t source,
    struct zmk_split_transport_peripheral_event ev) {
    if (transport != active_transport ||
        ev.type != ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_KEY_POSITION_EVENT)
        return __real_zmk_split_transport_central_peripheral_event_handler(transport, source, ev);
    if (ev.data.key_position_event.position >= KYRIA_POSITION_COUNT) return -EINVAL;
    kyria_dispatch((struct kyria_input){
        .kind = KY_EDGE, .source = source, .at = k_uptime_get(),
        .edge = {ev.data.key_position_event.position, ev.data.key_position_event.pressed, false}});
    return 0;
}
