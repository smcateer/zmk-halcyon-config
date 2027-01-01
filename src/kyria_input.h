#pragma once
#include "kyria_modes.h"
#include <stddef.h>
#include "kyria_encoder_state.h"
#include "kyria_motion.h"

// One displacement frame retains the sync boundary of simultaneous axes.
enum input_kind { KY_EDGE, KY_FRAME, KY_TURN, KY_CLEAR_LOCK };
struct kyria_input {
    int64_t at;
    enum input_kind kind;
    uint8_t source, layer;
    union {
        struct { uint8_t position; bool down, cancel; } edge;
        struct { int16_t x, y, wheel, pan; } frame;
        struct { bool right; int ticks; } turn;
    };
};

enum input_address { EL = KYRIA_POSITION_COUNT, ER, BALL, WHEEL, PAN, INPUT_COUNT };
enum edge_action { KY_IGNORE, KY_FORWARD, KY_TAP };
enum rotation_action { KY_WORKSPACE = 20, KY_SCROLL, KY_ARROWS };
struct decision {
    enum edge_action edge;
    struct kyria_motion_result motion;
    unsigned mode;
    bool start_alt, end_alt;
    uint32_t tap_code, hold_code;
    unsigned key_owner;
};
struct resolver;
struct interaction;
struct context {
    const struct resolver *state;
    struct interaction *owner;
    struct kyria_input event;
    unsigned address, layer;
    struct decision *out;
};
typedef void (*handler_t)(struct context *);
struct binding {
    handler_t handle;
    const struct overlay *hold;
    bool explicit_binding, toggle;
};
typedef struct binding keymap_t[INPUT_COUNT];
struct overlay {
    keymap_t map;
    unsigned priority, term;
    bool lockable;
};
struct interaction {
    const struct overlay *map;
    int64_t start;
    unsigned position;
    bool used, alt, via_zmk;
    int x, y;
    struct kyria_motion gesture;
};
struct resolver {
    bool held[KYRIA_POSITION_COUNT];
    handler_t release[KYRIA_POSITION_COUNT];
    int64_t pressed_at[KYRIA_POSITION_COUNT];
    uint32_t owned_key[KYRIA_POSITION_COUNT];
    struct interaction active[8];
    unsigned count;
    struct interaction locked;
    int64_t last_tap;
    unsigned tap_position;
    bool pending_tap;
};
struct routes { const keymap_t *const *layers; unsigned count; };
static inline bool held_at(const struct resolver *s, int p) {
    return p >= 0 && p < KYRIA_POSITION_COUNT && s->held[p];
}
static inline bool held(const struct context *c, int p) { return held_at(c->state,p); }
// Commands are applied after dispatch. Stateful key output is tied to a physical
// owner so a disconnect takes the same cleanup path as an ordinary release.
static inline int64_t held_for(const struct context *c, unsigned p) {
    if (!held(c,p)) return 0;
    int64_t dt=c->event.at-c->state->pressed_at[p];
    return dt>0 ? dt : 0;
}
static inline void tap_key(struct context *c, uint32_t code) { c->out->tap_code=code; }
static inline void hold_key(struct context *c, uint32_t code) {
    if (c->event.kind==KY_EDGE ? c->event.edge.down : c->owner!=NULL) {
        c->out->hold_code=code;
        c->out->key_owner=c->event.kind==KY_EDGE ? c->address : c->owner->position;
    }
}
static inline void pass_position(struct context *c) { c->out->edge=KY_FORWARD; }
static inline void consume_tap(struct context *c) { if (c->owner) c->owner->used=true; }
static inline struct interaction *find_owner(struct resolver *s, unsigned p) {
    for (unsigned i=0; i<s->count; i++)
        if (s->active[i].position==p) return &s->active[i];
    return NULL;
}
static inline bool map_arm(struct resolver *s, unsigned p, const struct overlay *map,
                       int64_t at, bool via_zmk) {
    if (!map || p>=KYRIA_POSITION_COUNT || s->count>=sizeof(s->active)/sizeof(s->active[0])
        || find_owner(s,p)) return false;
    s->active[s->count++] = (struct interaction){.position=p,.map=map,.start=at,.via_zmk=via_zmk};
    return true;
}
static inline enum release_action map_finish(struct resolver *s, unsigned p, int64_t now, int term) {
    struct interaction *i = find_owner(s,p);
    if (!i) return SILENT;
    enum release_action result = i->alt ? RELEASE_ALT :
        !i->used && now-i->start < term ? TAP : SILENT;
    unsigned index = i-s->active;
    for (++index; index<s->count; index++) s->active[index-1]=s->active[index];
    s->count--;
    return result;
}

static inline struct binding lookup(struct context *c, const struct routes *r,
                                    struct resolver *s, unsigned address) {
    c->address=address;
    c->owner=NULL;
    for (unsigned j=0; j<s->count; j++) {
        struct interaction *i=&s->active[j];
        if (i->map->map[address].handle &&
            (!c->owner || i->map->priority >= c->owner->map->priority)) c->owner=i;
    }
    // A held gesture temporarily overrides the persistent one (e.g. zoom).
    if (!c->owner && s->locked.map && s->locked.map->map[address].handle)
        c->owner=&s->locked;
    if (c->owner) return c->owner->map->map[address];
    struct binding b=(*r->layers[c->layer])[address];
    return b.explicit_binding ? b : (*r->layers[0])[address];
}

static inline void ignore_position(struct context *c) { (void)c; }

static inline struct decision resolve_input(struct resolver *s, const struct routes *r,
                                           struct kyria_input e) {
    struct decision d={0};
    struct context c={s,NULL,e,0,e.layer<r->count ? e.layer : 0,&d};
    if (e.kind==KY_CLEAR_LOCK) {
        s->locked=(struct interaction){0};
        s->pending_tap=false;
    } else if (e.kind==KY_EDGE) {
        unsigned p=e.edge.position;
        if (p>=KYRIA_POSITION_COUNT || s->held[p]==e.edge.down) return d;
        s->held[p]=e.edge.down;
        if (e.edge.down) {
            s->pressed_at[p]=e.at;
            struct binding b=lookup(&c,r,s,p);
            if (s->tap_position!=p) s->pending_tap=false;
            if (b.toggle) {
                bool off=s->locked.map && s->locked.position==p;
                s->locked=(struct interaction){0};
                if (!off) s->locked=(struct interaction){.position=p,.map=b.hold};
                s->pending_tap=false;
                s->release[p]=ignore_position;
                return d;
            }
            if (b.hold) {
                if (b.hold->lockable && s->locked.map) {
                    bool unlocking=s->locked.position==p;
                    s->locked=(struct interaction){0};
                    s->pending_tap=false;
                    if (unlocking) {
                        s->release[p]=ignore_position;
                        return d;
                    }
                }
                // Fail closed on exhaustion. Swallow the paired release too.
                if (!map_arm(s,p,b.hold,e.at,false)) s->release[p]=ignore_position;
                return d;
            }
            s->release[p]=b.handle;
            if (c.owner) c.owner->used=true;
            if (b.handle) b.handle(&c);
            else d.edge=KY_FORWARD;
        } else {
            struct interaction *i=find_owner(s,p);
            if (i && !i->via_zmk) {
                if (i->map->lockable) {
                    bool tap=!e.edge.cancel && !i->used && e.at-i->start<i->map->term;
                    int64_t gap=i->start-s->last_tap;
                    if (tap && s->pending_tap && s->tap_position==p && gap>=0 && gap<=KYRIA_DOUBLE_CLICK_MS) {
                        s->locked=(struct interaction){.position=p,.map=i->map};
                        tap=false;
                    }
                    s->pending_tap=tap;
                    s->last_tap=e.at;
                    s->tap_position=p;
                    map_finish(s,p,e.at,0);
                    return d;
                }
                enum release_action a=map_finish(s,p,e.at,i->map->term ? i->map->term : ENCODER_HOLD_TERM_MS);
                if (!e.edge.cancel && a==TAP) d.edge=KY_TAP;
                d.end_alt=a==RELEASE_ALT;
            } else if (s->release[p]) {
                c.address=p;
                s->release[p](&c);
                s->release[p]=NULL;
                if (e.edge.cancel) d.tap_code=0;
            } else d.edge=KY_FORWARD;
        }
    } else if (e.kind==KY_TURN && e.turn.ticks) {
        struct binding b=lookup(&c,r,s,e.turn.right ? ER : EL);
        if (b.handle) b.handle(&c);
        if (c.owner) c.owner->used=true;
    } else if (e.kind==KY_FRAME) {
        if (e.frame.x || e.frame.y) s->pending_tap=false;
        // One frame, even when simultaneous axes take different routes.
        for (unsigned a=BALL; a<=PAN; a++) {
            if (a==BALL && !e.frame.x && !e.frame.y) continue;
            if (a==WHEEL && !e.frame.wheel) continue;
            if (a==PAN && !e.frame.pan) continue;
            struct binding b=lookup(&c,r,s,a);
            if (b.handle) b.handle(&c);
        }
    }
    return d;
}
bool kyria_neutral(void);
struct decision kyria_dispatch(struct kyria_input event);
