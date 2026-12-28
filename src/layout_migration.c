/*
 * Migrate the old EM06 position-specific Studio overrides before ZMK loads
 * keymap settings. No Bluetooth, layer names, order or unrelated bindings
 * are changed. An interrupted migration can safely resume: copy all records
 * before deleting any original, and persist the marker last.
 */
#include <errno.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>
#include <zmk/keymap.h>
#include "../config/layout.generated.h"

LOG_MODULE_REGISTER(kyria_layout_migration, CONFIG_ZMK_LOG_LEVEL);

#define MIGRATION_MARKER "kyria_layout/em06_positions_v2"
#define OLD_MOUSE_FIRST LD1
#define OLD_MOUSE_LAST RD1
#define MOUSE_COUNT (M7 - M0 + 1)
#define MAX_BINDING_BYTES 16

struct saved_binding {
    size_t len;
    uint8_t data[MAX_BINDING_BYTES];
};
static struct saved_binding old_bindings[ZMK_KEYMAP_LAYERS_LEN][MOUSE_COUNT];

struct marker_state { bool done; int error; };

static int read_marker(const char *key, size_t len, settings_read_cb read_cb,
                       void *cb_arg, void *param) {
    ARG_UNUSED(key);
    struct marker_state *state = param;
    uint8_t value = 0;
    if (len != sizeof(value)) return state->error = -EINVAL;
    ssize_t n = read_cb(cb_arg, &value, sizeof(value));
    if (n != (ssize_t)sizeof(value)) return state->error = n < 0 ? (int)n : -EIO;
    if (value != 1) return state->error = -EINVAL;
    state->done = true;
    return 0;
}

static int read_old_binding(const char *key, size_t len, settings_read_cb read_cb,
                            void *cb_arg, void *param) {
    int *callback_error = param;
    if (!key) return 0;
    char *end;
    unsigned long layer = strtoul(key, &end, 10);
    if (end == key || *end != '/') return 0;
    const char *position = end + 1;
    unsigned long pos = strtoul(position, &end, 10);
    if (end == position || *end != '\0' || pos < OLD_MOUSE_FIRST ||
        pos > OLD_MOUSE_LAST || layer >= ZMK_KEYMAP_LAYERS_LEN) return 0;
    if (len == 0) return 0; /* deleted setting */
    if (len > MAX_BINDING_BYTES) return *callback_error = -EOVERFLOW;
    struct saved_binding *entry = &old_bindings[layer][pos - OLD_MOUSE_FIRST];
    ssize_t n = read_cb(cb_arg, entry->data, len);
    if (n != (ssize_t)len) return *callback_error = n < 0 ? (int)n : -EIO;
    entry->len = len;
    return 0;
}

static int migrate_layout_settings(void) {
    struct marker_state marker_state = {0};
    int err = settings_subsys_init();
    if (err) return err;
    err = settings_load_subtree_direct(MIGRATION_MARKER, read_marker, &marker_state);
    if (err) return err;
    if (marker_state.error || marker_state.done) return marker_state.error;
    memset(old_bindings, 0, sizeof(old_bindings));
    int callback_error = 0;
    err = settings_load_subtree_direct("keymap/l", read_old_binding, &callback_error);
    if (err || callback_error) return err ? err : callback_error;
    char key[32];
    unsigned int count = 0;
    for (unsigned int layer = 0; layer < ZMK_KEYMAP_LAYERS_LEN; ++layer) {
        for (unsigned int offset = 0; offset < MOUSE_COUNT; ++offset) {
            struct saved_binding *entry = &old_bindings[layer][offset];
            if (!entry->len) continue;
            snprintf(key, sizeof(key), "keymap/l/%u/%u", layer, M0 + offset);
            err = settings_save_one(key, entry->data, entry->len);
            if (err) return err;
            ++count;
        }
    }
    for (unsigned int layer = 0; layer < ZMK_KEYMAP_LAYERS_LEN; ++layer) {
        for (unsigned int offset = 0; offset < MOUSE_COUNT; ++offset) {
            if (!old_bindings[layer][offset].len) continue;
            snprintf(key, sizeof(key), "keymap/l/%u/%u", layer, OLD_MOUSE_FIRST + offset);
            err = settings_delete(key);
            if (err) return err;
        }
    }
    const uint8_t marker = 1;
    err = settings_save_one(MIGRATION_MARKER, &marker, sizeof(marker));
    if (!err) LOG_INF("Migrated %u EM06 Studio bindings", count);
    return err;
}

static int layout_migration_init(void) {
    int err = migrate_layout_settings();
    if (err) {
        /* Do not start ZMK with stale bindings at the newly freed inputs.
         * Recovery: boot the previous firmware or repair settings storage. */
        LOG_ERR("EM06 layout settings migration failed: %d", err);
        k_panic();
    }
    return err;
}

/* ZMK calls settings_load() in main(), after APPLICATION init. */
SYS_INIT(layout_migration_init, APPLICATION, 99);
