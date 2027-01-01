// Native build of the same designated initializers the resolver uses.
// Stringify ZMK arguments before expanding dt-bindings key macros.
#include <stdio.h>
#include "../config/layout.generated.h"
enum {EL = KYRIA_POSITION_COUNT, ER, BALL, WHEEL, PAN, INPUT_COUNT};
typedef const char *keymap_t[INPUT_COUNT];
#define zmk(x) #x
#define key(x) "&kp " #x
#define none() "&none"
#define toggle_map(overlay) "&none"
#define hold_lock(overlay) "&none"
#define mouse(x) "&mkp " #x
#define sk(x) "&sk " #x
#define mode(x) "&mode " #x
#define mode_toggle(x) "&mode_toggle " #x
#define hml(m,x) "&hml " #m " " #x
#define hmr(m,x) "&hmr " #m " " #x
#define phtl(m,x) "&phtl " #m " " #x
#define phtr(m,x) "&phtr " #m " " #x
#define action(fn) "&none"
#define tap_or_hold(tap, overlay) tap
#define encoder_hold(tap, overlay) "&enc " encoder_##overlay " " #tap
#define encoder_apps "ENC_MODE_LEFT_TAB"
#define encoder_tabs "ENC_MODE_LEFT_CTRL_TAB"
#define encoder_vertical "ENC_MODE_RIGHT_NAV_VERTICAL"
#define encoder_pages "ENC_MODE_RIGHT_NAV_PAGE"
#define encoder_fast "ENC_MODE_RIGHT_FAST_SCROLL"
#define encoder_horizontal "ENC_MODE_RIGHT_HORIZONTAL_SCROLL"
#include "../config/keymap.c"

int main(void) {
    for (unsigned i=0; i<sizeof(maps)/sizeof(*maps); i++) {
        for (unsigned p=0; p<KYRIA_POSITION_COUNT; p++) {
            const char *binding = (*maps[i])[p];
            puts(binding ? binding : i ? "&trans" : "&none");
        }
    }
#define combo(name,a,b,time,fn) puts("        " #name " {\n            key-positions = <" #a " " #b ">;\n            timeout-ms = <" #time ">;\n            bindings = <" #fn ">;\n        };");
#include "../config/combos.c"
}
