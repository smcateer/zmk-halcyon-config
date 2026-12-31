// Run against the pinned fork's behavior_queue.c with a deliberately tiny FIFO.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define CONFIG_ZMK_SPLIT 1
#define IS_ENABLED(x) (x)
#define LOG_MODULE_DECLARE(...)
#define LOG_DBG(...)
#define K_NO_WAIT 0
#define K_MSEC(x) (x)
#define K_MSGQ_DEFINE(name,...) int name
#define K_WORK_DELAYABLE_DEFINE(name,cb) struct delay name
struct k_work {int unused;};
struct delay {struct k_work work; int pending;};
struct zmk_behavior_binding { int param1; };
struct zmk_behavior_binding_event { int position,timestamp,source; };
static int k_msgq_put(int *,const void *,int);
static int k_msgq_get(int *,void *,int);
static int k_uptime_get(void) { return 0; }
static void k_work_schedule(struct delay *d, int wait) { d->pending=wait; }
static int k_work_delayable_is_pending(struct delay *d) { return d->pending; }
static int active, transitions;
static void zmk_behavior_invoke_binding(struct zmk_behavior_binding *b,
                                       struct zmk_behavior_binding_event e, bool down) {
    assert(e.source==1 && e.position==51);
    assert(down ? !active : active==b->param1);
    active=down ? b->param1 : 0;
    transitions++;
}
#include "behavior_queue.c"

static struct q_item saved;
static int k_msgq_put(int *q,const void *item,int wait) {
    assert(!wait);
    if (*q) return -1;
    saved=*(const struct q_item *)item;
    *q=1;
    return 0;
}
static int k_msgq_get(int *q,void *item,int wait) {
    assert(!wait);
    if (!*q) return -1;
    *(struct q_item *)item=saved;
    *q=0;
    return 0;
}
int main(void) {
    struct zmk_behavior_binding_event e={.position=51,.source=1};
    for (int i=1;i<=3;i++) {
        int rc=zmk_behavior_queue_tap(&e,(struct zmk_behavior_binding){i},40);
        assert(rc==(i==3 ? -1 : 0));
    }
    for (int i=1;i<=2;i++) {
        assert(active==i && queue_work.pending==40);
        queue_work.pending=0;
        behavior_queue_process_next(&queue_work.work);
    }
    assert(!active && transitions==4);
    puts("Paired detents with a one-slot behaviour queue passed");
}
