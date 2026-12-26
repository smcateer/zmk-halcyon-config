#pragma once
#include "em06_status.h"

#define EM06_REFRESH_SEC (15 * 60)

struct battery_cache {
    struct em06_battery_status status;
    unsigned retries;
    unsigned zeros;
};

// Return seconds to the next read. Preserve the last confirmed sample during
// retries. Never let repeated notifications substitute for confirmation reads.
static inline unsigned battery_sample(struct battery_cache *c, int pct, const char *source,
                                      int64_t now, int error, int notification) {
    struct em06_battery_status *b = &c->status;
    b->error = error;
    if (pct > 0 || (pct == 0 && !notification && c->zeros >= 2)) {
        b->percentage = pct;
        b->updated_at = now;
        b->source = source;
        c->zeros = c->retries = 0;
        return EM06_REFRESH_SEC;
    }
    if (pct == 0) {
        b->stage = "checking zero";
        if (notification && c->retries) return 0;
        c->zeros++;
    }
    if (c->retries < 2) return ++c->retries == 1 ? 5 : 30;
    b->percentage = -1;
    b->source = "none";
    b->updated_at = 0;
    b->stage = "unavailable";
    c->zeros = c->retries = 0;
    return EM06_REFRESH_SEC;
}
