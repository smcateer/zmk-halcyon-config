// Compile the actual producer and worker with deterministic scheduling.
#include <assert.h>
#include <stdio.h>
#include "../src/kyria_input.h"
#define CONFIG_ZMK_SPLIT_BLE_CENTRAL_PERIPHERALS 2
#define BUILD_ASSERT(x) _Static_assert(x,#x)
#define BIT(n) (1u<<(n))
#define K_WORK_DEFINE(n,cb) struct k_work n
struct k_work { int pending; };
struct k_spinlock { int locked; };
typedef int k_spinlock_key_t;
static int k_spin_lock(struct k_spinlock *s) { assert(!s->locked++); return 0; }
static void k_spin_unlock(struct k_spinlock *s,int key) { assert(!key && s->locked--); }
static void k_work_submit(struct k_work *w) { w->pending=1; }
static int64_t now;
#define k_ticks_to_ms_floor64(t) (t)
static int64_t k_uptime_ticks(void) { return now; }
static uint32_t k_cycle_get_32(void) { return now; }
enum { KEY, ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_SENSOR_EVENT };
struct zmk_split_transport_peripheral_event {
    int type;
    union {
        struct { int position, pressed; } key_position_event;
        struct { int sensor_index, channel_data; } sensor_event;
    } data;
};
struct zmk_sensor_event { int64_t timestamp; int channel_data_size,sensor_index,channel_data[1]; };
static int sensors, failed, edges;
static void raise_zmk_sensor_event(struct zmk_sensor_event ev) {
    assert(ev.channel_data[0]==-3 && ev.sensor_index==1 && ev.timestamp==7);
    sensors++;
}
#include "../src/kyria_split.c"
#include "../config/input_routes.h"
struct resolver kyria_state;
struct decision kyria_dispatch(struct kyria_input e) {
    assert(!guard.locked && e.at<=now);
    struct decision d=resolve_input(&kyria_state,&layout_routes,e);
    assert(d.edge==KY_FORWARD);
    edges++;
    return d;
}
void kyria_sample(enum metric metric,uint32_t start) {
    assert(metric==KY_SPLIT_WAIT && start<=now);
}
void kyria_backlog(unsigned depth,int error) { assert(depth<=KY_CAPACITY); failed+=error; }
static void drain(void) {
    while (split_work.pending) {
        split_work.pending=0;
        run(&split_work);
    }
}
static void send_edge(int src,int p,int down) {
    struct zmk_split_transport_peripheral_event ev={KEY,.data.key_position_event={p,down}};
    assert(zmk_split_ble_input(src,&ev));
}
int main(void) {
    send_edge(0,LT5,1);
    send_edge(1,RT5,1);
    drain();
    assert(edges==2);
    now=7;
    struct zmk_split_transport_peripheral_event ev={1,.data.sensor_event={1,-3}};
    zmk_split_ble_input(0,&ev);
    send_edge(0,LT2,1);
    zmk_split_ble_input(0,NULL);
    zmk_split_ble_input(1,&ev);
    send_edge(0,LT1,1);
    now=12;
    drain();
    assert(sensors==1 && edges==4);
    assert(!kyria_state.held[LT5] && !kyria_state.held[LT2]);
    assert(kyria_state.held[RT5] && kyria_state.held[LT1]);
    for (int i=0;i<KY_CAPACITY;i++) send_edge(0,LT2,!(i%2));
    send_edge(0,LT1,0);
    assert(failed==1);
    drain();
    assert(edges==6);
    for (int p=0;p<KYRIA_POSITION_COUNT;p++) assert(!kyria_state.held[p]);
    for (int i=0;i<1000;i++) {
        send_edge(1,RT5,1);
        send_edge(1,RT5,0);
        drain();
    }
    assert(edges==2006 && !queue.count && !queue.reset);
    puts("Split overflow, cleanup, stale sensor/edge, reconnect and wraparound passed");
}

void kyria_begin_input(uint32_t t,uint32_t *p) { (void)t; (void)p; }
void kyria_end_input(void) {}
