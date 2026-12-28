/* Exercise the production migration with an in-memory settings service. */
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <errno.h>

#define ZMK_KEYMAP_LAYERS_LEN 6
#define ARG_UNUSED(x) ((void)(x))
#define LOG_MODULE_REGISTER(...)
#define LOG_INF(...) do { if (0) printf(__VA_ARGS__); } while (0)
#define LOG_ERR(...) LOG_INF(__VA_ARGS__)
#define SYS_INIT(f, ...) static int (*const init_fn)(void) = f
static void k_panic(void) { assert(!"unexpected panic"); }

typedef ssize_t (*settings_read_cb)(void *, void *, size_t);
typedef int (*settings_load_direct_cb)(const char *, size_t, settings_read_cb, void *, void *);
struct setting { char name[64]; uint8_t data[32]; size_t len; };
static struct setting store[128];
static int writes, fail_write, fail_read;

static struct setting *get(const char *name) {
    for (size_t i=0; i<128; ++i) {
        if (store[i].len && !strcmp(store[i].name,name)) return &store[i];
    }
    return NULL;
}
static int settings_subsys_init(void) { return 0; }
static int settings_save_one(const char *name, const void *value, size_t len) {
    if (++writes == fail_write) return -EIO;
    struct setting *entry=get(name);
    if (!len) {
        if (entry) entry->len=0;
        return 0;
    }
    if (!entry) {
        for (size_t i=0; i<128; ++i) if (!store[i].len) { entry=&store[i]; break; }
    }
    assert(entry && len <= sizeof(entry->data));
    strcpy(entry->name,name);
    memcpy(entry->data,value,len);
    entry->len=len;
    return 0;
}
static int settings_delete(const char *name) { return settings_save_one(name,NULL,0); }
static ssize_t read_data(void *arg, void *dst, size_t len) {
    struct setting *entry=arg;
    if (fail_read && !strcmp(entry->name,"keymap/l/0/51")) return -EIO;
    assert(len == entry->len);
    memcpy(dst,entry->data,len);
    return (ssize_t)len;
}
static int settings_load_subtree_direct(const char *prefix, settings_load_direct_cb cb, void *param) {
    size_t n=strlen(prefix);
    for (size_t i=0; i<128; ++i) {
        struct setting *entry=&store[i];
        if (!entry->len || strncmp(entry->name,prefix,n)) continue;
        const char *tail=entry->name+n;
        if (*tail && *tail!='/') continue;
        if (cb(*tail?tail+1:NULL,entry->len,read_data,entry,param)) break;
    }
    // Pinned Zephyr's wrapper ignores callback return codes.
    return 0;
}

#include "../src/layout_migration.c"

static void seed(void) {
    memset(store,0,sizeof(store));
    writes=fail_write=fail_read=0;
    assert(!settings_save_one("keymap/l/0/51","ABC",3));
    assert(!settings_save_one("keymap/l/2/58","XYZ",3));
    assert(!settings_save_one("keymap/l/2/50","enc",3));
    assert(!settings_save_one("keymap/l/0/1","key",3));
    assert(!settings_save_one("keymap/layer_order","ord",3));
    assert(!settings_save_one("bt/keys/bond","ble",3));
    assert(!settings_save_one("mouse_host/addr","mac",3));
    writes=0;
}
static void verify(void) {
    assert(!get("keymap/l/0/51") && !get("keymap/l/2/58"));
    assert(get("keymap/l/0/60") && !memcmp(get("keymap/l/0/60")->data,"ABC",3));
    assert(get("keymap/l/2/67") && !memcmp(get("keymap/l/2/67")->data,"XYZ",3));
    assert(!memcmp(get("keymap/l/2/50")->data,"enc",3));
    assert(!memcmp(get("keymap/l/0/1")->data,"key",3));
    assert(!memcmp(get("keymap/layer_order")->data,"ord",3));
    assert(!memcmp(get("bt/keys/bond")->data,"ble",3));
    assert(!memcmp(get("mouse_host/addr")->data,"mac",3));
    assert(get(MIGRATION_MARKER)->data[0]==1);
}
int main(void) {
    seed();
    assert(!init_fn());
    verify();
    /* New module overrides made after migration must stay put. */
    assert(!settings_save_one("keymap/l/0/51","new",3));
    assert(!migrate_layout_settings() && get("keymap/l/0/51"));
    for (int i=1; i<=5; ++i) {
        seed();
        fail_write=i;
        assert(migrate_layout_settings()==-EIO);
        assert(!get(MIGRATION_MARKER));
        fail_write=0;
        assert(!migrate_layout_settings());
        verify();
    }
    seed();
    fail_read=1;
    assert(migrate_layout_settings()==-EIO && !get(MIGRATION_MARKER));
    assert(get("keymap/l/0/51") && get("keymap/l/2/58"));
    puts("Studio migration, unrelated settings preservation, retry and idempotence passed");
}
