#include <assert.h>
#include <stdio.h>
#include "../src/kyria_modes.h"
#include "../config/input_routes.h"

enum { BASE, MNUM, NUM, FUNC, NAV, SYM };

static void tap(struct kyria_modes *s, unsigned layer, int64_t when) {
    modes_select(s, layer);
    modes_release(s, layer, when, 1000);
}

static void expect_home(const struct kyria_modes *s, unsigned home) {
    assert(modes_effective(s) == home && s->persistent == home);
    assert(!s->temporary && !s->held && !s->used && !s->expires);
}

int main(void) {
    for (unsigned home = BASE; home <= SYM; home++) {
        for (unsigned a = NUM; a <= SYM; a++) {
            for (unsigned b = NUM; b <= SYM; b++) {
                struct kyria_modes s = {.persistent = home};
                tap(&s, a, 100);
                tap(&s, b, 200);
                modes_expire(&s, 1100); // stale first timeout
                assert(modes_effective(&s) == b && s.expires == 1200);
                modes_action(&s);
                expect_home(&s, home);

                tap(&s, a, 3000);
                tap(&s, b, 3100);
                modes_expire(&s, 4099);
                assert(modes_effective(&s) == b);
                modes_expire(&s, 4100);
                expect_home(&s, home);

                modes_select(&s, a);
                modes_select(&s, b);
                if (a != b) modes_release(&s, a, 4500, 1000);
                modes_action(&s);
                modes_expire(&s, 9000);
                modes_action(&s);
                assert(s.held && modes_effective(&s) == b);
                modes_release(&s, b, 9100, 1000);
                expect_home(&s, home);

                tap(&s, a, 9200);
                modes_select(&s, b);
                modes_toggle(&s, b);
                modes_release(&s, b, 9300, 1000);
                modes_expire(&s, 10200);
                expect_home(&s, b == home ? BASE : b);

                modes_select(&s, a);
                modes_toggle(&s, BASE);
                modes_release(&s, a, 11000, 1000);
                expect_home(&s, BASE);
            }
        }
    }

    struct kyria_modes s = {0};
    modes_toggle(&s, MNUM);
    tap(&s, NAV, 0);
    struct resolver enc={0};
    assert(map_arm(&enc,RT5,&vertical,0,true));
    struct kyria_input turn={.kind=KY_TURN,.layer=NAV,.turn={true,1}};
    assert(resolve_input(&enc,&layout_routes,turn).mode==ENC_MODE_RIGHT_NAV_VERTICAL);
    modes_action(&s);
    expect_home(&s, MNUM);
    turn.layer=MNUM;
    assert(resolve_input(&enc,&layout_routes,turn).mode==ENC_MODE_RIGHT_NAV_VERTICAL);
    assert(map_finish(&enc,RT5,50,250)==SILENT);
    assert(resolve_input(&enc,&layout_routes,turn).mode==0);
    tap(&s, SYM, 100);
    modes_toggle(&s, MNUM);
    expect_home(&s, BASE);
    puts("All 96 persistent/first/last combinations and MNUM encoder return passed");
}
