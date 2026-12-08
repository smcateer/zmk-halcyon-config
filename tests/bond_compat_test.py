#!/usr/bin/env python3
"""Compile the actual patched persistence functions against a mock settings backend.

Uses the exact relevant Zephyr key fields and tests both 32- and 64-bit ABI
alignment. This verifies serialization/restore logic, not hardware or NVS.
"""
import pathlib
import subprocess
import tempfile

source = (pathlib.Path(__file__).resolve().parents[1] /
          "patches/zephyr/keys_compat.c").read_text()
defines = source[source.index("#define BT_KEYS_STORAGE_LEN_COMPAT"):
                 source.index("#if defined(CONFIG_BT_KEYS_OVERWRITE_OLDEST)")]
functions = source[source.index("int bt_keys_store(struct bt_keys *keys)"):
                   source.index("static void id_add(")]
prefix = r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <errno.h>
#define CONFIG_BT_SETTINGS 1
#define CONFIG_BT_ID_MAX 1
#define CONFIG_BT_KEYS_OVERWRITE_OLDEST 0
#define IS_ENABLED(x) (x)
#define BUILD_ASSERT(x, msg) _Static_assert(x, msg)
#define ROUND_UP(x,a) (((x)+(a)-1)/(a)*(a))
#define LOG_ERR(...) ((void)0)
#define LOG_WRN(...) ((void)0)
#define LOG_DBG(...) ((void)0)
#define BT_ID_DEFAULT 0
#define BT_KEYS_PERIPH_LTK 1
#define BT_KEYS_IRK 2
#define BT_KEYS_LTK 4
#define BT_KEYS_LTK_P256 32
#define BT_KEYS_ALL 63
typedef struct { uint8_t type, val[6]; } bt_addr_le_t;
struct bt_ltk { uint8_t rand[8], ediv[2], val[16]; };
struct bt_irk { uint8_t val[16], rpa[6]; };
#define COMMON_FIELDS \
    uint8_t id; bt_addr_le_t addr; uint8_t state; \
    uint8_t storage_start[0] __attribute__((aligned(ABI_ALIGNMENT))); \
    uint8_t enc_size, flags; uint16_t keys; struct bt_ltk ltk; struct bt_irk irk;
struct old_keys { COMMON_FIELDS };
struct bt_keys { COMMON_FIELDS struct bt_ltk periph_ltk; };
#define BT_KEYS_STORAGE_LEN (sizeof(struct bt_keys)-offsetof(struct bt_keys,storage_start))
#define OLD_LEN (sizeof(struct old_keys)-offsetof(struct old_keys,storage_start))
static struct bt_keys pool;
static unsigned char normal[128], legacy_record[128];
static size_t normal_len, legacy_len;
static int bt_settings_store_keys(uint8_t id, const bt_addr_le_t *addr,
                                  const void *val, size_t len) {
    (void)id; (void)addr; memcpy(normal,val,len); normal_len=len; return 0;
}
static int bt_settings_store(const char *path,uint8_t id,const bt_addr_le_t *addr,
                             const void *val,size_t len) {
    (void)id; (void)addr; assert(!strcmp(path,"lkeys"));
    memcpy(legacy_record,val,len); legacy_len=len; return 0;
}
static int bt_settings_delete_keys(uint8_t id,const bt_addr_le_t *addr) {
    (void)id; (void)addr; normal_len=0; return 0;
}
static int bt_settings_delete(const char *path,uint8_t id,const bt_addr_le_t *addr) {
    (void)id; (void)addr; assert(!strcmp(path,"lkeys")); legacy_len=0; return 0;
}
static struct bt_keys *bt_keys_find_addr(uint8_t id,const bt_addr_le_t *addr) {
    (void)id; (void)addr; return pool.keys ? &pool : NULL;
}
static struct bt_keys *bt_keys_find(int type,uint8_t id,const bt_addr_le_t *addr) {
    (void)type; return bt_keys_find_addr(id,addr);
}
static struct bt_keys *bt_keys_get_addr(uint8_t id,const bt_addr_le_t *addr) {
    pool.id=id; pool.addr=*addr; return &pool;
}
static int bt_settings_decode_key(const char *name,bt_addr_le_t *addr) {
    (void)name; memset(addr,1,sizeof(*addr)); return 0;
}
static int settings_name_next(const char *name,const char **next) {
    (void)name; *next=NULL; return 13;
}
typedef ssize_t (*settings_read_cb)(void *,void *,size_t);
struct record { const void *p; size_t len; };
static ssize_t read_record(void *arg,void *out,size_t max) {
    const struct record *r=arg; size_t n=r->len<max?r->len:max;
    if(n) memcpy(out,r->p,n);
    return n;
}
"""
suffix = r"""
int main(void) {
    _Static_assert(KYRIA_SC_RECORD_LEN == OLD_LEN,"SC on-flash ABI");
    struct old_keys old={0};
    old.enc_size=16; old.flags=16; old.keys=BT_KEYS_LTK_P256|BT_KEYS_IRK;
    memset(&old.ltk,0x5a,sizeof(old.ltk));
    memset(&old.irk,0x7b,sizeof(old.irk));
    struct record rec={old.storage_start,OLD_LEN};
    assert(keys_set("0000000000001",rec.len,read_record,&rec)==0);
    assert(pool.keys==old.keys && pool.enc_size==16);
    assert(!memcmp(&pool.ltk,&old.ltk,sizeof(old.ltk)));
    assert(!memcmp(&pool.irk,&old.irk,sizeof(old.irk)));
    struct bt_ltk zero={0};
    assert(!memcmp(&pool.periph_ltk,&zero,sizeof(zero)));
    assert(bt_keys_store(&pool)==0);
    assert(normal_len==OLD_LEN && legacy_len==0);
    assert(!memcmp(normal,old.storage_start,OLD_LEN));
    /* Malformed lengths must not delete or overwrite the existing bond. */
    rec.len=OLD_LEN-1;
    assert(keys_set("0000000000001",rec.len,read_record,&rec)==-EINVAL);
    assert(normal_len==OLD_LEN && pool.keys==old.keys);
    /* Legacy keys are written only into the experimental subtree. */
    pool.keys=BT_KEYS_LTK|BT_KEYS_PERIPH_LTK;
    memset(&pool.periph_ltk,0xab,sizeof(pool.periph_ltk));
    assert(bt_keys_store(&pool)==0);
    assert(normal_len==0 && legacy_len==BT_KEYS_STORAGE_LEN);
    memset(&pool,0,sizeof(pool));
    rec=(struct record){legacy_record,legacy_len};
    assert(legacy_keys_set("0000000000001",rec.len,read_record,&rec)==0);
    assert(pool.keys==(BT_KEYS_LTK|BT_KEYS_PERIPH_LTK));
    assert(pool.periph_ltk.val[0]==0xab);
    assert(keys_set("0000000000001",rec.len,read_record,&rec)==-EINVAL);
    /* An SC record takes precedence over stale legacy material. */
    rec=(struct record){old.storage_start,OLD_LEN};
    assert(keys_set("0000000000001",rec.len,read_record,&rec)==0);
    rec=(struct record){legacy_record,legacy_len};
    assert(legacy_keys_set("0000000000001",rec.len,read_record,&rec)==0);
    assert(pool.keys==old.keys);
    /* Legacy tombstone cannot erase a live SC bond. */
    rec=(struct record){NULL,0};
    assert(legacy_keys_set("0000000000001",0,read_record,&rec)==0);
    assert(pool.keys==old.keys);
    assert(bt_keys_store(&pool)==0 && normal_len==OLD_LEN && legacy_len==0);
    return 0;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    c = pathlib.Path(tmp) / "test.c"
    exe = pathlib.Path(tmp) / "test"
    c.write_text(prefix + defines + functions + suffix)
    for align in (4, 8):
        subprocess.run(["cc", "-std=gnu11", "-Wall", "-Wextra", "-Werror",
                        "-DABI_ALIGNMENT=" + str(align), str(c), "-o", str(exe)],
                       check=True)
        subprocess.run([str(exe)], check=True)
        print(f"Bond storage tests passed (alignment={align})")
