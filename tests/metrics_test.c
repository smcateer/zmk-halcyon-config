#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))
#define MIN(a,b) ((a)<(b) ? (a) : (b))
#define snprintk snprintf
static uint32_t clock_value;
#define k_cycle_get_32() clock_value
#define k_cyc_to_us_ceil32(v) (v)
struct k_spinlock {int locked;};
typedef int k_spinlock_key_t;
static int k_spin_lock(struct k_spinlock *s) { assert(!s->locked++); return 0; }
static void k_spin_unlock(struct k_spinlock *s,int key) { assert(!key && s->locked--); }
struct {int thread;} k_sys_work_q;
static void k_thread_stack_space_get(int *thread,size_t *n) {
    assert(thread==&k_sys_work_q.thread);
    *n=432;
}
#include "../src/em06_status.h"
#define CONFIG_KYRIA_REPLAY 1
#define KYRIA_BUILD_COMMIT "test"
#define sys_rand32_get() 42U
#define k_uptime_get_32() clock_value
#define zmk_usb_get_status() USB_DC_RESUME
#define zmk_usb_is_hid_ready() 1
#define zmk_activity_get_state() 0
#define ZMK_TRANSPORT_USB 1
#define zmk_endpoint_get_selected() ((struct {int transport;}){ZMK_TRANSPORT_USB})
#define zmk_split_central_get_peripheral_battery_level(i,p) (*(p)=75+(i))
#define em06_get_diagnostics() ((struct em06_diagnostics){.rx=320,.linked=1})
static struct em06_battery_status sample = {.percentage=-1};
#define em06_get_battery() (sample)
enum usb_dc_status_code { USB_DC_SOF, USB_DC_SUSPEND, USB_DC_RESUME, USB_DC_RESET,
                          USB_DC_DISCONNECTED, USB_DC_CONFIGURED };
typedef void (*usb_dc_status_callback)(enum usb_dc_status_code, const uint8_t *);
#include "../src/kyria_metrics.c"

static usb_dc_status_callback notify;
int __real_usb_enable(usb_dc_status_callback cb) { notify=cb; return 0; }
static int calls;
static void receive(enum usb_dc_status_code status, const uint8_t *data) {
    assert(!lock.locked && !data);
    if (status==USB_DC_RESET) zmk_hid_tx_cancel();
    calls++;
}

static void suspend_trace(void) {
    char buf[768];
    assert(!__wrap_usb_enable(receive));
    notify(USB_DC_CONFIGURED,NULL);
    notify(USB_DC_SOF,NULL);
    kyria_wake_split(0,false);
    kyria_wake_split(1,true);
    clock_value=UINT32_MAX-10;
    zmk_hid_tx_start(clock_value);
    notify(USB_DC_SUSPEND,NULL);
    notify(USB_DC_RESUME,NULL);
    clock_value=20;
    int n=kyria_wake_snapshot(buf,sizeof(buf));
    assert(n>0 && n<(int)sizeof(buf) && calls==4);
    assert(strstr(buf,"WAKE1 fw=test boot=43 ms=20"));
    assert(strstr(buf,"suspend=1 resume=1 reset=0 detach=0 config=1 busySuspend=1 busyResume=1"));
    assert(strstr(buf,"pending=1 ageMs=31"));
    assert(strstr(buf,"slot0=1 slot1=0 lost0=0 lost1=1"));
    assert(strstr(buf,"mouseRx=320") && strstr(buf,"mouseBattery=-1 mouseSampleMs=0"));
    sample.percentage=60;
    sample.updated_at=9;
    notify(USB_DC_RESET,NULL);
    assert(!pending_tx.active && calls==5);
    kyria_wake_snapshot(buf,sizeof(buf));
    assert(strstr(buf,"mouseBattery=60 mouseSampleMs=9"));
    sample.updated_at=19;
    kyria_wake_snapshot(buf,sizeof(buf));
    assert(strstr(buf,"mouseBattery=60 mouseSampleMs=19"));
    assert(strstr(buf,"reset=1") && strstr(buf,"pending=0 ageMs=0"));
}

int __real_zmk_usb_hid_send_keyboard_report(void) { clock_value+=200; return 0; }
int __real_zmk_usb_hid_send_mouse_report(void) { clock_value+=30000; return -1; }

int main(void) {
    for (int i=1;i<=100;i++) {
        clock_value=i<=50 ? 15 : i<=95 ? 65 : i<=99 ? 800 : 20000;
        kyria_sample(KY_ROUTE,0);
    }
    clock_value=UINT32_MAX-40;
    assert(!__wrap_zmk_usb_hid_send_keyboard_report());
    assert(__wrap_zmk_usb_hid_send_mouse_report()==-1);
    kyria_backlog(12,0);
    kyria_backlog(1,-1);
    uint32_t done = UINT32_MAX;
    clock_value = 100;
    kyria_begin_input(50, &done);
    zmk_hid_tx_start(90);
    kyria_end_input();
    clock_value = 500;
    zmk_hid_tx_complete();
    assert(done == 450);
    zmk_hid_tx_start(500);
    zmk_hid_tx_cancel();
    zmk_hid_tx_complete();
    assert(stats[KY_LATENCY].count == 1 && stats[KY_TX].count == 1);
    char buf[400];
    int n=kyria_metrics(buf,sizeof buf);
    assert(n>0 && n==(int)strlen(buf));
    assert(strstr(buf,"Q 12 Drop 1 USBerr 1 Free 432\n"));
    assert(strstr(buf,"route 100 32 125 999 20000\n"));
    assert(strstr(buf,"usb 2 250 30000 30000 30000\n"));
    assert(strstr(buf,"frame 0 0 0 0 0\n"));
    assert(kyria_metrics(buf,8)>=8);
    suspend_trace();
    puts("Timing histogram bounds, counter wrap and USB errors passed");
}
