// Shared US-layout diagnostic output. Stream one key at a time so neither
// diagnostic can exhaust the global ZMK queue or interleave with the other.
#include <zephyr/kernel.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/hid.h>
#include <dt-bindings/zmk/keys.h>
#include "kyria_text.h"

#include <string.h>
#include <zmk/events/position_state_changed.h>

#define TAP_MS 5
#define WAIT_MS 5

static struct {
    char buffer[KYRIA_TEXT_CAPACITY];
    size_t length, cursor;
    uint32_t active_key;
    bool down, busy;
} typing;
static K_MUTEX_DEFINE(typing_lock);

/* ASCII for an English/US HID keycode map, matching the existing keymap. */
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
    case '$': return LS(N4);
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

static void type_next(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(next_key, type_next);

// Called with typing_lock held, including on a mid-key abort.
static void finish(void) {
    if (typing.down) {
        typing.down = false;
        raise_zmk_keycode_state_changed_from_encoded(typing.active_key, false, k_uptime_get());
    }
    zmk_hid_masked_modifiers_clear();
    typing.busy = false;
}

static void type_next(struct k_work *work) {
    ARG_UNUSED(work);
    k_mutex_lock(&typing_lock, K_FOREVER);
    if (typing.busy) {
        if (typing.down) {
            typing.down = false;
            raise_zmk_keycode_state_changed_from_encoded(typing.active_key, false, k_uptime_get());
            typing.cursor++;
        } else {
            typing.active_key = ascii_key(typing.buffer[typing.cursor]);
            typing.down = true;
            raise_zmk_keycode_state_changed_from_encoded(typing.active_key, true, k_uptime_get());
        }
        if (typing.cursor == typing.length ||
            k_work_reschedule(&next_key, K_MSEC(typing.down ? TAP_MS : WAIT_MS)) < 0)
            finish();
    }
    k_mutex_unlock(&typing_lock);
}

bool kyria_type_busy(void) {
    k_mutex_lock(&typing_lock, K_FOREVER);
    bool busy = typing.busy;
    k_mutex_unlock(&typing_lock);
    return busy;
}

int kyria_type(const char *text) {
    if (!text || !*text) return -EINVAL;
    size_t n = strlen(text);
    if (n >= sizeof(typing.buffer)) return -EMSGSIZE;
    k_mutex_lock(&typing_lock, K_FOREVER);
    int rc = -EBUSY;
    if (!typing.busy) {
        memcpy(typing.buffer, text, n);
        typing.length = n;
        typing.cursor = 0;
        typing.busy = true;
        typing.down = false;
        zmk_hid_masked_modifiers_set(0xFF);
        rc = k_work_reschedule(&next_key, K_NO_WAIT);
        if (rc < 0) finish();
    }
    k_mutex_unlock(&typing_lock);
    return rc < 0 ? rc : 0;
}

void kyria_type_cancel(void) {
    k_mutex_lock(&typing_lock, K_FOREVER);
    if (typing.busy) {
        k_work_cancel_delayable(&next_key);
        finish();
    }
    k_mutex_unlock(&typing_lock);
}

// Module sources precede ZMK combo, hold-tap and keymap listeners. Synthetic
// typing raises keycodes only. Rotations and pointer motion have no position.
static int cancel_on_press(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *ev = as_zmk_position_state_changed(eh);
    if (ev && ev->state) kyria_type_cancel();
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(kyria_interrupt, cancel_on_press);
ZMK_SUBSCRIPTION(kyria_interrupt, zmk_position_state_changed);
