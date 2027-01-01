#include <assert.h>
#include "../src/em06_report.h"
#include "../src/kyria_motion.h"
#include "../include/zmk/kyria_scroll.h"
int main(void) {
    struct em06_report r;
    const uint8_t empty[] = {0}, half[] = {50}, full[] = {100}, invalid[] = {101};
    assert(em06_decode_battery(empty, 1) == 0);
    assert(em06_decode_battery(half, 1) == 50);
    assert(em06_decode_battery(full, 1) == 100);
    assert(em06_decode_battery(invalid, 1) == -1);
    assert(em06_decode_battery(half, 0) == -1);
    assert(em06_decode_battery(NULL, 1) == -1);
    assert(sizeof(em06_report_map)==166);
    const uint8_t pnp[]={0x02,0xa7,0x25,0x67,0xfa,0,3};
    const uint8_t wrong_pnp[]={0x02,0xa7,0x25,0x67,0xfa,0,4};
    const uint8_t hid_info[]={0x11,1,0,3};
    assert(em06_pnp_matches(pnp,7));
    assert(!em06_pnp_matches(wrong_pnp,7));
    assert(!em06_pnp_matches(pnp,6));
    assert(em06_hid_info_matches(hid_info,4));
    assert(em06_known_map_allowed(5,0,true,true,true,true,true));
    assert(!em06_known_map_allowed(5,1,true,true,true,true,true));
    assert(!em06_known_map_allowed(0,0,true,true,true,true,true));
    assert(!em06_known_map_allowed(5,0,false,true,true,true,true));
    assert(!em06_known_map_allowed(5,0,true,false,true,true,true));
    assert(!em06_known_map_allowed(5,0,true,true,false,true,true));
    assert(!em06_known_map_allowed(5,0,true,true,true,false,true));
    assert(!em06_known_map_allowed(5,0,true,true,true,true,false));
    const uint8_t mouse[]={0xf1,0xfd,0xff,0x04,0x00,0xff,0x01};
    assert(em06_decode(mouse,sizeof(mouse),&r));
    assert(r.kind==EM06_MOUSE && r.buttons==0xf1 && r.x==-3 && r.y==4 && r.wheel==-1 && r.pan==1);
    const uint8_t ctrl[]={1,0,0,0,0,0,0,0};
    assert(em06_decode(ctrl,sizeof(ctrl),&r) && r.kind==EM06_KEYBOARD && r.modifiers==1);
    const uint8_t clear[8]={0};
    assert(em06_decode(clear,sizeof(clear),&r) && r.modifiers==0);
    const uint8_t consumer[]={0x83,1};
    assert(em06_decode(consumer,sizeof(consumer),&r) && r.kind==EM06_CONSUMER);
    assert(!em06_decode(consumer,1,&r));
    struct kyria_motion m = {0};
    struct kyria_motion_result a;
    a = kyria_motion_update(&m, false, 7, -5, 1, -1, 0);
    assert(a.x == 7 && a.y == -5 && a.wheel == 1 && a.pan == -1 && a.zoom_steps == 0);
    struct kyria_scroll_axis v = {0}, h = {0};
    // Four separate M3 steps per detent, including on direction reversal.
    struct kyria_scroll_axis drag={0};
    for (int i=0;i<4;i++) {
        assert(kyria_scroll_scale(&drag, 1, 4, 16, 1, 0)==4);
        assert(kyria_scroll_scale(&drag, -1, 4, 16, 1, 0)==-4);
    }
    assert(kyria_scroll_scale(&drag, 2, 4, 16, 1, 0)==8);
    for (int i=1;i<=4;i++) assert(kyria_scroll_scale(&drag, 1, 4, 1, 1, 0)==(i==4));
    // A full-resolution host gets half a detent per input count, on both axes.
    assert(kyria_scroll_scale(&v, 1, 2, 16, 1, 0) == 8);
    assert(kyria_scroll_scale(&h, -1, 2, 16, 1, 0) == -8);
    assert(kyria_scroll_scale(&v, -1, 2, 16, 1, 0) == -8);
    // Independent signed remainders for a legacy host, including U-turns.
    assert(kyria_scroll_scale(&v, 1, 2, 1, 1, 0) == 0);
    assert(kyria_scroll_scale(&h, -1, 2, 1, 1, 0) == 0);
    assert(kyria_scroll_scale(&v, -1, 2, 1, 1, 0) == 0);
    assert(kyria_scroll_scale(&h, -1, 2, 1, 1, 0) == -1);
    assert(kyria_scroll_scale(&v, 1, 2, 1, 1, 0) == 0);
    assert(kyria_scroll_scale(&v, 1, 2, 1, 1, 0) == 1);
    // Odd multipliers, endpoint changes, epoch changes, encoder full ticks.
    assert(kyria_scroll_scale(&v, 1, 2, 3, 1, 0) == 1);
    assert(kyria_scroll_scale(&v, 1, 2, 3, 1, 0) == 2);
    assert(kyria_scroll_scale(&v, 1, 2, 1, 1, 0) == 0);
    assert(kyria_scroll_scale(&v, 1, 2, 1, 2, 0) == 0);
    assert(kyria_scroll_scale(&v, 1, 2, 1, 2, 1) == 0);
    assert(kyria_scroll_scale(&v, 1, 1, 16, 2, 1) == 16);
    assert(kyria_scroll_scale(&v, -2, 1, 16, 2, 1) == -32);
    assert(kyria_scroll_scale(&v, INT32_MAX, 1, 16, 2, 1) == INT16_MAX);
    int legacy_remainder = 0;
    assert(kyria_scale_half(1, &legacy_remainder) == 0);
    assert(kyria_scale_half(-1, &legacy_remainder) == 0);
    assert(kyria_scale_half(-1, &legacy_remainder) == 0);
    assert(kyria_scale_half(-1, &legacy_remainder) == -1);
    a = kyria_motion_update(&m, true, 0, 0, 0, 0, 40);
    assert(!a.middle_tap && !a.zoom_steps);
    a = kyria_motion_update(&m, false, 0, 0, 0, 0, 100);
    assert(a.middle_tap && !a.zoom_steps);
    a = kyria_motion_update(&m, true, 0, -48, 0, 0, 200);
    assert(a.zoom_steps == 0 && a.y == 0 && a.wheel == 0);
    a = kyria_motion_update(&m, true, 0, -48, 0, 0, 210);
    assert(a.zoom_steps == 1 && a.y == 0 && a.wheel == 0);
    a = kyria_motion_update(&m, true, 10, 192, 0, 0, 220);
    assert(a.zoom_steps == -2 && a.x == 0 && a.wheel == 0);
    a = kyria_motion_update(&m, true, 0, -48, 0, 0, 221);
    assert(!a.zoom_steps);
    a = kyria_motion_update(&m, true, 0, 48, 0, 0, 222);
    assert(!a.zoom_steps && m.zoom_y == 0);
    a = kyria_motion_update(&m, true, 0, 0, 0, 0, 223);
    assert(!a.zoom_steps);
    a = kyria_motion_update(&m, false, 0, 0, 1, 0, 230);
    assert(!a.middle_tap && !a.zoom_steps && a.wheel == 1);
    a = kyria_motion_update(&m, true, 0, 0, 0, 0, 300);
    a = kyria_motion_update(&m, false, 0, 0, 0, 0, 600);
    assert(!a.middle_tap);
    a = kyria_motion_update(&m, true, 0, -96, 0, 0, 700);
    assert(a.zoom_steps == 1);
    kyria_motion_reset(&m);
    a = kyria_motion_update(&m, false, 0, 0, 0, 0, 701);
    assert(!a.middle_tap && !a.zoom_steps);
    a = kyria_motion_update(&m, true, 20, 0, 0, 0, 800);
    assert(!a.zoom_steps && a.x == 0);
    a = kyria_motion_update(&m, false, 0, 0, 0, 0, 810);
    assert(!a.middle_tap);
    a = kyria_motion_update(&m, true, 0, -32767, 0, 0, 900);
    assert(a.zoom_steps == KYRIA_ZOOM_MAX_STEPS_PER_REPORT);
    kyria_motion_reset(&m);
    return 0;
}
