// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Tadashi Kadowaki
// Keymap behavior: log the mouse bond address, connection state, and parsed
// HID report layout to the console.

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/logging/log.h>

#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/behavior_queue.h>
#include <dt-bindings/zmk/keys.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>
#include <zmk/ble_mouse_host.h>

LOG_MODULE_DECLARE(ble_mouse_host, CONFIG_ZMK_BLE_MOUSE_HOST_LOG_LEVEL);

#define KP_DEV DEVICE_DT_NAME(DT_INST(0, zmk_behavior_key_press))
#define TAP_MS 20
#define WAIT_MS 10
#define END_SEQUENCE 1
static atomic_t printing;
static uint32_t ascii_key(char ch) {
    if (ch >= 'a' && ch <= 'z') {
        return A + (ch - 'a');
    }
    if (ch >= 'A' && ch <= 'Z') {
        return LS((A + (ch - 'A')));
    }
    switch (ch) {
    case ' ': return SPACE;
    case '[': return LBKT;
    case ']': return RBKT;
    case '#': return LS(N3);
    case '-': return MINUS;
    case '%': return LS(N5);
    case '\n': return ENTER;
    case '0': return N0;
    case '1': return N1;
    case '2': return N2;
    case '3': return N3;
    case '4': return N4;
    case '5': return N5;
    case '6': return N6;
    case '7': return N7;
    case '8': return N8;
    case '9': return N9;
    case ':': return COLON;
    case ';': return SEMICOLON;
    case '_': return UNDERSCORE;
    case '/': return SLASH;
    case '.': return PERIOD;
    case ',': return COMMA;
    case '+': return PLUS;
    case '=': return EQUAL;
    case '!': return LS(N1);
    case '@': return LS(N2);
    case '(struct zmk_behavior_binding *binding,
                      struct zmk_behavior_binding_event event) {
    if (!atomic_cas(&printing, 0, 1)) return ZMK_BEHAVIOR_OPAQUE;
    char status[320];
    em06_status_text(status, sizeof(status));
    zmk_ble_mouse_host_dump();
    type_text(&event, status);
    struct zmk_behavior_binding end = {.behavior_dev = binding->behavior_dev, .param1 = END_SEQUENCE};
    if (zmk_behavior_queue_add(&event, end, false, 0) < 0) atomic_clear(&printing);
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_released(struct zmk_behavior_binding *binding,
                       struct zmk_behavior_binding_event event) {
    ARG_UNUSED(event);
    if (binding->param1 == END_SEQUENCE) atomic_clear(&printing);
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_mouse_host_dump_api = {
    .binding_pressed = on_pressed,
    .binding_released = on_released,
};

static int behavior_mouse_host_dump_init(const struct device *dev) {
    ARG_UNUSED(dev);
    return 0;
}

#define DT_DRV_COMPAT zmk_behavior_mouse_host_dump

BEHAVIOR_DT_INST_DEFINE(0, behavior_mouse_host_dump_init, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_mouse_host_dump_api);
: return LS(N4);
    case '^': return LS(N6);
    case '&': return LS(N7);
    case '*': return LS(N8);
    case '(': return LS(N9);
    case ')': return LS(N0);
    case '{': return LS(LBKT);
    case '}': return LS(RBKT);
    case '\\': return BACKSLASH;
    case '|': return PIPE;
    case '\'': return SINGLE_QUOTE;
    case '"': return DOUBLE_QUOTES;
    case '`': return GRAVE;
    case '~': return TILDE;
    case '<': return LS(COMMA);
    case '>': return LS(PERIOD);
    default: return QUESTION;
    }
}

static void type_char(struct zmk_behavior_binding_event *event, char ch) {
    struct zmk_behavior_binding kp = {
        .behavior_dev = KP_DEV,
        .param1 = ascii_key(ch),
    };
    zmk_behavior_queue_add(event, kp, true, TAP_MS);
    zmk_behavior_queue_add(event, kp, false, WAIT_MS);
}

static void type_text(struct zmk_behavior_binding_event *event, const char *s) {
    while (*s) {
        type_char(event, *s++);
    }
}


static int on_pressed(struct zmk_behavior_binding *binding,
                      struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding);
    ARG_UNUSED(event);
    zmk_ble_mouse_host_dump();
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_released(struct zmk_behavior_binding *binding,
                       struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding);
    ARG_UNUSED(event);
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_mouse_host_dump_api = {
    .binding_pressed = on_pressed,
    .binding_released = on_released,
};

static int behavior_mouse_host_dump_init(const struct device *dev) {
    ARG_UNUSED(dev);
    return 0;
}

#define DT_DRV_COMPAT zmk_behavior_mouse_host_dump

BEHAVIOR_DT_INST_DEFINE(0, behavior_mouse_host_dump_init, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_mouse_host_dump_api);
