// Exercise the production serial commands and scheduler with a virtual clock.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../src/kyria_input.h"
#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))
#define DEVICE_DT_GET(x) NULL
#define ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL 255
#define ZMK_TRANSPORT_USB 1
#define K_WORK_DELAYABLE_DEFINE(name,cb) int name
#define K_NO_WAIT 0
#define K_TICKS(v) (v)
#define K_MSEC(v) (v)
#define K_SECONDS(v) ((v)*1000)
#define k_work_cancel_delayable(p) (*(p)=0)
#define k_work_reschedule(p,t) (*(p)=(t))
#define k_work_schedule(p,t) (*(p)=(t))
#define k_ms_to_ticks_ceil64(t) ((int64_t)(t))
#define k_ticks_to_us_floor32(t) ((t)*1000)
#define k_uptime_get() now
#define k_uptime_ticks() now
#define k_ticks_to_ms_floor64(t) (t)
#define k_cycle_get_32() now
#define zmk_keymap_highest_layer_active() 0
#define zmk_endpoint_get_selected() endpoint
#define em06_scroll_epoch() 0
#define SYS_INIT(...)
#define snprintk snprintf
#define uart_poll_in(d,c) (-1)
#define uart_poll_out(d,c) putchar(c)
#define uart_line_ctrl_get(d,k,p) (*(p)=1)
#define device_is_ready(d) ((d)==NULL)
struct k_work { int value; };
struct zmk_sensor_event {
    int timestamp,sensor_index,channel_data_size;
    struct { struct { int val2; } value; } channel_data[1];
};
static int64_t now;
static struct { int transport; } endpoint = {1};
static int turns, clicks, zoom;
static void raise_zmk_sensor_event(struct zmk_sensor_event e) {
    turns += e.channel_data[0].value.val2;
}
#include "../src/kyria_replay.c"
#include "../config/input_routes.h"
struct resolver kyria_state;
bool kyria_neutral(void) {
    for (unsigned p=0;p<KYRIA_POSITION_COUNT;p++) if (kyria_state.held[p]) return false;
    return true;
}
void kyria_sample(enum metric m,uint32_t t) {assert(m==KY_OUTPUT);}
void kyria_replay_base(void) {}
int kyria_metrics(char *buf,size_t len) {return snprintf(buf,len,"test");}
struct decision kyria_dispatch(struct kyria_input in) {
    struct decision d=resolve_input(&kyria_state,&layout_routes,in);
    clicks+=d.edge==KY_TAP;
    return d;
}
void kyria_output_frame(struct kyria_motion_result m,uint32_t epoch) {
    zoom+=m.zoom_steps;
}
static void arm(void) {
    command("STOP");
    command("ARM");
    assert(state==ARMED);
    assert(replay_physical(LT3,true) && replay_physical(LT3,false));
    command("CLEAR");
    assert(state==READY);
}
int main(void) {
    start_replay();
    poll_serial(NULL);
    command("RUN");
    assert(state==IDLE);
    // Outside an armed replay session LT3 is passed to the ordinary keymap.
    assert(!replay_physical(LT3,true) && !replay_physical(LT3,false));
    arm();
    assert(!append("0 1 25 0")); // pairing control
    assert(!append("0 1 3 0")); // physical replay trigger is never injected
    assert(!append("0 0 65 0"));
    command("+0 1 65 0");
    command("RUN");
    assert(state==READY);
    command("+30 2 0 -48");
    command("+50 2 0 -48");
    command("+100 0 65 0");
    command("+150 4 0 -1");
    assert(!append("110 2 1 1"));
    command("RUN");
    assert(state==RUNNING);
    for (now=0;now<=150;now++) tick(NULL);
    assert(state==DONE && turns==-1 && zoom==1 && !clicks && items[3].actual_us==100000);
    for (int p=M0; p<=M3; p+=3) {
        arm();
        char cmd[32];
        for (int i=0;i<(p==M0 ? 2 : 4);i++) {
            snprintf(cmd,sizeof(cmd),"+%d %d %d 0",i*40,1-i%2,p);
            command(cmd);
        }
        command("RUN");
        for (int i=0;i<=120;i++,now++) tick(NULL);
        assert(state==DONE && kyria_state.locked.map);
        command("CLEAR");
        assert(state==READY && !kyria_state.locked.map);
    }
    for (int test=0; test<3; test++) {
        arm();
        command("+0 1 65 0");
        command("+1000 0 65 0");
        command("RUN");
        tick(NULL);
        assert(owned[M5]);
        if (!test) replay_physical(LT3,true);
        if (test==1) now+=751;
        if (test==2) endpoint.transport=0;
        tick(NULL);
        assert(state==ABORTED && !owned[M5] && !clicks);
        replay_physical(LT3,false);
    }
    puts("Scheduler, physical start, manual abort, heartbeat and USB loss passed");
}

void kyria_begin_input(uint32_t t,uint32_t *p) { (void)t; (void)p; }
void kyria_end_input(void) {}
