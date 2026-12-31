#include <stdbool.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include "kyria_metrics.h"

// Upper bounds in microseconds. Final bin uses the observed maximum.
static const unsigned bounds[] = {32, 64, 125, 250, 500, 999, 1500, 2000, 4000, 8000, 16000};
struct histogram {
    uint32_t bins[ARRAY_SIZE(bounds)+1], count, worst;
};
static struct histogram stats[KY_METRICS];
static unsigned peak, drops, errors;
static struct k_spinlock lock;

void kyria_sample(enum metric metric, uint32_t start) {
    uint32_t us = k_cyc_to_us_ceil32(k_cycle_get_32() - start);
    unsigned i = 0;
    while (i < ARRAY_SIZE(bounds) && us > bounds[i]) i++;
    struct histogram *h = &stats[metric];
    k_spinlock_key_t key = k_spin_lock(&lock);
    h->bins[i]++;
    h->count++;
    if (us > h->worst) h->worst = us;
    k_spin_unlock(&lock, key);
}

void kyria_backlog(unsigned depth, int error) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (depth > peak) peak = depth;
    if (error) drops++;
    k_spin_unlock(&lock, key);
}

static unsigned percentile(const struct histogram *h, unsigned pct) {
    uint64_t n = 0;
    for (unsigned i=0; i<ARRAY_SIZE(bounds); i++) {
        n += h->bins[i];
        if (n*100 >= (uint64_t)pct*h->count) return MIN(bounds[i], h->worst);
    }
    return h->worst;
}

int kyria_metrics(char *out, size_t size) {
    static const char *names[] = {"ballQ","splitQ","route","edge","frame","usb","usbWait","usbTX","inputUSB"};
    size_t free_bytes = 0;
    k_thread_stack_space_get(&k_sys_work_q.thread, &free_bytes);
    k_spinlock_key_t key = k_spin_lock(&lock);
    unsigned q = peak, lost = drops, failed = errors;
    k_spin_unlock(&lock, key);
    int n = snprintk(out, size, "Q %u Drop %u USBerr %u Free %u\nus n p50 p95 p99 max\n",
                     q, lost, failed, (unsigned)free_bytes);
    for (unsigned i=0; i<KY_METRICS && n>=0 && (size_t)n<size; i++) {
        key = k_spin_lock(&lock);
        struct histogram h = stats[i];
        k_spin_unlock(&lock, key);
        n += snprintk(out+n, size-n, "%s %u %u %u %u %u\n", names[i], h.count,
                     percentile(&h,50), percentile(&h,95), percentile(&h,99), h.worst);
    }
    return n;
}

static int measure_usb(int (*send)(void)) {
    uint32_t start = k_cycle_get_32();
    int rc = send();
    kyria_sample(KY_USB, start);
    if (rc) {
        k_spinlock_key_t key = k_spin_lock(&lock);
        errors++;
        k_spin_unlock(&lock, key);
    }
    return rc;
}

int __real_zmk_usb_hid_send_keyboard_report(void);
int __real_zmk_usb_hid_send_mouse_report(void);
int __wrap_zmk_usb_hid_send_keyboard_report(void) {
    return measure_usb(__real_zmk_usb_hid_send_keyboard_report);
}
int __wrap_zmk_usb_hid_send_mouse_report(void) {
    return measure_usb(__real_zmk_usb_hid_send_mouse_report);
}

#if defined(CONFIG_KYRIA_USB_PROFILE) || !defined(__ZEPHYR__)
// One in-flight interrupt transfer, protected by ZMK's HID semaphore.
// The completion callback runs before the next waiter gets the semaphore.
struct attribution {
    uint32_t arrival, sent;
    uint32_t *completion;
    bool tagged, active;
};
static struct attribution current_input, pending_tx;

void kyria_begin_input(uint32_t arrival, uint32_t *completion) {
    current_input = (struct attribution){.arrival=arrival, .completion=completion, .tagged=true};
}
void kyria_end_input(void) { current_input.tagged=false; }

void zmk_hid_tx_start(uint32_t waiting) {
    kyria_sample(KY_WAIT_USB, waiting);
    k_spinlock_key_t key = k_spin_lock(&lock);
    pending_tx = current_input;
    pending_tx.sent = k_cycle_get_32();
    pending_tx.active = true;
    k_spin_unlock(&lock,key);
}
void zmk_hid_tx_cancel(void) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    pending_tx.active = false;
    k_spin_unlock(&lock,key);
}
void zmk_hid_tx_complete(void) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    struct attribution tx = pending_tx;
    pending_tx.active = false;
    if (tx.active && tx.tagged && tx.completion)
        *tx.completion = k_cyc_to_us_ceil32(k_cycle_get_32()-tx.arrival);
    k_spin_unlock(&lock,key);
    if (!tx.active) return;
    kyria_sample(KY_TX, tx.sent);
    if (tx.tagged) kyria_sample(KY_LATENCY, tx.arrival);
}
#else
void kyria_begin_input(uint32_t arrival, uint32_t *completion) {
    (void)arrival;
    (void)completion;
}
void kyria_end_input(void) {}
#endif
