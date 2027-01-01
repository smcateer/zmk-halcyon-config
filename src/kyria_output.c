#define DT_DRV_COMPAT zmk_ble_mouse_host
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/input/input.h>
#include <zephyr/dt-bindings/input/input-event-codes.h>
#include <zmk/ble_mouse_host.h>
#include <zmk/kyria_scroll.h>
#include "kyria_output.h"
#include "kyria_zoom.h"

static const struct device *const mh_dev = DEVICE_DT_INST_GET(0);

static void emit_motion(int dx, int dy, int wheel, int pan) {
    int remaining = !!dx + !!dy + !!wheel + !!pan;
    if (dx) input_report_rel(mh_dev, INPUT_REL_X, dx, --remaining == 0, K_NO_WAIT);
    if (dy) input_report_rel(mh_dev, INPUT_REL_Y, dy, --remaining == 0, K_NO_WAIT);
    if (wheel) input_report_rel(mh_dev, INPUT_REL_WHEEL, wheel, --remaining == 0, K_NO_WAIT);
    if (pan) input_report_rel(mh_dev, INPUT_REL_HWHEEL, pan, --remaining == 0, K_NO_WAIT);
}

static void emit_zoom(int steps, uint32_t epoch) {
    int direction = steps > 0 ? 1 : -1;
    while (steps && epoch == em06_scroll_epoch()) {
        kyria_zoom_roll(direction);
        steps -= direction;
    }
}


static struct kyria_scroll_axis vertical, horizontal;
void kyria_output_reset(void) { vertical = horizontal = (struct kyria_scroll_axis){0}; }

void kyria_output_frame(struct kyria_motion_result m, uint32_t epoch) {
    if (epoch != em06_scroll_epoch()) return;
    if (m.zoom_steps) emit_zoom(m.zoom_steps, epoch);
#if !IS_ENABLED(CONFIG_ZMK_POINTING_SMOOTH_SCROLLING)
    m.wheel = kyria_scroll_scale(&vertical, m.wheel, 4, 1, 0, epoch);
    m.pan = kyria_scroll_scale(&horizontal, m.pan, 4, 1, 0, epoch);
#endif
    emit_motion(m.x, m.y, m.wheel, m.pan);
}
