#include <assert.h>
#include "../src/em06_report.h"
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
    const uint8_t mouse[]={0x11,0xfd,0xff,0x04,0x00,0xff,0x01};
    assert(em06_decode(mouse,sizeof(mouse),&r));
    assert(r.kind==EM06_MOUSE && r.buttons==0x11 && r.x==-3 && r.y==4 && r.wheel==-1 && r.pan==1);
    const uint8_t ctrl[]={1,0,0,0,0,0,0,0};
    assert(em06_decode(ctrl,sizeof(ctrl),&r) && r.kind==EM06_KEYBOARD && r.modifiers==1);
    const uint8_t clear[8]={0};
    assert(em06_decode(clear,sizeof(clear),&r) && r.modifiers==0);
    const uint8_t consumer[]={0x83,1};
    assert(em06_decode(consumer,sizeof(consumer),&r) && r.kind==EM06_CONSUMER);
    assert(!em06_decode(consumer,1,&r));
    return 0;
}
