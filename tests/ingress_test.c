// Real EM06 producer, epoch fence, one-report worker and resolver.
// Keep the queue small enough to force failure without sleeps or threads.
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
struct bt_conn;
#define ZMK_KEYMAP_LEN 68
#define ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL 255
#define BUILD_ASSERT(x,msg) _Static_assert(x,msg)
#define K_NO_WAIT 0
typedef int atomic_val_t;
typedef int atomic_t;
#define atomic_get(a) (*(a))
#define atomic_set(a,b) (*(a)=(b))
#define atomic_inc(a) ((*(a))++)
static bool atomic_cas(int *p,int old,int next) {
    if (*p!=old) return false;
    *p=next;
    return true;
}
struct k_work {bool pending;};
#define K_WORK_DEFINE(name,cb) struct k_work name
static void k_work_submit(struct k_work *w) { w->pending=true; }
#define K_MSGQ_DEFINE(name,size,count,align) struct raw_rep items[2]; int name
#define k_msgq_purge(q) (*(q)=0)
#define k_msgq_num_used_get(q) (*(q))
#define k_msgq_get(q,r,t) ((*(q)) ? (*(r)=items[0],items[0]=items[1],--*(q),0) : -1)
#define k_msgq_put(q,r,t) ((*(q))==2 ? -1 : (items[(*(q))++]=*(r),0))
#define k_uptime_ticks() 500
#define k_ticks_to_ms_floor64(t) (t)
#define k_cycle_get_32() 100
#include "../src/em06_input.c"
#include "../config/input_routes.h"

struct resolver kyria_state;
static int rejected, resets, frames, clicks, zoom;
void kyria_backlog(unsigned n,int rc) { assert(n<=2); rejected+=rc!=0; }
void kyria_sample(enum metric m,uint32_t t) { assert(t==100 && (m==KY_WAIT || m==KY_OUTPUT)); }
struct decision kyria_dispatch(struct kyria_input e) {
    struct decision d=resolve_input(&kyria_state,&layout_routes,e);
    clicks+=d.edge==KY_TAP;
    return d;
}
void kyria_output_frame(struct kyria_motion_result m,uint32_t epoch) {
    assert(epoch==em06_scroll_epoch());
    frames++;
    zoom+=m.zoom_steps;
}
void kyria_output_reset(void) { resets++; }
static void step(void) {
    assert(rep_work.pending);
    rep_work.pending=false;
    rep_work_cb(&rep_work);
}
int main(void) {
    uint8_t move[]={5,0,0,160,255,0,0}, up[7]={0}, side[7]={0x81};
    assert(!em06_input_submit(move,7,0,0));
    assert(!em06_input_submit(side,7,1,0));
    step();
    assert(zoom==1 && frames==1 && kyria_state.held[M6] && !kyria_state.held[M7]);
    step();
    assert(kyria_state.held[M7]);
    assert(!em06_input_submit(move,7,2,0));
    assert(!em06_input_submit(move,7,3,0));
    assert(em06_input_submit(up,7,4,0)==-ENOMEM && rejected==1);
    em06_input_reset(); // host failure path
    assert(!em06_input_submit(move,7,5,0)); // late old connection
    assert(!em06_input_submit(up,7,6,1));
    step();
    step();
    assert(resets==1 && !rep_work.pending && frames==1 && !clicks);
    for (int p=M0;p<=M7;p++) assert(!kyria_state.held[p]);
    move[0]=4;
    move[3]=move[4]=0;
    assert(!em06_input_submit(move,7,10,1));
    step();
    em06_input_reset();
    step();
    assert(!clicks && resets==2);
    assert(!em06_input_submit(move,7,20,2));
    assert(!em06_input_submit(up,7,21,2));
    step();
    step();
    assert(clicks==1);
    // A lock has no held edge left to cancel when the link drops.
    uint8_t precise_down[7]={0x20};
    for (int i=0;i<2;i++) {
        assert(!em06_input_submit(precise_down,7,100+i*100,2));
        assert(!em06_input_submit(up,7,130+i*100,2));
        step();
        step();
    }
    assert(kyria_state.locked.map && kyria_state.locked.position==M0);
    em06_input_reset();
    step();
    assert(!kyria_state.locked.map && !kyria_state.pending_tap);
    puts("EM06 one-report scheduling, overflow, reset, stale reports and reconnect passed");
}

void kyria_begin_input(uint32_t t,uint32_t *p) { (void)t; (void)p; }
void kyria_end_input(void) {}
