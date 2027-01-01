#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../src/em06_battery_policy.h"

#define IS_ENABLED(x) 1
#define CONFIG_ZMK_BLE_MOUSE_HOST 1
#define snprintk snprintf
#define KYRIA_BUILD_BRANCH "test"
#define KYRIA_BUILD_COMMIT "abcdef0"
#define KYRIA_BUILD_TIME "2026-12-26 12:00"
#define ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT 2
static uint8_t halves[] = {89,87};
static unsigned half_reads, em06_reads;
static void zmk_split_central_get_peripheral_battery_level(unsigned slot, uint8_t *out) {
    half_reads++;
    *out = halves[slot];
}
static struct battery_cache cache = {.status = {.percentage = -1, .source = "none", .stage = "idle"}};
struct em06_battery_status em06_get_battery(void) { em06_reads++; return cache.status; }
struct em06_diagnostics em06_get_diagnostics(void) {
    return (struct em06_diagnostics){.stage = "ready", .error_at = "none"};
}
static unsigned metrics_calls;
int kyria_metrics(char *out, size_t size) {
    metrics_calls++;
    return snprintf(out, size, "Q 1 Drop 0 USBerr 0 Free 1120\nus n p50 p95 p99 max\n");
}
#define k_uptime_get() 50000
#include "../src/kyria_status.c"

struct k_work { int delay; };
#define K_MUTEX_DEFINE(name) int name
#define k_mutex_lock(m,t) assert(++*(m) == 1)
#define k_mutex_unlock(m) assert(--*(m) == 0)
#define K_WORK_DELAYABLE_DEFINE(name,fn) struct k_work name
#define k_work_reschedule(w,d) ((w)->delay = (d))
#define k_work_cancel_delayable(w) ((w)->delay = -1)
#define K_MSEC(x) (x)
#define K_NO_WAIT 0
#define ARG_UNUSED(x) (void)(x)
#define ZMK_LISTENER(name,fn)
#define ZMK_SUBSCRIPTION(name,event)
#define ZMK_EV_EVENT_BUBBLE 0
typedef struct zmk_position_state_changed {bool state;} zmk_event_t;
#define as_zmk_position_state_changed(e) (e)
enum { A=4,N1=30,N2,N3,N4,N5,N6,N7,N8,N9,N0,ENTER,SPACE,LBKT,RBKT,MINUS,
       COLON,SEMICOLON,UNDERSCORE,SLASH,PERIOD,COMMA,PLUS,EQUAL,BACKSLASH,PIPE,
       SINGLE_QUOTE,DOUBLE_QUOTES,GRAVE,TILDE,QUESTION };
#define LS(x) ((x) | 0x100)
static int mask, events;
static uint32_t held;
#define zmk_hid_masked_modifiers_clear() (mask = 0)
#define zmk_hid_masked_modifiers_set(x) (mask = (x))
static void raise_zmk_keycode_state_changed_from_encoded(uint32_t key, bool down, int t) {
    assert(mask && t == 50000);
    if (down) assert(!held);
    else assert(held == key);
    held = down ? key : 0;
    events++;
}
#include "../src/kyria_text.c"

int main(void) {
    char out[KYRIA_TEXT_CAPACITY];
    assert(battery_sample(&cache,0,"uuid",0,0,0)==5);
    assert(cache.status.percentage==-1);
    assert(battery_sample(&cache,90,"uuid",5000,0,0)==900);
    int n = kyria_format_status(STATUS_FIRMWARE,1,out,sizeof(out));
    assert(n==(int)strlen(out));
    assert(!strcmp(out,"FIRMWARE\nBranch: test\nCommit: abcdef0\nBuilt: 2026-12-26 12:00\n"));
    // Firmware is not tied to a split slot and does not fetch battery status.
    assert(kyria_format_status(STATUS_FIRMWARE,255,out,sizeof(out)) == n);
    assert(half_reads == 0 && em06_reads == 0 && metrics_calls == 0);
    n = kyria_format_status(STATUS_BATTERY,1,out,sizeof(out));
    assert(n==(int)strlen(out));
    assert(!strcmp(out,"BATTERY\n"
                       "LEFT   [##########--]  87%\nRIGHT  [###########-]  89%\nEM06   [###########-]  90%\n"));
    assert(half_reads == 2 && em06_reads == 1);
    assert(kyria_format_status(STATUS_BATTERY,0,out,sizeof(out)) == n);
    assert(!strcmp(out,"BATTERY\n"
                       "LEFT   [###########-]  89%\nRIGHT  [##########--]  87%\nEM06   [###########-]  90%\n"));
    assert(kyria_format_status(STATUS_EM06,1,out,sizeof(out))>0);
    assert(!strncmp(out,"EM06\n",5));
    assert(strstr(out,"Source: uuid Age: 45s\n"));
    assert(metrics_calls == 0);
    n = kyria_format_status(STATUS_PERFORMANCE,1,out,sizeof(out));
    assert(n == (int)strlen(out) && metrics_calls == 1);
    assert(!strcmp(out,"PERFORMANCE\nQ 1 Drop 0 USBerr 0 Free 1120\nus n p50 p95 p99 max\n"));
    // Performance is a dongle-wide report, independent of the input source.
    assert(kyria_format_status(STATUS_PERFORMANCE,255,out,sizeof(out)) == n);
    assert(metrics_calls == 2);
    assert(kyria_format_status(STATUS_PERFORMANCE,1,out,8) >= 8 && metrics_calls == 2);
    assert(kyria_format_status(STATUS_PERFORMANCE,1,out,24) >= 24 && metrics_calls == 3);
    assert(kyria_format_status(STATUS_PERFORMANCE,1,out,0) < 0 && metrics_calls == 3);
    assert(battery_sample(&cache,0,"notify",6000,0,1)==5);
    assert(battery_sample(&cache,0,"notify",7000,0,1)==0);
    assert(battery_sample(&cache,0,"uuid",11000,0,0)==30);
    assert(cache.status.percentage==90);
    assert(battery_sample(&cache,0,"uuid",41000,0,0)==900);
    assert(cache.status.percentage==0);
    halves[0]=0;
    assert(kyria_format_status(STATUS_BATTERY,0,out,sizeof(out))>0);
    assert(strstr(out,"LEFT   [------------]  --%") && strstr(out,"EM06   [------------]  0%"));
    assert(battery_sample(&cache,-1,"uuid",0,-1,0)==5);
    assert(battery_sample(&cache,-1,"uuid",0,-1,0)==30);
    assert(battery_sample(&cache,-1,"uuid",0,-1,0)==900);
    assert(cache.status.percentage==-1);
    assert(kyria_format_status(STATUS_BATTERY,2,out,sizeof(out))<0);
    assert(kyria_format_status(STATUS_EM06,1,out,12)>=12);

    // Cancel at every press/release boundary, including before the first tick.
    for (int ticks=0;ticks<=8;ticks++) {
        events=0;
        assert(kyria_type("A##\n")==0);
        assert(kyria_type("other")==-EBUSY);
        assert(cancel_on_press(&(zmk_event_t){false})==0 && kyria_type_busy());
        for(int i=0;i<ticks;i++) {
            assert(next_key.delay==(i ? 5 : 0));
            type_next(NULL);
        }
        assert(kyria_type_busy()==(ticks<8));
        assert(cancel_on_press(&(zmk_event_t){true})==ZMK_EV_EVENT_BUBBLE);
        type_next(NULL);
        assert(!mask && !held && !kyria_type_busy() && events==ticks+(ticks%2));
    }
    puts("Status, cancellation and battery tests passed");
}
