#include <assert.h>
#include "../src/kyria_encoder_state.h"

int main(void) {
    struct encoder_state s = {0};
    bool alt;
    for (unsigned m = 1; m <= ENC_MODE_RIGHT_HORIZONTAL_SCROLL; m++) {
        bool right = m >= ENC_MODE_RIGHT_NAV_VERTICAL;
        for (int t = 249; t <= 251; t++) {
            s.keys[m] = (struct encoder_key){.down = true};
            assert(!encoder_turn(&s, !right, &alt) && !alt);
            assert(encoder_release(&s, m, t, 250) == (t < 250 ? TAP : SILENT));
        }
        for (int t = 1; t <= 501; t += 500) {
            s.keys[m] = (struct encoder_key){.down = true};
            assert(encoder_turn(&s, right, &alt) == m);
            assert(alt == (m == ENC_MODE_LEFT_TAB));
            assert(encoder_turn(&s, right, &alt) == m && !alt);
            assert(encoder_release(&s, m, t, 250) == (m == ENC_MODE_LEFT_TAB ? RELEASE_ALT : SILENT));
            assert(!encoder_turn(&s, right, &alt));
        }
    }
    s.keys[ENC_MODE_LEFT_TAB].down = s.keys[ENC_MODE_RIGHT_NAV_PAGE].down = true;
    assert(encoder_turn(&s, false, &alt) == ENC_MODE_LEFT_TAB && alt);
    assert(encoder_turn(&s, true, &alt) == ENC_MODE_RIGHT_NAV_PAGE && !alt);
    assert(encoder_release(&s, ENC_MODE_LEFT_TAB, 100, 250) == RELEASE_ALT);
    assert(encoder_turn(&s, true, &alt) == ENC_MODE_RIGHT_NAV_PAGE);
}
