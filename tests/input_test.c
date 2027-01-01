#include <assert.h>
#include <stdio.h>
#include "../src/em06_adapter.h"
#include "../src/kyria_chord.h"
#include "../config/input_routes.h"

static struct resolver state;
static struct em06_buttons buttons;
static struct routes rules;
static int taps, zoom, travel, log_pos[16], used;
static bool down[KYRIA_POSITION_COUNT];

static void record(struct kyria_input e) {
    assert(e.source == 255);
    struct decision d = resolve_input(&state, &rules, e);
    if (e.kind == KY_FRAME) {
        zoom += d.motion.zoom_steps;
        travel += d.motion.x;
    } else if (d.edge == KY_TAP) {
        assert(!e.edge.down && !e.edge.cancel);
        taps++;
    } else if (d.edge == KY_FORWARD) {
        unsigned p = e.edge.position;
        assert(down[p] != e.edge.down);
        down[p] = e.edge.down;
        if (used < 16) log_pos[used++] = p;
    }
}

static void mouse(int64_t at, int bits, int x, int y) {
    struct em06_report r = {.kind=EM06_MOUSE, .buttons=bits, .x=x, .y=y};
    em06_adapt(&buttons, &r, 255, at, record);
}

static int owners, calls, wheels, fail;
static void control(bool acquire) { owners += acquire ? 1 : -1; assert(owners >= 0); }
static int keyboard(void) { return ++calls == fail; }
static void wheel(int n) { assert(owners && calls == 1 && n == -16); wheels++; }

static unsigned replay(unsigned seed) {
    unsigned hash = 0;
    for (int i=0; i<100000; i++) {
        seed = seed*1664525u + 1013904223u;
        if (!(seed % 131)) em06_adapt(&buttons, NULL, 255, i, record);
        else mouse(i, seed >> 24, (int)(seed % 11)-5, (int)(seed % 201)-100);
        hash = hash*31 + (unsigned)zoom + taps + travel;
    }
    em06_adapt(&buttons, NULL, 255, 100001, record);
    for (int p=0; p<KYRIA_POSITION_COUNT; p++) assert(!down[p] && !state.held[p]);
    assert(!state.count && !state.locked.map && !state.pending_tap);
    zoom = taps = travel = 0;
    return hash;
}

static void precision_ball(struct context *c) {
    c->out->motion.x=kyria_scale_half(c->event.frame.x,&c->owner->x);
}
int main(void) {
    rules = layout_routes;
    mouse(0, 0, 10, 0);
    mouse(30, 31, 20, -48);
    assert(used == 4 && log_pos[0]==M6 && log_pos[1]==M4 && log_pos[2]==M2 && log_pos[3]==M1);
    mouse(50, 31, 0, -48);
    mouse(100, 0, 30, 0);
    assert(zoom==1 && travel==40 && !taps);
    for (int ms=279; ms<=281; ms++) {
        for (int x=11; x<=13; x++) {
            int start=taps;
            mouse(200, 4, x, 0);
            mouse(200+ms, 0, 0, 0);
            assert(taps-start == (ms<280 && x<12));
        }
    }
    mouse(600, 4, 0, 0);
    em06_adapt(&buttons, NULL, 255, 601, record);
    assert(taps==1);
    struct em06_report side = {.kind=EM06_KEYBOARD, .modifiers=3};
    em06_adapt(&buttons, &side, 255, 700, record);
    assert(!down[M7]); // Keyboard modifiers no longer stand in for M7.
    mouse(700,128,0,0);
    assert(down[M7]);
    em06_adapt(&buttons, NULL, 255, 701, record);
    assert(!down[M7]);

    // Two opt-in cross-device bindings. Preserve signed residuals.
    static const struct overlay precision={.map={[BALL]={.handle=precision_ball}}};
    assert(map_arm(&state,LT5,&precision,0,true));
    assert(map_arm(&state,M4,&fast,0,true));
    struct kyria_input key = {.kind=KY_EDGE, .source=0, .edge={LT5,true,false}};
    assert(resolve_input(&state,&rules,key).edge==KY_FORWARD);
    travel = 0;
    for (int i=0; i<10000; i++) mouse(i, 2, i%2 ? -1 : 3, 0);
    assert(2*travel + state.active[0].x == 10000);
    struct kyria_input turn = {.kind=KY_TURN, .turn={true,-3}};
    assert(resolve_input(&state,&rules,turn).mode==ENC_MODE_RIGHT_FAST_SCROLL);
    turn.turn.right=false;
    assert(resolve_input(&state,&rules,turn).mode==KY_WORKSPACE);
    mouse(10001, 0, 0, 0);
    turn.turn.right=true;
    map_finish(&state,M4,10001,250);
    assert(resolve_input(&state,&rules,turn).mode==KY_SCROLL);
    map_finish(&state,LT5,10001,250);
    key.edge.down=false;
    resolve_input(&state,&rules,key);
    rules = layout_routes;
    zoom=taps=travel=0;
    unsigned digest=replay(41);
    assert(digest==replay(41));

    const struct chord_ops ops = {control,keyboard,wheel};
    for (int n=0;n<=2;n++) for (fail=0;fail<=2;fail++) {
        owners=n;
        calls=wheels=0;
        zoom_chord(&ops,-16);
        assert(calls==2 && owners==n && wheels==(fail!=1));
    }
    bool active=false;
    owners=1; calls=wheels=fail=0;
    zoom_roll(&ops,&active,-16);
    zoom_roll(&ops,&active,-16);
    assert(active && owners==2 && calls==1 && wheels==2);
    zoom_end(&ops,&active);
    zoom_end(&ops,&active);
    assert(!active && owners==1 && calls==2);
    printf("Replay %08x, thresholds, routes and modifier ownership passed\n",digest);
}
