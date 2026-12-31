#pragma once
#include "kyria_metrics.h"

// The two producers share admission accounting and fairness. Their recovery
// policies differ. A split overflow still needs service to release held keys.
static inline void kyria_submit(struct k_work *work, unsigned depth, int error, bool reset) {
    kyria_backlog(depth, error);
    if (!error || reset) k_work_submit(work);
}

static inline void kyria_yield(struct k_work *work, bool more) {
    if (more) k_work_submit(work);
}
