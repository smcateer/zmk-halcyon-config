// Personal map. See docs/programming.md. Missing entries inherit Base.
// Included by the host exporter and the dongle with different binding constructors.

static const keymap_t base = {
    [LT0] = phtl(LG(L), ESC),
    [LT1] = key(V),
    [LT2] = key(W),
    [LT3] = key(F),
    [LT4] = encoder_hold(P, tabs),
    [LT5] = encoder_hold(B, apps),

    [RT5] = encoder_hold(J, horizontal),
    [RT4] = encoder_hold(L, fast),
    [RT3] = key(U),
    [RT2] = key(Y),
    [RT1] = key(SQT),
    [RT0] = zmk(&caps_word),

    [LM0] = key(TAB),
    [LM1] = hml(LGUI, R),
    [LM2] = hml(LALT, S),
    [LM3] = hml(LCTRL, T),
    [LM4] = hml(LSHIFT, H),
    [LM5] = key(K),

    [RM5] = key(X),
    [RM4] = hmr(LSHIFT, N),
    [RM3] = hmr(LCTRL, A),
    [RM2] = hmr(LALT, I),
    [RM1] = hmr(LGUI, O),
    [RM0] = key(MINUS),

    [LB0] = key(ENTER),
    [LB1] = sk(LSHIFT),
    [LB2] = key(C),
    [LB3] = key(G),
    [LB4] = key(D),
    [LB5] = key(Q),

    [LU0] = key(DEL),
    [LU1] = mode_toggle(BASE),

    [RU1] = key(COLON),
    [RU0] = key(AT),

    [RB5] = key(Z),
    [RB4] = key(M),
    [RB3] = zmk(&comma_excl),
    [RB2] = zmk(&dot_qmark),
    [RB1] = sk(LSHIFT),
    [RB0] = key(LGUI),

    [LL0] = key(LC(ENTER)),
    [LL1] = mode(FUNC),
    [LL2] = mode(NUM),
    [LL3] = key(E),
    [LL4] = mode(NAV),

    [RL4] = mode(SYM),
    [RL3] = key(SPACE),
    [RL2] = key(BACKSPACE),

    [LD0] = key(LG(TAB)),

    [M0] = onboard(),
    [M1] = zmk(&em06_copy),
    [M2] = zmk(&em06_paste),
    [M3] = onboard(),
    [M4] = mouse(MB2),
    [M5] = tap_or_hold(mouse(MB3), drag_zoom),
    [M6] = mouse(MB1),
    [M7] = mode_toggle(MNUM),

    [EL] = action(workspaces),
    [ER] = action(scroll_vertical),
    [BALL] = action(pointer),
    [WHEEL] = action(wheel_vertical),
    [PAN] = action(wheel_horizontal),
};

static const keymap_t mnum = {
    [LT1] = none(),
    [LT2] = key(N9),
    [LT3] = key(N8),
    [LT4] = key(N7),
    [LT5] = phtl(LA(F4), C_AL_CALC),

    [RT5] = none(),
    [RT4] = none(),
    [RT3] = none(),
    [RT2] = none(),
    [RT1] = none(),

    [LM1] = phtl(LGUI, N0),
    [LM2] = phtl(LALT, N6),
    [LM3] = phtl(LCTRL, N5),
    [LM4] = phtl(LSHIFT, N4),
    [LM5] = none(),

    [RM5] = none(),
    [RM4] = none(),
    [RM3] = none(),
    [RM2] = none(),
    [RM1] = none(),

    [LB1] = key(DOT),
    [LB2] = key(N3),
    [LB3] = key(N2),
    [LB4] = key(N1),
    [LB5] = none(),

    [RB5] = none(),
    [RB4] = none(),
    [RB3] = none(),
    [RB2] = none(),
    [RB1] = none(),

    [LD0] = none(),
    [LD1] = none(),
    [LD2] = none(),
    [LD3] = none(),
    [LD4] = none(),

    [RD4] = none(),
    [RD3] = none(),
    [RD2] = none(),
    [RD1] = none(),
    [RD0] = none(),

    [M0] = onboard(),
    [M3] = onboard(),

    [EL] = none(),
    [ER] = none(),
};

static const keymap_t num = {
    [LT0] = mode_toggle(NUM),
    [LT1] = none(),
    [LT2] = none(),
    [LT3] = zmk(&zoom ZOOM_OUT),
    [LT4] = zmk(&zoom ZOOM_IN),
    [LT5] = none(),

    [RT5] = phtr(LA(F4), C_AL_CALC),
    [RT4] = key(N7),
    [RT3] = key(N8),
    [RT2] = key(N9),
    [RT1] = none(),
    [RT0] = none(),

    [LM1] = phtl(LGUI, FSLH),
    [LM2] = phtl(LALT, STAR),
    [LM3] = phtl(LCTRL, MINUS),
    [LM4] = phtl(LSHIFT, PLUS),
    [LM5] = none(),

    [RM5] = none(),
    [RM4] = phtr(LSHIFT, N4),
    [RM3] = phtr(LCTRL, N5),
    [RM2] = phtr(LALT, N6),
    [RM1] = phtr(LGUI, N0),
    [RM0] = none(),

    [LB1] = none(),
    [LB2] = none(),
    [LB3] = none(),
    [LB4] = key(EQUAL),
    [LB5] = none(),

    [RB5] = none(),
    [RB4] = key(N1),
    [RB3] = key(N2),
    [RB2] = key(N3),
    [RB1] = key(DOT),

    [LD0] = none(),
    [LD1] = none(),
    [LD2] = none(),
    [LD3] = none(),
    [LD4] = none(),

    [RD4] = none(),
    [RD3] = none(),
    [RD2] = none(),
    [RD1] = none(),
    [RD0] = none(),

    [M0] = onboard(),
    [M3] = onboard(),

    [EL] = none(),
    [ER] = none(),
};

static const keymap_t func = {
    [LT0] = mode_toggle(FUNC),
    [LT1] = zmk(&kyria_status STATUS_PERFORMANCE),
    [LT2] = zmk(&kyria_status STATUS_EM06),
    [LT3] = zmk(&kyria_status STATUS_FIRMWARE),
    [LT4] = zmk(&kyria_status STATUS_BATTERY),
    [LT5] = none(),

    [RT5] = key(INS),
    [RT4] = key(F7),
    [RT3] = key(F8),
    [RT2] = key(F9),
    [RT1] = key(F10),
    [RT0] = none(),

    [LM1] = key(LGUI),
    [LM2] = key(LALT),
    [LM3] = key(LCTRL),
    [LM4] = key(LEFT_SHIFT),
    [LM5] = none(),

    [RM5] = key(SCROLLLOCK),
    [RM4] = key(F4),
    [RM3] = key(F5),
    [RM2] = key(F6),
    [RM1] = key(F11),
    [RM0] = none(),

    [LB1] = zmk(&mouse_control EM06_UNPAIR),
    [LB2] = zmk(&mouse_control EM06_PAIR),
    [LB3] = none(),
    [LB4] = none(),
    [LB5] = none(),

    [RB5] = none(),
    [RB4] = key(F1),
    [RB3] = key(F2),
    [RB2] = key(F3),
    [RB1] = key(F12),

    [LD0] = none(),
    [LD1] = none(),
    [LD2] = none(),
    [LD3] = none(),
    [LD4] = none(),

    [RD4] = none(),
    [RD3] = none(),
    [RD2] = none(),
    [RD1] = none(),
    [RD0] = none(),

    [M0] = onboard(),
    [M3] = onboard(),

    [EL] = none(),
    [ER] = none(),
};

static const keymap_t nav = {
    [LT0] = mode_toggle(NAV),
    [LT1] = key(PRINTSCREEN),
    [LT2] = key(LC(A)),
    [LT3] = key(LC(Z)),
    [LT4] = key(LC(Y)),
    [LT5] = key(LC(R)),

    [RT5] = encoder_hold(0, vertical),
    [RT4] = encoder_hold(HOME, pages),
    [RT3] = key(PG_DN),
    [RT2] = key(PG_UP),
    [RT1] = key(END),
    [RT0] = key(CAPSLOCK),

    [LM1] = key(LGUI),
    [LM2] = key(LALT),
    [LM3] = key(LCTRL),
    [LM4] = key(LSHIFT),
    [LM5] = none(),

    [RM5] = none(),
    [RM4] = key(LEFT),
    [RM3] = key(DOWN),
    [RM2] = key(UP),
    [RM1] = key(RIGHT),
    [RM0] = key(K_APPLICATION),

    [LB1] = key(LC(X)),
    [LB2] = phtl(LC(LS(C)), LC(C)),
    [LB3] = phtl(LC(LS(V)), LC(V)),
    [LB4] = key(LG(V)),
    [LB5] = key(C_AC_BACK),

    [RB5] = none(),
    [RB4] = key(LC(B)),
    [RB3] = key(LC(I)),
    [RB2] = key(LC(U)),
    [RB1] = none(),

    [LD0] = none(),
    [LD1] = none(),
    [LD2] = none(),
    [LD3] = none(),
    [LD4] = none(),

    [RD4] = none(),
    [RD3] = none(),
    [RD2] = none(),
    [RD1] = none(),
    [RD0] = none(),

    [M0] = onboard(),
    [M3] = onboard(),

    [EL] = none(),
    [ER] = action(arrows),
};

static const keymap_t sym = {
    [LT0] = mode_toggle(SYM),
    [LT1] = key(GRAVE),
    [LT2] = key(CARET),
    [LT3] = key(PIPE),
    [LT4] = key(AMPS),
    [LT5] = none(),

    [RT5] = none(),
    [RT4] = key(LESS_THAN),
    [RT3] = key(GREATER_THAN),
    [RT2] = key(LBRC),
    [RT1] = key(RBRC),
    [RT0] = key(LA(RBKT)),

    [LM1] = phtl(LGUI, FSLH),
    [LM2] = phtl(LALT, STAR),
    [LM3] = phtl(LCTRL, MINUS),
    [LM4] = phtl(LSHIFT, PLUS),
    [LM5] = key(TILDE),

    [RM5] = key(DLLR),
    [RM4] = phtr(LSHIFT, LBKT),
    [RM3] = phtr(LCTRL, RBKT),
    [RM2] = phtr(LALT, LPAR),
    [RM1] = phtr(LGUI, RPAR),
    [RM0] = zmk(&m_amp_c_dot),

    [LB1] = key(BSLH),
    [LB2] = key(PRCNT),
    [LB3] = key(HASH),
    [LB4] = key(EQUAL),
    [LB5] = none(),

    [RB5] = key(SEMI),
    [RB4] = key(QMARK),
    [RB3] = key(COMMA),
    [RB2] = key(DOT),
    [RB1] = key(EXCL),
    [RB0] = key(LC(RIGHT)),

    [LD0] = none(),
    [LD1] = none(),
    [LD2] = none(),
    [LD3] = none(),
    [LD4] = none(),

    [RD4] = none(),
    [RD3] = none(),
    [RD2] = none(),
    [RD1] = none(),
    [RD0] = none(),

    [M0] = onboard(),
    [M3] = onboard(),

    [EL] = none(),
    [ER] = none(),
};

static const keymap_t *const maps[] = {&base, &mnum, &num, &func, &nav, &sym};
