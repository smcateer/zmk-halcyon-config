#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zmk/split/central.h>
#include "kyria_status.h"
#include "kyria_metrics.h"
#include "kyria_build_info.h"
#include "em06_status.h"

#define BAR_WIDTH 12

static const char firmware_template[] =
    "FIRMWARE\n"
    "Branch: %s\n"
    "Commit: %s\n"
    "Built: %s\n";

static const char battery_template[] =
    "BATTERY\n"
    "LEFT   [%s]  %s\n"
    "RIGHT  [%s]  %s\n"
#if IS_ENABLED(CONFIG_ZMK_BLE_MOUSE_HOST)
    "EM06   [%s]  %s\n"
#endif
    ;

#if IS_ENABLED(CONFIG_ZMK_BLE_MOUSE_HOST)
static const char em06_template[] =
    "EM06\n"
    "Stage: %s\n"
    "Bond: %u Link: %u\n"
    "Scan: %u Match: %u Conn: %u\n"
    "HID: %u Map: %u/166 Diff: %d Valid: %u\n"
    "Sub queued: %u/%u\n"
    "RX: %u Mouse: %u Key: %u Other: %u Len: %u\n"
    "Error: %s %d Disc: %u\n"
    "Peer auth: %u Key size: %u\n"
    "Sec: %u Bonded: %u Retry: %u\n"
    "MTU: %u Preflight: %u Sub OK: %u\n"
    "Res: %u/%u\n"
    "PnP: %u Known map: %u\n"
    "BAS: %s %d H: %u Sub: %d Pct: %d\n"
    "Source: %s Age: %s\n";

static int format_em06(char *out, size_t size) {
    struct em06_diagnostics d = em06_get_diagnostics();
    struct em06_battery_status b = em06_get_battery();
    char age[16] = "--";
    if (b.percentage >= 0)
        snprintk(age, sizeof(age), "%us", (unsigned)((k_uptime_get() - b.updated_at) / 1000));
    return snprintk(out, size, em06_template,
        d.stage, d.bonded, d.linked, d.scans, d.matches, d.connections,
        d.found, d.map_len, d.map_diff, d.valid, d.accepted, d.attempted,
        d.rx, d.mouse, d.keyboard, d.other, d.last_len, d.error_at, d.error, d.disconnect,
        d.auth, d.key_size, d.security, d.bond_complete, d.retries, d.mtu,
        d.preflight, d.confirmed, d.wheel, d.pan, d.pnp, d.known,
        b.stage, b.error, b.handle, b.notify_status, b.percentage, b.source, age);
}
#endif

struct battery_line {
    char bar[BAR_WIDTH + 1];
    char pct[5];
};

static struct battery_line battery_line(int pct) {
    struct battery_line line = {.pct = "--%"};
    if (pct > 100) pct = -1;
    int filled = pct < 0 ? 0 : (pct * BAR_WIDTH + 50) / 100;
    for (int i = 0; i < BAR_WIDTH; i++) line.bar[i] = i < filled ? '#' : '-';
    if (pct >= 0) snprintk(line.pct, sizeof(line.pct), "%d%%", pct);
    return line;
}

int kyria_format_status(unsigned type, uint8_t source, char *out, size_t capacity) {
    if (!out || !capacity) return -EINVAL;
    if (type == STATUS_FIRMWARE)
        return snprintk(out, capacity, firmware_template, KYRIA_BUILD_BRANCH,
                        KYRIA_BUILD_COMMIT, KYRIA_BUILD_TIME);
    if (type == STATUS_PERFORMANCE) {
        int n = snprintk(out, capacity, "PERFORMANCE\n");
        if (n > 0 && (size_t)n < capacity)
            n += kyria_metrics(out+n, capacity-n);
        return n;
    }
#if IS_ENABLED(CONFIG_ZMK_BLE_MOUSE_HOST)
    if (type == STATUS_EM06) return format_em06(out, capacity);
#endif
    // LT4 is on the left. Pairing order does not identify the two halves.
    if (type != STATUS_BATTERY || source >= 2 || ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT != 2)
        return -EINVAL;
    uint8_t left = 0, right = 0;
    zmk_split_central_get_peripheral_battery_level(source, &left);
    zmk_split_central_get_peripheral_battery_level(1 - source, &right);
    // Split battery zero means unavailable. The EM06 can report a confirmed zero.
    struct battery_line l = battery_line(left ? left : -1);
    struct battery_line r = battery_line(right ? right : -1);
#if IS_ENABLED(CONFIG_ZMK_BLE_MOUSE_HOST)
    struct battery_line m = battery_line(em06_get_battery().percentage);
#endif
    return snprintk(out, capacity, battery_template, l.bar, l.pct, r.bar, r.pct
#if IS_ENABLED(CONFIG_ZMK_BLE_MOUSE_HOST)
                    , m.bar, m.pct
#endif
    );
}
