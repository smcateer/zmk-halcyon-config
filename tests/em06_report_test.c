#include <assert.h>
#include "../src/em06_report.h"
int main(void) {
    struct em06_report r;
    assert(sizeof(em06_report_map)==166);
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
