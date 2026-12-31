#include <assert.h>
#include "../config/input_routes.h"
static struct resolver state;
static struct decision turn(bool right) {
    return resolve_input(&state,&layout_routes,(struct kyria_input){.kind=KY_TURN,.turn={right,1}});
}
int main(void) {
    for (unsigned m=1; m<=ENC_MODE_RIGHT_HORIZONTAL_SCROLL; m++) {
        bool right=m>=ENC_MODE_RIGHT_NAV_VERTICAL;
        for (int t=249; t<=251; t++) {
            assert(map_arm(&state,LT5,studio_holds[m],0,true));
            assert(turn(!right).mode==(right ? KY_WORKSPACE : KY_SCROLL));
            assert(map_finish(&state,LT5,t,250)==(t<250 ? TAP : SILENT));
        }
        for (int t=1; t<=501; t+=500) {
            assert(map_arm(&state,LT5,studio_holds[m],0,true));
            struct decision d=turn(right);
            assert(d.mode==m && d.start_alt==(m==ENC_MODE_LEFT_TAB));
            assert(!turn(right).start_alt);
            assert(map_finish(&state,LT5,t,250)==(m==ENC_MODE_LEFT_TAB ? RELEASE_ALT : SILENT));
        }
    }
    assert(map_arm(&state,LT5,&apps,0,true) && map_arm(&state,RT4,&pages,0,true));
    assert(turn(false).start_alt && turn(true).mode==ENC_MODE_RIGHT_NAV_PAGE);
    assert(map_finish(&state,LT5,100,250)==RELEASE_ALT);
    assert(turn(true).mode==ENC_MODE_RIGHT_NAV_PAGE);
    assert(map_arm(&state,RT5,&horizontal,0,true));
    assert(turn(true).mode==ENC_MODE_RIGHT_NAV_PAGE);
    assert(map_finish(&state,RT5,100,250)==TAP);
}
