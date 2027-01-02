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
#ifdef CONFIG_KYRIA_REPLAY
#include <errno.h>
#include <zephyr/random/random.h>
#include <zmk/activity.h>
#include <zmk/endpoints.h>
#include <zmk/usb.h>
#include <zmk/split/central.h>
#include "em06_status.h"
#include "kyria_build_info.h"

static struct wake_counts {
    unsigned suspend, resume, reset, detach, configured, busy_suspend, busy_resume;
    unsigned split[2], lost[2], again, last_start_ms;
    int last_error;
} wake;
#endif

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
#ifdef CONFIG_KYRIA_REPLAY
        wake.last_error = rc;
        if (rc == -EAGAIN) wake.again++;
#endif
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
#ifdef CONFIG_KYRIA_REPLAY
    wake.last_start_ms = k_uptime_get_32();
#endif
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

#ifdef CONFIG_KYRIA_REPLAY
// Count actual controller callbacks. Workqueue notifications can merge a
// suspend and resume. Never cancel a transfer or change endpoint selection.
static usb_dc_status_callback forward_status;

static void observe_status(enum usb_dc_status_code status, const uint8_t *params) {
    if (status != USB_DC_SOF) {
        k_spinlock_key_t key = k_spin_lock(&lock);
        switch (status) {
        case USB_DC_SUSPEND:
            wake.suspend++;
            wake.busy_suspend += pending_tx.active;
            break;
        case USB_DC_RESUME:
            wake.resume++;
            wake.busy_resume += pending_tx.active;
            break;
        case USB_DC_RESET: wake.reset++; break;
        case USB_DC_DISCONNECTED: wake.detach++; break;
        case USB_DC_CONFIGURED: wake.configured++; break;
        default: break;
        }
        k_spin_unlock(&lock, key);
    }
    if (forward_status) forward_status(status, params);
}

int __real_usb_enable(usb_dc_status_callback cb);
int __wrap_usb_enable(usb_dc_status_callback cb) {
    forward_status = cb;
    return __real_usb_enable(observe_status);
}

void kyria_wake_split(unsigned source, bool disconnected) {
    if (source >= ARRAY_SIZE(wake.split)) return;
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (disconnected) wake.lost[source]++;
    else wake.split[source]++;
    k_spin_unlock(&lock, key);
}

int kyria_wake_snapshot(char *out, size_t size) {
    // A per-boot label distinguishes a restart even if the old uptime was short.
    static uint32_t boot;
    if (!boot) boot = sys_rand32_get() | 1U;
    uint8_t a = 0, b = 0;
    zmk_split_central_get_peripheral_battery_level(0, &a);
    zmk_split_central_get_peripheral_battery_level(1, &b);
    struct em06_diagnostics mouse = em06_get_diagnostics();
    struct em06_battery_status battery = em06_get_battery();
    k_spinlock_key_t key = k_spin_lock(&lock);
    const struct wake_counts w = wake;
    unsigned now = k_uptime_get_32();
    bool active = pending_tx.active;
    unsigned started = stats[KY_WAIT_USB].count, done = stats[KY_TX].count;
    unsigned failed = errors, dropped = drops, processed = stats[KY_SPLIT_WAIT].count;
    unsigned ball = stats[KY_WAIT].count;
    k_spin_unlock(&lock, key);
    return snprintk(out, size,
        "WAKE1 fw=%s boot=%u ms=%u activity=%d usb=%d ready=%d selected=%d"
        " suspend=%u resume=%u reset=%u detach=%u config=%u busySuspend=%u busyResume=%u"
        " start=%u done=%u pending=%d ageMs=%u errors=%u again=%u lastErr=%d drops=%u"
        " slot0=%u slot1=%u lost0=%u lost1=%u splitWork=%u battery0=%u battery1=%u"
        " mouseLink=%u mouseRx=%u mouseWork=%u mouseLost=%u mouseBattery=%d mouseSampleMs=%u",
        KYRIA_BUILD_COMMIT, boot, now, zmk_activity_get_state(), zmk_usb_get_status(),
        zmk_usb_is_hid_ready(), zmk_endpoint_get_selected().transport == ZMK_TRANSPORT_USB,
        w.suspend, w.resume, w.reset, w.detach, w.configured, w.busy_suspend, w.busy_resume,
        started, done, active, active ? now - w.last_start_ms : 0,
        failed, w.again, w.last_error, dropped, w.split[0], w.split[1], w.lost[0], w.lost[1],
        processed, a, b, mouse.linked, mouse.rx, ball, mouse.disconnect, battery.percentage,
        (unsigned)battery.updated_at);
}
#endif
