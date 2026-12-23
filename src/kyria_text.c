// Shared US-layout diagnostic output. Stream one key at a time so neither
// diagnostic can exhaust the global ZMK queue or interleave with the other.
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/hid.h>
#include <dt-bindings/zmk/keys.h>
#include "kyria_text.h"

#define TAP_MS 20
#define WAIT_MS 10
static atomic_t busy;
static char buffer[384];
static size_t length, cursor;
static bool down;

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
static K_WORK_DELAYABLE_DEFINE(typing, type_next);

static void type_next(struct k_work *work) {
    ARG_UNUSED(work);
    if (cursor == length) {
        zmk_hid_masked_modifiers_clear();
        atomic_clear(&busy);
        return;
    }
    down = !down;
    raise_zmk_keycode_state_changed_from_encoded(ascii_key(buffer[cursor]), down, k_uptime_get());
    if (!down) cursor++;
    k_work_reschedule(&typing, K_MSEC(down ? TAP_MS : WAIT_MS));
}

bool kyria_text_begin(void) {
    if (!atomic_cas(&busy, 0, 1)) return false;
    length = cursor = 0;
    down = false;
    return true;
}

void kyria_text_char(char ch) {
    if (length < sizeof(buffer)) buffer[length++] = ch;
}

void kyria_text_write(const char *s) {
    while (*s) kyria_text_char(*s++);
}

void kyria_text_start(void) {
    zmk_hid_masked_modifiers_set(0xFF);
    k_work_reschedule(&typing, K_NO_WAIT);
}
