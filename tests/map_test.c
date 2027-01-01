// Link the actual dispatcher against recording sinks rather than a mock resolver.
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#define IS_ENABLED(x) 0
#define LALT 226
#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))
#define k_cycle_get_32() 0
#define zmk_keymap_highest_layer_active() layer
#define zmk_keymap_layer_index_to_id(l) (l)
static unsigned layer, presses, releases;
struct zmk_position_state_changed { unsigned position, source; bool state; int64_t timestamp; };
static void raise_zmk_position_state_changed(struct zmk_position_state_changed e) {
    if (e.state) presses++; else releases++;
}
static uint32_t keys[10];
static unsigned n;
static void raise_zmk_keycode_state_changed_from_encoded(uint32_t k,bool down,int64_t t) {
    assert(t>=0 && n<ARRAY_SIZE(keys));
    keys[n++]=k*2+down;
}
static bool zoom_active;
void kyria_zoom_end(void) { zoom_active=false; }
#include "../src/kyria_input.c"
void kyria_sample(enum metric m, uint32_t t) { (void)m; (void)t; }

static void edge(unsigned p, bool down, int64_t at, bool cancel) {
    kyria_dispatch((struct kyria_input){.kind=KY_EDGE,.edge={p,down,cancel},.at=at});
}
static void custom(struct context *c) {
    if (c->event.edge.down) hold_key(c,12);
    else tap_key(c,13);
}
static void fine(struct context *c) {
    assert(held(c,RL1) && held_for(c,RL1)==10);
    consume_tap(c);
    c->out->motion.x=kyria_scale_half(c->event.frame.x,&c->owner->x);
}
int main(void) {
    struct kyria_input frame={.kind=KY_FRAME,.frame={7,-96,1,-1},.at=10};
    for (layer=0; layer<6; layer++) {
        struct kyria_motion_result m=kyria_dispatch(frame).motion;
        assert(m.x==7 && m.y==-96 && m.wheel==2 && m.pan==-2);
        edge(M5,true,0,false);
        m=kyria_dispatch(frame).motion;
        assert(!m.x && !m.y && !m.wheel && !m.pan && m.zoom_steps==1);
        edge(M5,false,50,false);
        edge(M5,true,100,false);
        edge(M5,false,379,false);
        edge(M5,true,400,false);
        edge(M5,false,680,false);
        edge(M5,true,700,false);
        edge(M5,false,710,true);
        assert(presses==layer+1 && releases==presses && kyria_neutral());
    }
    for (layer=0; layer<6; layer++) {
        struct kyria_input roll={.kind=KY_FRAME,.frame={3,-3,0,0}};
        edge(M0,true,1000,false);
        struct kyria_motion_result m=kyria_dispatch(roll).motion;
        assert(!m.x && !m.y);
        edge(M0,false,1050,false);
        roll.frame.x=5;
        roll.frame.y=-5;
        m=kyria_dispatch(roll).motion;
        assert(m.x==1 && m.y==-1);
        assert(kyria_state.locked.map && !kyria_state.pending_tap);
        edge(M0,true,1060,false);
        assert(kyria_dispatch(roll).motion.x==5);
        edge(M0,false,1070,false);
        edge(M3,true,1100,false);
        roll.frame.x=-48;
        roll.frame.y=-24;
        m=kyria_dispatch(roll).motion;
        assert(!m.x && !m.y && m.pan==-2 && m.wheel==1);
        edge(M3,false,1200,false);
        assert(kyria_dispatch(roll).motion.x==-48);
        for (int p=M0; p<=M3; p+=3) {
            edge(p,true,1300,false);
            edge(p,false,1330,false);
            edge(p,true,1631,false); // M3 misses the lock window, M0 toggles off
            edge(p,false,1660,false);
            assert(!kyria_state.locked.map);
            edge(p,true,1960,false);
            edge(p,false,1990,false);
            assert(kyria_state.locked.map && !kyria_neutral());
            m=kyria_dispatch(roll).motion;
            if (p==M0) assert(m.x==-6 && m.y==-3);
            else assert(m.wheel==1 && m.pan==-2 && !m.x && !m.y);
            edge(M5,true,2000,false);
            assert(kyria_dispatch(frame).motion.zoom_steps==1);
            zoom_active=true;
            edge(M5,false,2050,false);
            assert(!zoom_active);
            assert(kyria_state.locked.map);
            edge(p,true,2200,false);
            edge(p,false,2220,false);
            assert(kyria_neutral() && kyria_dispatch(roll).motion.x==-48);
        }
    }
    assert(presses==6 && releases==6);
    layer=0;
    edge(M0,true,0,false); edge(M0,false,20,false);
    assert(kyria_state.locked.map);
    edge(M3,true,90,false);
    assert(!kyria_state.locked.map);
    edge(M3,false,100,true);
    assert(!kyria_state.pending_tap && kyria_neutral());
    assert(kyria_arm(ENC_MODE_LEFT_TAB,LT5,0));
    struct kyria_input turn={.kind=KY_TURN,.turn={false,1}};
    zoom_active=true;
    assert(kyria_dispatch(turn).start_alt);
    assert(!zoom_active);
    assert(!kyria_dispatch(turn).start_alt);
    assert(kyria_finish(LT5,300,250)==RELEASE_ALT && kyria_neutral());

    // One override covers a key and an axis, and survives a layer change.
    static const struct overlay demo={.map={[BALL]={.handle=fine},[M4]={.handle=custom}}};
    edge(RL1,true,0,false);
    assert(map_arm(&kyria_state,RL1,&demo,0,true));
    assert(kyria_dispatch(frame).motion.x==3);
    assert(kyria_dispatch(frame).motion.x==4);
    edge(M4,true,10,false);
    assert(keys[0]==25);
    layer=4;
    assert(kyria_finish(RL1,20,250)==SILENT);
    edge(RL1,false,20,false);
    edge(M4,false,40,true);
    assert(n==2 && keys[1]==24 && kyria_neutral());
    assert(map_arm(&kyria_state,RL1,&demo,50,true));
    edge(M4,true,60,false);
    edge(M4,false,70,false);
    assert(n==6 && keys[2]==25 && keys[3]==24 && keys[4]==27 && keys[5]==26);
    assert(kyria_finish(RL1,80,250)==SILENT);
    puts("All six maps, composite frames, held overrides, cancellation and key ownership passed");
}
