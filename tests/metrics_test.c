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
#include "../src/kyria_metrics.c"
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
    puts("Timing histogram bounds, counter wrap and USB errors passed");
}
