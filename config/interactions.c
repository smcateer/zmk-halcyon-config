// Personal actions. A frame begins with zero output. Preserve axes explicitly.
static void pointer(struct context *c) {
    c->out->motion.x=c->event.frame.x;
    c->out->motion.y=c->event.frame.y;
}
// Motion output uses quarter-detents. The physical wheel still sends half-detents.
static void wheel_vertical(struct context *c) { c->out->motion.wheel+=2*c->event.frame.wheel; }
static void wheel_horizontal(struct context *c) { c->out->motion.pan+=2*c->event.frame.pan; }
static void swallow(struct context *c) { (void)c; }
// Accumulate signed counts per gesture so slow rolls and reversals survive.
static int roll(int delta, int *remainder, int divisor) {
    int sum=*remainder+delta;
    *remainder=sum%divisor;
    return sum/divisor;
}
static void fine_pointer(struct context *c) {
    struct interaction *i=c->owner;
    consume_tap(c);
    c->out->motion.x=roll(c->event.frame.x,&i->x,KYRIA_PRECISION_DIVISOR);
    c->out->motion.y=roll(c->event.frame.y,&i->y,KYRIA_PRECISION_DIVISOR);
}
static void roll_scroll(struct context *c) {
    struct interaction *i=c->owner;
    consume_tap(c);
    c->out->motion.pan=roll(c->event.frame.x,&i->x,KYRIA_SCROLL_COUNTS_PER_QUARTER_TICK);
    c->out->motion.wheel=roll(-c->event.frame.y,&i->y,KYRIA_SCROLL_COUNTS_PER_QUARTER_TICK);
}
static void zoom_ball(struct context *c) {
    if (!c->owner) return;
    struct kyria_motion *g=&c->owner->gesture;
    c->out->motion.zoom_steps=kyria_motion_update(g,true,c->event.frame.x,
        c->event.frame.y,0,0,c->event.at).zoom_steps;
    if (g->moved) c->owner->used=true;
}
static void switch_apps(struct context *c) {
    if (!c->owner) return;
    c->out->mode=ENC_MODE_LEFT_TAB;
    c->out->start_alt=!c->owner->alt;
    c->owner->alt=true;
}
#define rotation(name,id) static void name(struct context *c) { c->out->mode=id; }
rotation(workspaces,KY_WORKSPACE)
rotation(scroll_vertical,KY_SCROLL)
rotation(arrows,KY_ARROWS)
rotation(switch_tabs,ENC_MODE_LEFT_CTRL_TAB)
rotation(scroll_fast,ENC_MODE_RIGHT_FAST_SCROLL)
rotation(scroll_horizontal,ENC_MODE_RIGHT_HORIZONTAL_SCROLL)
rotation(nav_vertical,ENC_MODE_RIGHT_NAV_VERTICAL)
rotation(nav_pages,ENC_MODE_RIGHT_NAV_PAGE)
#undef rotation

// Overrides only claim the addresses listed. Higher priority wins, then newest.
#define action(fn) { .handle=fn, .explicit_binding=true }
static const struct overlay precise = {
    .map={ [BALL]=action(fine_pointer) }
};
static const struct overlay drag_scroll = {
    .lockable=true, .term=KYRIA_MIDDLE_TAP_MS, .map={ [BALL]=action(roll_scroll) }
};
static const struct overlay drag_zoom = {
    .term=KYRIA_MIDDLE_TAP_MS,
    .map={ [BALL]=action(zoom_ball), [WHEEL]=action(swallow), [PAN]=action(swallow) }
};
static const struct overlay apps = { .priority=1, .map={ [EL]=action(switch_apps) } };
static const struct overlay tabs = { .priority=2, .map={ [EL]=action(switch_tabs) } };
static const struct overlay fast = { .priority=1, .map={ [ER]=action(scroll_fast) } };
static const struct overlay horizontal = { .priority=2, .map={ [ER]=action(scroll_horizontal) } };
static const struct overlay vertical = { .priority=3, .map={ [ER]=action(nav_vertical) } };
static const struct overlay pages = { .priority=4, .map={ [ER]=action(nav_pages) } };
static const struct overlay *const studio_holds[] = {
    [ENC_MODE_LEFT_TAB]=&apps, [ENC_MODE_LEFT_CTRL_TAB]=&tabs,
    [ENC_MODE_RIGHT_NAV_VERTICAL]=&vertical, [ENC_MODE_RIGHT_NAV_PAGE]=&pages,
    [ENC_MODE_RIGHT_HORIZONTAL_SCROLL]=&horizontal, [ENC_MODE_RIGHT_FAST_SCROLL]=&fast
};
