#pragma once
#include <stdint.h>

struct em06_diagnostics {
    const char *stage, *error_at;
    unsigned bonded, linked, scans, matches, connections, found, map_len;
    int map_diff;
    unsigned valid, accepted, attempted, rx, mouse, keyboard, other, last_len;
    int error;
    unsigned disconnect, auth, key_size, security, bond_complete, retries, mtu;
    unsigned preflight, confirmed, wheel, pan, pnp, known;
};

struct em06_battery_status {
    const char *stage, *source;
    int error, notify_status, percentage;
    unsigned handle;
    int64_t updated_at;
};

struct em06_diagnostics em06_get_diagnostics(void);
struct em06_battery_status em06_get_battery(void);
