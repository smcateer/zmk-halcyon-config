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
        assert(m.x==7 && m.y==-96 && m.wheel==1 && m.pan==-1);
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
    layer=0;
    assert(kyria_arm(ENC_MODE_LEFT_TAB,LT5,0));
    struct kyria_input turn={.kind=KY_TURN,.turn={false,1}};
    assert(kyria_dispatch(turn).start_alt);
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
