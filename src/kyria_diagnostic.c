// Diagnostic image only. Physical events never select an output command.
#include <zephyr/kernel.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/input/input.h>
#include <zephyr/dt-bindings/input/input-event-codes.h>
#include <errno.h>
#include <zephyr/sys/printk.h>
#include <zmk/activity.h>
#include <zmk/endpoints.h>
#include <zmk/events/usb_conn_state_changed.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/events/sensor_event.h>
#include <zmk/hid.h>
#include <zmk/split/central.h>
#include <dt-bindings/zmk/hid_usage.h>
#include <dt-bindings/zmk/hid_usage_pages.h>
#include <string.h>
#include "kyria_input.h"
#include "kyria_metrics.h"
#include "kyria_build_info.h"
#include "em06_status.h"

BUILD_ASSERT(KYRIA_POSITION_COUNT == 68);
BUILD_ASSERT(ZMK_KEYMAP_SENSORS_LEN >= 2);
BUILD_ASSERT(DT_PROP_LEN(DT_NODELABEL(diagnostic_layer), bindings) == KYRIA_POSITION_COUNT);

static const struct device *const port = DEVICE_DT_GET(DT_CHOSEN(zmk_studio_rpc_uart));
struct sample {
    uint32_t ms;
    char kind;
    unsigned source;
    int a, b, c, d;
};
K_MSGQ_DEFINE(trace, sizeof(struct sample), 128, 4);
static atomic_t capturing, lost;

static void record(struct sample row) {
    if (atomic_get(&capturing) && k_msgq_put(&trace, &row, K_NO_WAIT)) atomic_inc(&lost);
}

// Called by the existing split and EM06 workers in place of the resolver.
struct decision kyria_dispatch(struct kyria_input e) {
    struct sample row = {.ms = e.at, .source = e.source};
    if (e.kind == KY_EDGE) {
        row.kind = 'K';
        row.a = e.edge.position;
        row.b = e.edge.down;
        row.c = e.edge.cancel;
        // Let ZMK see real activity. Every static binding is &none.
        raise_zmk_position_state_changed((struct zmk_position_state_changed){
            .position = e.edge.position, .source = e.source,
            .state = e.edge.down, .timestamp = e.at});
    } else if (e.kind == KY_FRAME) {
        row.kind = 'M';
        row.a = e.frame.x;
        row.b = e.frame.y;
        row.c = e.frame.wheel;
        row.d = e.frame.pan;
        // Notify the global activity callback without addressing the HID listener.
        input_report(NULL, INPUT_EV_REL, INPUT_REL_X, e.frame.x, true, K_NO_WAIT);
    } else {
        row.kind = 'X';
    }
    record(row);
    return (struct decision){0};
}

// Retain the raw values beside signed detents. In particular, the legacy val2
// ticks have different units from the fractional part of a degree sample.
void diagnostic_sensor(unsigned source, const struct zmk_sensor_event *sensor) {
    static int64_t remainder[CONFIG_ZMK_SPLIT_BLE_CENTRAL_PERIPHERALS][ZMK_KEYMAP_SENSORS_LEN];
    if (!sensor) {
        memset(remainder[source], 0, sizeof(remainder[source]));
        record((struct sample){.ms=k_uptime_get_32(), .kind='X', .source=source});
        return;
    }
    unsigned i = sensor->sensor_index;
    const struct zmk_sensor_config *cfg = zmk_sensors_get_config_at_index(i);
    struct sensor_value v = sensor->channel_data[0].value;
    int ticks = v.val2;
    if (v.val1) {
        if (!cfg || !cfg->triggers_per_rotation || cfg->triggers_per_rotation > 360) {
            atomic_inc(&lost);
            return;
        }
        int64_t step = (360 / cfg->triggers_per_rotation) * 1000000LL;
        remainder[source][i] += v.val1 * 1000000LL + v.val2;
        ticks = remainder[source][i] / step;
        remainder[source][i] %= step;
    }
    record((struct sample){sensor->timestamp, 'R', source, i, v.val1, v.val2, ticks});
}

static void line(const char *s) {
    while (*s) uart_poll_out(port, *s++);
    uart_poll_out(port, '\n');
}

// One bounded test, no arbitrary keystrokes or persistent holds. Even if
// submission fails, release each local claim and attempt its neutral report.
static int probe(void) {
    if (zmk_endpoint_get_selected().transport != ZMK_TRANSPORT_USB) return -ENODEV;
    int rc = zmk_hid_keyboard_press(HID_USAGE_KEY_KEYBOARD_F13);
    if (rc < 0) return rc;
    rc = zmk_endpoint_send_report(HID_USAGE_KEY);
    zmk_hid_keyboard_release(HID_USAGE_KEY_KEYBOARD_F13);
    int up = zmk_endpoint_send_report(HID_USAGE_KEY);
    if (rc || up) return rc ? rc : up;

    rc = zmk_hid_consumer_press(HID_USAGE_CONSUMER_MUTE);
    if (rc < 0) return rc;
    rc = zmk_endpoint_send_report(HID_USAGE_CONSUMER);
    zmk_hid_consumer_release(HID_USAGE_CONSUMER_MUTE);
    up = zmk_endpoint_send_report(HID_USAGE_CONSUMER);
    if (rc || up) return rc ? rc : up;

    rc = zmk_hid_mouse_button_press(2);
    if (rc < 0) return rc;
    zmk_hid_mouse_movement_set(12, -9);
    zmk_hid_mouse_scroll_set(-1, 1);
    rc = zmk_endpoint_send_mouse_report();
    zmk_hid_mouse_movement_set(0, 0);
    zmk_hid_mouse_scroll_set(0, 0);
    zmk_hid_mouse_button_release(2);
    up = zmk_endpoint_send_mouse_report();
    return rc ? rc : up;
}

// Diagnostic only. The linker redirects just these two calls. Faults are
// scoped to the serial thread so unrelated USB traffic is never rejected.
static atomic_t usb_hidden, reject_write;
extern const k_tid_t kyria_diag_uart;
bool __real_zmk_usb_is_hid_ready(void);
bool __wrap_zmk_usb_is_hid_ready(void) {
    if (k_current_get() == kyria_diag_uart && atomic_get(&usb_hidden)) return false;
    return __real_zmk_usb_is_hid_ready();
}

int __real_hid_int_ep_write(const struct device *, const uint8_t *, uint32_t, uint32_t *);
int __wrap_hid_int_ep_write(const struct device *dev, const uint8_t *data,
                            uint32_t len, uint32_t *written) {
    if (k_current_get() == kyria_diag_uart && atomic_cas(&reject_write, 1, 0)) return -EIO;
    return __real_hid_int_ep_write(dev, data, len, written);
}

static bool on_usb(void) {
    return zmk_endpoint_get_selected().transport == ZMK_TRANSPORT_USB &&
           zmk_usb_is_hid_ready();
}

static int keyboard(void) {
    return on_usb() ? zmk_endpoint_send_report(HID_USAGE_KEY) : -ENODEV;
}

static int mouse(void) {
    return on_usb() ? zmk_endpoint_send_mouse_report() : -ENODEV;
}

static bool neutral(void) {
    return !zmk_hid_get_explicit_mods() && !zmk_hid_get_keyboard_report()->body.modifiers &&
           !zmk_hid_keyboard_is_pressed(HID_USAGE_KEY_KEYBOARD_F13) &&
           !zmk_hid_get_mouse_report()->body.buttons;
}

static int marker(void) {
    zmk_hid_keyboard_press(HID_USAGE_KEY_KEYBOARD_F13);
    int rc = keyboard();
    zmk_hid_keyboard_release(HID_USAGE_KEY_KEYBOARD_F13);
    int up = keyboard();
    return rc ? rc : up;
}

// A holds Ctrl. B independently holds Ctrl and Shift. F13 marks the
// interval with just one owner left. Always unwind both claims.
static int overlap(bool release_b_first) {
    zmk_hid_register_mod(0);
    int rc = keyboard();
    zmk_hid_register_mod(0);
    zmk_hid_register_mod(1);
    if (!rc) rc = keyboard();
    zmk_hid_unregister_mod(0);
    if (release_b_first) zmk_hid_unregister_mod(1);
    if (!rc) rc = keyboard();
    if (!rc && zmk_hid_get_explicit_mods() != (release_b_first ? 1 : 3)) rc = -EINVAL;
    if (!rc) rc = marker();
    if (!release_b_first) {
        zmk_hid_unregister_mod(1);
        if (!rc) rc = keyboard();
    }
    zmk_hid_unregister_mod(0);
    int up = keyboard();
    return rc ? rc : up;
}

// Keep CDC alive while the real ZMK endpoint listener re-evaluates USB.
// Do not use set_preferred_transport(), which persists a settings change.
static int availability(bool hide) {
    atomic_set(&usb_hidden, hide);
    return raise_zmk_usb_conn_state_changed((struct zmk_usb_conn_state_changed){
        .conn_state = hide ? ZMK_USB_CONN_NONE : zmk_usb_get_conn_state()});
}

static int recovery(bool disconnect) {
    zmk_hid_register_mod(0);
    zmk_hid_keyboard_press(HID_USAGE_KEY_KEYBOARD_F13);
    zmk_hid_mouse_button_press(2);
    int rc = keyboard();
    if (!rc) rc = mouse();
    bool transition = disconnect && !rc;
    if (transition) {
        rc = availability(true);
        if (!rc && zmk_endpoint_get_selected().transport != ZMK_TRANSPORT_NONE) rc = -EINVAL;
    }

    // ZMK clears report bodies on a transport switch, but the underlying
    // modifier/button counts are still ours. Drop them even on failure.
    zmk_hid_keyboard_release(HID_USAGE_KEY_KEYBOARD_F13);
    zmk_hid_unregister_mod(0);
    zmk_hid_mouse_button_release(2);
    if (transition) {
        int restored = availability(false);
        if (!rc) rc = restored;
    } else if (!disconnect && !rc) {
        atomic_set(&reject_write, 1);
        int failed = keyboard();
        bool missed = atomic_clear(&reject_write);
        if (missed || failed != -EIO) rc = -EINVAL;
    }

    // Explicitly re-send both neutral reports after the failed release or
    // return to USB. A fresh click exposes leaked button reference counts.
    int key_up = keyboard();
    int button_up = mouse();
    if (rc || key_up || button_up || !neutral()) return -EIO;
    zmk_hid_mouse_button_press(2);
    rc = mouse();
    zmk_hid_mouse_button_release(2);
    button_up = mouse();
    return rc ? rc : button_up;
}

static int exercise(const char *cmd) {
    if (!on_usb() || zmk_ble_active_profile_is_connected() || !neutral()) return -EBUSY;
    int rc;
    if (!strcmp(cmd, "FIRST") || !strcmp(cmd, "LAST")) {
        rc = overlap(!strcmp(cmd, "LAST"));
    } else {
        rc = recovery(!strcmp(cmd, "LOSS"));
    }
    if (rc || !neutral()) return rc ? rc : -EINVAL;
    // A plain F13 tap must follow all releases, without resurrecting Ctrl.
    rc = marker();
    return rc ? rc : (neutral() ? 0 : -EINVAL);
}

static void command(const char *cmd) {
    static char buf[640];
    if (!strcmp(cmd, "ID")) {
        snprintk(buf, sizeof(buf), "KYRIA-DIAG 1 %s %d %d", KYRIA_BUILD_COMMIT,
                 KYRIA_POSITION_COUNT, (int)ZMK_KEYMAP_SENSORS_LEN);
        line(buf);
    } else if (!strcmp(cmd, "START")) {
        atomic_clear(&capturing);
        k_msgq_purge(&trace);
        atomic_clear(&lost);
        atomic_set(&capturing, 1);
        line("STARTED");
    } else if (!strcmp(cmd, "STOP")) {
        atomic_clear(&capturing);
        snprintk(buf, sizeof(buf), "STOPPED %d %u", (int)atomic_get(&lost),
                 k_msgq_num_used_get(&trace));
        line(buf);
    } else if (!strcmp(cmd, "STATUS")) {
        struct em06_diagnostics d = em06_get_diagnostics();
        uint8_t a=0, b=0;
        zmk_split_central_get_peripheral_battery_level(0, &a);
        zmk_split_central_get_peripheral_battery_level(1, &b);
        snprintk(buf, sizeof(buf), "STATE activity=%d slots=%u,%u EM06=%s battery=%d res=%u,%u",
                 zmk_activity_get_state(), a, b, d.stage, em06_get_battery().percentage, d.wheel, d.pan);
        line(buf);
        kyria_metrics(buf, sizeof(buf));
        line(buf);
        line("END");
    } else if (!atomic_get(&capturing) &&
               (!strcmp(cmd, "FIRST") || !strcmp(cmd, "LAST") ||
                !strcmp(cmd, "FAIL") || !strcmp(cmd, "LOSS"))) {
        snprintk(buf, sizeof(buf), "%s %d", cmd, exercise(cmd));
        line(buf);
    } else if (!strcmp(cmd, "PROBE") && !atomic_get(&capturing)) {
        snprintk(buf, sizeof(buf), "PROBE %d", probe());
        line(buf);
    } else line("ERR");
}

// Keep slow CDC writes off the system queue and out of Bluetooth callbacks.
static void serial_thread(void *a, void *b, void *c) {
    char cmd[16], buf[112];
    unsigned used=0;
    while (true) {
        uint32_t dtr=0;
        if (!device_is_ready(port) || uart_line_ctrl_get(port, UART_LINE_CTRL_DTR, &dtr) || !dtr) {
            atomic_clear(&capturing);
            used=0;
            k_sleep(K_MSEC(50));
            continue;
        }
        unsigned char ch;
        for (int i=0; i<32 && !uart_poll_in(port, &ch); i++) {
            if (ch == '\n') {
                if (used < sizeof(cmd)) {
                    cmd[used]=0;
                    command(cmd);
                } else line("ERR");
                used=0;
            } else if (ch < 32 || ch > 126) used=sizeof(cmd);
            else if (used < sizeof(cmd)) cmd[used++]=ch;
        }
        struct sample r;
        for (int i=0; i<8 && atomic_get(&capturing) && !k_msgq_get(&trace,&r,K_NO_WAIT); i++) {
            snprintk(buf,sizeof(buf),"%c %u %u %d %d %d %d", r.kind,r.ms,r.source,r.a,r.b,r.c,r.d);
            line(buf);
        }
        k_sleep(K_MSEC(2));
    }
}
K_THREAD_DEFINE(kyria_diag_uart, 2560, serial_thread, NULL, NULL, NULL, 7, 0, 500);
