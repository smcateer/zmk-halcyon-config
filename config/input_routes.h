#pragma once
// Optional examples: .precision_hold = LT5, .fast_hold = M4.
// These two keep the normal binding and add a held effect.
static const struct routes layout_routes = {
    .zoom_hold = M5,
    .precision_hold = -1,
    .fast_hold = -1,
};
