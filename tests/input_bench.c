// Host CPU only. Compare the retained baseline gesture function with routing
// it through the physical resolver. Keep decode, workqueues and HID out of both.
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../src/kyria_input.h"
#include "../config/input_routes.h"

enum { BATCH = 1024, N = 2000 };
static struct kyria_input frames[BATCH];
static uint64_t elapsed[2][N];
static uint64_t ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}
static int cmp(const void *a,const void *b) {
    uint64_t x=*(const uint64_t *)a,y=*(const uint64_t *)b;
    return (x>y)-(x<y);
}
static unsigned digest(struct kyria_motion_result r) {
    return r.x*17+r.y*3+r.pan*5+r.wheel*7+r.zoom_steps*11;
}
static __attribute__((noinline)) unsigned run(int routed, int mixed, int batch) {
    struct resolver state={0};
    struct kyria_motion gesture={0};
    unsigned sum=0;
    uint64_t t=ns();
    for (int i=0;i<BATCH;i++) {
        struct kyria_input e=frames[i];
        bool zoom=mixed && i%64<16;
        if (routed) {
            if (zoom!=state.held[M5])
                resolve_input(&state,&layout_routes,(struct kyria_input){
                    .kind=KY_EDGE,.at=e.at,.edge={M5,zoom,false}});
            sum+=digest(resolve_input(&state,&layout_routes,e).motion);
        } else {
            sum+=digest(kyria_motion_update(&gesture,zoom,e.frame.x,e.frame.y,
                                         2*e.frame.wheel,2*e.frame.pan,e.at));
        }
    }
    elapsed[routed][batch]=ns()-t;
    return sum;
}
int main(void) {
    for (int i=0;i<BATCH;i++)
        frames[i]=(struct kyria_input){.kind=KY_FRAME,.at=12*i,.source=255,
                    .frame={i%13-6,i%37-18,i%3-1,i%5-2}};
    for (int mixed=0;mixed<2;mixed++) {
        for (int b=0;b<N;b++) {
            unsigned a=run(b%2,mixed,b);
            unsigned c=run(1-b%2,mixed,b);
            assert(a==c);
        }
        for (int j=0;j<2;j++) {
            uint64_t *v=elapsed[j];
            qsort(v,N,sizeof(*v),cmp);
            printf("%s %s ns/frame (batch mean) p50 %.2f p95 %.2f p99 %.2f max %.2f\n",
                mixed?"zoom mix":"move",j?"routed":"baseline",v[N/2-1]/(double)BATCH,
                v[N*95/100-1]/(double)BATCH,v[N*99/100-1]/(double)BATCH,v[N-1]/(double)BATCH);
        }
    }
}
