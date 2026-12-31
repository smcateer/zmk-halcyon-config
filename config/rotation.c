// Encoder outputs for the actions in interactions.c
static struct output key(uint32_t code) {
    return (struct output){.enabled = true, .mouse = false, .code = code};
}

static struct output wheel(uint32_t code) {
    return (struct output){.enabled = true, .mouse = true, .code = code};
}

static struct output select_output(const struct encoder_config *cfg, uint32_t rotation, unsigned mode) {
    const bool clockwise = (rotation % 2) == 0;
    const int16_t step = cfg->base_scroll;
    const int16_t fast = step * cfg->fast_multiplier;

    switch (mode) {
    case ENC_MODE_LEFT_TAB:
        return key(clockwise ? TAB : LS(TAB));
    case ENC_MODE_LEFT_CTRL_TAB:
        return key(clockwise ? LC(TAB) : LS(LC(TAB)));
    case ENC_MODE_RIGHT_NAV_PAGE:
        return key(clockwise ? PG_DN : PG_UP);
    case ENC_MODE_RIGHT_NAV_VERTICAL:
        return key(clockwise ? DOWN : UP);
    case ENC_MODE_RIGHT_HORIZONTAL_SCROLL:
        return wheel(clockwise ? MOVE_X(step) : MOVE_X(-step));
    case ENC_MODE_RIGHT_FAST_SCROLL:
        return wheel(clockwise ? MOVE_Y(-fast) : MOVE_Y(fast));
    case KY_ARROWS:
        return key(clockwise ? RIGHT : LEFT);
    case KY_SCROLL:
        return wheel(clockwise ? MOVE_Y(-step) : MOVE_Y(step));
    case KY_WORKSPACE:
        return key(clockwise ? LG(LC(RIGHT)) : LG(LC(LEFT)));
    default:
        return (struct output){0};
    }
}

