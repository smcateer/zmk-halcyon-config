#!/usr/bin/env python3
"""Guarded, idempotent changes to the pinned ZMK smooth scrolling path."""
import hashlib
import pathlib
import subprocess
import sys

PIN = "e905dcf17c422118f406ab5bd38a13c55a3d09d9"
app = pathlib.Path(sys.argv[1]).resolve()


def replace(source, old, new):
    if source.count(old) != 1:
        raise SystemExit("Unexpected ZMK source: " + old)
    return source.replace(old, new, 1)


def listener(s):
    s = replace(s, "#include <zmk/pointing/resolution_multipliers.h>",
                "#include <zmk/pointing/resolution_multipliers.h>\n"
                "#include <zmk/kyria_scroll.h>\n#include <zmk/ble_mouse_host.h>")
    s = replace(s, "    int16_t wheel_remainder;\n    int16_t h_wheel_remainder;",
                "    struct kyria_scroll_axis wheel_axis, h_wheel_axis;")
    start = s.index("static void apply_resolution_scaling(")
    end = s.index("#endif // IS_ENABLED(CONFIG_ZMK_POINTING_SMOOTH_SCROLLING)", start)
    return s[:start] + """static void apply_resolution_scaling(struct input_listener_data *data, struct input_event *evt) {
    if (evt->type != INPUT_EV_REL) return;
    struct kyria_scroll_axis *axis;
    struct zmk_endpoint_instance endpoint = zmk_endpoint_get_selected();
    struct zmk_pointing_resolution_multipliers res =
        zmk_pointing_resolution_multipliers_get_profile(endpoint);
    unsigned multiplier;
    switch (evt->code) {
    case INPUT_REL_WHEEL:
        axis = &data->wheel_axis;
        multiplier = res.wheel + 1;
        break;
    case INPUT_REL_HWHEEL:
        axis = &data->h_wheel_axis;
        multiplier = res.hor_wheel + 1;
        break;
    default:
        return;
    }

    // EM06 reports raw counts, each representing half a conventional detent.
    // Other sources (including encoder scroll) retain their old whole ticks.
    bool em06 = false;
#if DT_NODE_HAS_STATUS(DT_NODELABEL(mouse_host), okay)
    em06 = evt->dev == DEVICE_DT_GET(DT_NODELABEL(mouse_host));
#endif
    evt->value = kyria_scroll_scale(axis, evt->value, em06 ? 2 : 1,
                                   multiplier, zmk_endpoint_instance_to_index(endpoint),
                                   em06 ? em06_scroll_epoch() : 0);
}
""" + s[end:]


def profiles(s):
    # Default feature value zero means one count per detent until host SET_REPORT.
    s = replace(s, ".wheel = 15,", ".wheel = 0,")
    return replace(s, ".hor_wheel = 15,", ".hor_wheel = 0,")


def usb_hid(s):
    s = replace(s, "static void in_ready_cb(const struct device *dev) { k_sem_give(&hid_sem); }",
                """extern void kyria_usb_write(uint32_t waiting);
extern void kyria_usb_done(void);
extern void kyria_usb_cancel(void);
static void in_ready_cb(const struct device *dev) {
    kyria_usb_done();
    k_sem_give(&hid_sem);
}""")
    s = replace(s, "        k_sem_take(&hid_sem, K_MSEC(30));",
                """        ; /* a declaration follows this case label */
        uint32_t waiting = k_cycle_get_32();
        k_sem_take(&hid_sem, K_MSEC(30));
        kyria_usb_write(waiting);""")
    s = replace(s, "            k_sem_give(&hid_sem);",
                "            kyria_usb_cancel();\n            k_sem_give(&hid_sem);")
    return scroll_report(s)


def scroll_report(s):
    return replace(s, "            res_feature_report.body.wheel_res = mult.wheel;",
                   "            res_feature_report.report_id = ZMK_HID_REPORT_ID_MOUSE;\n"
                   "            res_feature_report.body.wheel_res = mult.wheel;")


def usb(s):
    s = replace(s, "#include <zmk/usb_hid.h>",
                "#include <zmk/usb_hid.h>\n"
                "#if IS_ENABLED(CONFIG_ZMK_POINTING_SMOOTH_SCROLLING)\n"
                "#include <zmk/pointing/resolution_multipliers.h>\n#endif")
    return replace(s, "    usb_status = status;",
                   """#if IS_ENABLED(CONFIG_ZMK_POINTING_SMOOTH_SCROLLING)
    if (status == USB_DC_RESET || status == USB_DC_DISCONNECTED) {
        zmk_pointing_resolution_multipliers_set_profile(
            (struct zmk_pointing_resolution_multipliers){0},
            (struct zmk_endpoint_instance){.transport = ZMK_TRANSPORT_USB});
    }
#endif
    usb_status = status;""")


patches = [
    ("src/pointing/input_listener.c", "cd18f791e44c7fb0814adce906667b03eb3e653e", listener),
    ("src/pointing/resolution_multipliers.c", "fa7984623d873237c8da0f4c7c6200cc5368c63d", profiles),
    ("src/usb_hid.c", "9adc7db809252d2f1dfa8f4d8ec8d1d4d97fc834", usb_hid),
    ("src/usb.c", "cf76341eee2cba541c58c122910e794458ab3cab", usb),
]
changes = []
for rel, sha, transform in patches:
    original = subprocess.check_output(
        ["git", "-C", str(app), "show", f"{PIN}:app/{rel}"])
    actual_sha = hashlib.sha1(b"blob " + str(len(original)).encode() + b"\0" + original).hexdigest()
    if actual_sha != sha:
        raise SystemExit(f"Unexpected pinned ZMK blob {rel}: {actual_sha}")
    modified = transform(original.decode()).encode()
    target = app / rel
    current = target.read_bytes()
    # West caches may contain the previous scroll-only patch.
    previous = scroll_report(original.decode()).encode() if transform is usb_hid else original
    if current not in (original, previous, modified):
        raise SystemExit(f"Unexpected local ZMK source {rel}; refusing to patch")
    changes.append((target, current, modified))
for target, current, modified in changes:
    if current != modified:
        target.write_bytes(modified)
print("Kyria Resolution Multiplier compatibility patch applied")
