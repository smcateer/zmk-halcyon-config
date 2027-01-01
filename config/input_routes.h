#pragma once
#include "../src/kyria_input.h"
#include "interactions.c"
// ZMK owns ordinary positions. An explicit ZMK binding masks any Base callback.
#define zmk(...) { .explicit_binding=true }
#define key(...) zmk()
#define mouse(...) zmk()
#define none() zmk()
#define toggle_map(overlay) { .explicit_binding=true, .hold=&overlay, .toggle=true }
#define hold_lock(overlay) { .explicit_binding=true, .hold=&overlay }
#define sk(...) zmk()
#define mode(...) zmk()
#define mode_toggle(...) zmk()
#define hml(...) zmk()
#define hmr(...) zmk()
#define phtl(...) zmk()
#define phtr(...) zmk()
#define encoder_hold(...) zmk()
#define tap_or_hold(tap,overlay) { .explicit_binding=true, .hold=&overlay }
#include "keymap.c"
static const struct routes layout_routes={maps, sizeof(maps)/sizeof(*maps)};
#undef tap_or_hold
#undef encoder_hold
#undef phtr
#undef phtl
#undef hmr
#undef hml
#undef mode_toggle
#undef mode
#undef sk
#undef hold_lock
#undef toggle_map
#undef none
#undef mouse
#undef key
#undef zmk
#undef action
