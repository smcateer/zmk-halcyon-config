"""Exercise the pinned ZMK listener and release order, with the scheduler stubbed."""
import os
from pathlib import Path
import subprocess
import tempfile

source = (Path(os.environ["ZMK_APP"])/"src/behaviors/behavior_hold_tap.c").read_text()
def section(a,b):
    i = source.index(a)
    return source[i:source.index(b,i)]

code = """
#include <assert.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#define LOG_DBG(...)
#define LOG_ERR(...)
#define ZMK_EV_EVENT_BUBBLE 0
enum decision_moment { HT_TIMER_EVENT, HT_KEY_UP, HT_OTHER_KEY_UP, HT_QUICK_TAP };
enum { STATUS_UNDECIDED, STATUS_TAP, STATUS_HOLD_TIMER, STATUS_HOLD_INTERRUPT };
struct cfg { int hold_trigger_key_positions_len, hold_trigger_key_positions[1], tapping_term_ms;
             bool hold_trigger_on_release; };
struct active_hold_tap {
    struct cfg *config;
    int position, position_of_first_other_key_pressed, status, timestamp;
} key, *undecided_hold_tap;
struct zmk_position_state_changed { int position, timestamp; bool state; };
"""
code += section("static void decide_balanced(", "static void decide_tap_preferred(")
code += section("static bool is_first_other_key_pressed_trigger_key(", "static void decide_hold_tap(")
code += """
void decide_hold_tap(struct active_hold_tap *h, enum decision_moment m) {
    if (h->status != STATUS_UNDECIDED) return;
    decide_balanced(h,m);
    decide_positional_hold(h);
    undecided_hold_tap = 0;
}
int listen(struct zmk_position_state_changed *ev) {
"""
code += section("    update_hold_status_for_retro_tap(ev->position);", "    // If these events were queued, the timer event may be queued too late or not at all.\n    // We make").split(';',1)[1]
code += """
    return 0;
}
void release(struct zmk_position_state_changed event) {
    struct active_hold_tap *hold_tap = &key;
"""
code += section("    if (event.timestamp >=", "    decide_retro_tap(hold_tap);")
code += """
}
int main(void) {
    struct cfg cfg = {1, {9}, 280, true};
    for (int ms=279;ms<=281;ms++) for(int first=0;first<=1;first++) {
        key = (struct active_hold_tap){&cfg, 3, -1, 0, 100};
        undecided_hold_tap = &key;
        struct zmk_position_state_changed e = {3,100+ms,false};
        if (first && ms>=280) decide_hold_tap(&key,HT_TIMER_EVENT);
        listen(&e);
        release(e);
        assert(key.status == (ms<280 ? STATUS_TAP : STATUS_HOLD_TIMER));
    }
    for(int other=8;other<=9;other++) {
        key = (struct active_hold_tap){&cfg, 3, -1, 0, 100};
        undecided_hold_tap = &key;
        listen(&(struct zmk_position_state_changed){other,200,false});
        decide_hold_tap(&key, HT_OTHER_KEY_UP);
        assert(key.status == (other==9 ? STATUS_HOLD_INTERRUPT : STATUS_TAP));
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp)/"boundary"
    subprocess.run(["cc","-std=c11","-Wall","-Werror","-x","c","-","-o",exe], input=code,text=True,check=True)
    subprocess.run([exe],check=True)
print("ZMK self-release, positional triggers and delayed timer decisions passed")
