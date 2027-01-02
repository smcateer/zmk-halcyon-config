// Dedicated test image only. Both callbacks run on system work, never BT RX.
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/sys/printk.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/events/sensor_event.h>
#include <zmk/ble_mouse_host.h>
#include <zmk/keymap.h>
#include <zmk/endpoints.h>
#include <stdlib.h>
#include <string.h>
#include "kyria_replay.h"
#include "kyria_input.h"
#include "kyria_output.h"
#include "kyria_metrics.h"

#include "kyria_time.h"
static int64_t pressed_ticks[KYRIA_POSITION_COUNT];
static uint16_t down_ms[KYRIA_POSITION_COUNT];

static const struct device *const port = DEVICE_DT_GET(DT_CHOSEN(zmk_studio_rpc_uart));
static struct item {
    int16_t kind, a, b;
    uint16_t ms;
    uint32_t actual_us, usb_us;
} items[1024];
enum { IDLE, ARMED, READY, RUNNING, DONE, ABORTED };
static unsigned state, count, cursor;
static bool planned[KYRIA_POSITION_COUNT], owned[KYRIA_POSITION_COUNT], trigger;
static int64_t origin, last_contact;
static void tick(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(timer, tick);

static void edge(int p, bool down, bool cancel, int64_t ticks) {
    owned[p] = down;
    kyria_dispatch((struct kyria_input){.kind=KY_EDGE, .at=edge_time(pressed_ticks, p, down, ticks),
        .source=ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL, .edge={p, down, cancel}});
}

static void stop(void) {
    bool cleanup = state == RUNNING || state == DONE || state == READY;
    state = ABORTED;
    k_work_cancel_delayable(&timer);
    for (unsigned p=0; p<ARRAY_SIZE(owned); p++)
        if (owned[p]) edge(p, false, true, k_uptime_ticks());
    if (cleanup) {
        kyria_dispatch((struct kyria_input){.kind=KY_CLEAR_LOCK});
        kyria_replay_base();
    }
}

static bool neutral(void) {
    if (!kyria_neutral()) return false;
    return zmk_keymap_highest_layer_active() == 0 &&
           zmk_endpoint_get_selected().transport == ZMK_TRANSPORT_USB;
}

bool replay_physical(unsigned p, bool down) {
    if (p == LT3 && trigger && !down) {
        trigger = false;
        return true;
    }
    if (state < ARMED || state > DONE || !down) return false;
    if (p == LT3) {
        trigger = true;
        if (state == ARMED && neutral()) state = READY;
        else stop();
        return true;
    }
    stop();
    return false;
}

static void tick(struct k_work *work) {
    if (state != RUNNING) return;
    if (k_uptime_get() - last_contact > 750 ||
        zmk_endpoint_get_selected().transport != ZMK_TRANSPORT_USB) {
        stop();
        return;
    }
    struct item *e = &items[cursor];
    int64_t elapsed = k_uptime_ticks() - origin;
    int64_t left = k_ms_to_ticks_ceil64(e->ms) - elapsed;
    // A delayed press must not shorten a requested hold.
    if (e->kind == 0) {
        int64_t duration = k_ms_to_ticks_ceil64(e->ms - down_ms[e->a]);
        int64_t remaining = pressed_ticks[e->a] + duration - (origin + elapsed);
        if (remaining > left) left = remaining;
    }
    if (left > 0) {
        k_work_reschedule(&timer, K_TICKS(left));
        return;
    }
    e->actual_us = k_ticks_to_us_floor32(elapsed);
    kyria_begin_input(k_cycle_get_32(), &e->usb_us);
    if (e->kind <= 1) {
        if (e->kind) down_ms[e->a] = e->ms;
        edge(e->a, e->kind, false, origin + elapsed);
    } else if (e->kind == 4) {
        // ZMK's rotate accumulator accepts signed detents in val2.
        struct zmk_sensor_event ev = {.sensor_index=e->a, .channel_data_size=1,
                                       .timestamp=k_uptime_get()};
        ev.channel_data[0].value.val2 = e->b;
        raise_zmk_sensor_event(ev);
    } else {
        struct kyria_input in = {.kind=KY_FRAME, .at=k_uptime_get(),
                                  .source=ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL};
        if (e->kind == 2) {
            in.frame.x=e->a;
            in.frame.y=e->b;
        } else {
            in.frame.wheel=e->a;
            in.frame.pan=e->b;
        }
        uint32_t start = k_cycle_get_32();
        kyria_output_frame(kyria_dispatch(in).motion, em06_scroll_epoch());
        kyria_sample(KY_OUTPUT, start);
    }
    kyria_end_input();
    if (++cursor == count) state = DONE;
    else k_work_reschedule(&timer, K_NO_WAIT);
}

static bool allowed(int p) {
    return p==LT1 || p==LT2 || p==LT4 || p==LT5 || p==RT4 || p==RT5 ||
           (p>=LM1 && p<=LM5) || (p>=RM5 && p<=RM1) ||
           p==LL2 || p==LL4 || p==RL4 || p==LU1 ||
           (p>=M0 && p<=M7);
}

static bool append(char *s) {
    long v[4];
    for (int i=0; i<4; i++) {
        char *end;
        v[i]=strtol(s,&end,10);
        if (s==end || v[i]<-32767 || v[i]>32767) return false;
        s=end;
    }
    int ms=v[0], op=v[1], a=v[2], b=v[3];
    if (*s || count>=ARRAY_SIZE(items) || ms<0 || ms>15000 ||
        (count && ms<items[count-1].ms) || op<0 || op>4) return false;
    if (op<=1) {
        if (!allowed(a) || planned[a]==op || b) return false;
        planned[a]=op;
    }
    if (op==4 && ((a!=0 && a!=1) || abs(b)!=1)) return false;
    if (op==3 && (abs(a)>127 || abs(b)>127)) return false;
    items[count++]=(struct item){op,a,b,ms,0,UINT32_MAX};
    return true;
}

static void reply(const char *s) {
    while (*s) uart_poll_out(port,*s++);
    uart_poll_out(port,'\n');
}

static void command(char *line) {
    char buf[96];
#ifdef CONFIG_KYRIA_REPLAY
    // Read-only monitoring must never arm replay or extend its heartbeat.
    if (!strcmp(line,"WAKE")) {
        static char snapshot[768];
        if (state != IDLE) return reply("BUSY");
        int n = kyria_wake_snapshot(snapshot, sizeof(snapshot));
        return reply(n > 0 && (size_t)n < sizeof(snapshot) ? snapshot : "ERR");
    }
#endif
    last_contact=k_uptime_get();
    if (!strcmp(line,"HELLO")) return reply("KYRIA2");
    if (!strcmp(line,"STOP")) {
        stop();
        state=IDLE;
    } else if (!strcmp(line,"ARM") && state==IDLE && neutral()) {
        state=ARMED;
    } else if (!strcmp(line,"?")) {
        snprintk(buf,sizeof(buf),"%u %u",state,cursor);
        return reply(buf);
    } else if (!strcmp(line,"CLEAR") && (state==READY || state==DONE)) {
        if (state == DONE) {
            kyria_dispatch((struct kyria_input){.kind=KY_CLEAR_LOCK});
            kyria_replay_base();
        }
        state=READY;
        count=cursor=0;
        memset(planned,0,sizeof(planned));
    } else if (line[0]=='+' && state==READY && append(line+1)) {
        // Acknowledge each accepted event.
    } else if (!strcmp(line,"RUN") && state==READY && count && neutral()) {
        for (unsigned p=0;p<ARRAY_SIZE(planned);p++)
            if (planned[p]) return reply("UNBALANCED");
        state=RUNNING;
        origin=k_uptime_ticks();
        k_work_reschedule(&timer,K_NO_WAIT);
    } else if (line[0]=='@' && (state==DONE || state==ABORTED)) {
        unsigned i=strtoul(line+1,NULL,10);
        if (i>=cursor) return reply("RANGE");
        snprintk(buf,sizeof(buf),"%u %u",items[i].actual_us,items[i].usb_us);
        return reply(buf);
    } else if (!strcmp(line,"STATS") && state==DONE) {
        static char stats[512];
        kyria_metrics(stats,sizeof(stats));
        return reply(stats);
    } else return reply("ERR");
    reply("OK");
}

static void poll_serial(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(poller,poll_serial);
static void poll_serial(struct k_work *work) {
    static char line[64];
    static unsigned used;
    unsigned char c;
    if (!device_is_ready(port)) return;
    uint32_t dtr=0;
    uart_line_ctrl_get(port, UART_LINE_CTRL_DTR, &dtr);
    if (!dtr || (state>=ARMED && state<=DONE && k_uptime_get()-last_contact>750)) {
        if (state>=ARMED && state<=DONE) stop();
        used=0;
    }
    for (int i=0; i<64 && !uart_poll_in(port,&c); i++) {
        if (!dtr) continue;
        if (c=='\n') {
            if (used<sizeof(line)) {
                line[used]=0;
                command(line);
            } else reply("ERR");
            used=0;
        } else if (used<sizeof(line)) line[used++]=c;
    }
    k_work_reschedule(&poller,K_MSEC(dtr ? 2 : 100));
}
static int start_replay(void) {
    k_work_schedule(&poller,K_SECONDS(1));
    return 0;
}
SYS_INIT(start_replay, APPLICATION, 99);
