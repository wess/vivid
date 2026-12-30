#include "tabs.h"

typedef struct {
    VividKey strip, tab;
    float limit, room;
    bool across, reveal;
} Strip;

static void check(Vivid *ui, VividRect view, void *context) {
    const Strip *s = context;
    const VividPoint at = vivid_scroll_offset(ui, s->strip), most = vivid_scroll_limit(ui, s->strip);
    const float limit = s->across ? most.x : most.y;
    const float room = s->across ? view.w : view.h;
    const bool late = vv_resized(ui, s->strip, s->across ? (VividSize){s->room,
        view.h} : (VividSize){view.w, s->room}, view);
    if (late || (limit > 0.5f) != (s->limit > 0.5f)) vivid_animate(ui);
    VividRect r;
    if (!s->reveal || !vivid_rect(ui, s->tab, &r)) return;
    const float start = s->across ? r.x - view.x : r.y - view.y, size = s->across ? r.w : r.h;
    const float past = start + size - room, by = start < 0 || size > room ? start : past > 0 ? past : 0;
    const float from = s->across ? at.x : at.y, to = vv_clamp(from + by, 0, limit);
    if (fabsf(to - from) > 0.5f)
        vivid_scroll_set(ui, s->strip, s->across ? (VividPoint){to, 0} : (VividPoint){0, to});
}

VvStrip vv_tabs_strip(Vivid *ui, const VvTabs *t, VividNode *n) {
    const VividKey key = vivid_subkey(t->wire.key, "strip");
    const VividPoint limit = vivid_scroll_limit(ui, key);
    VividRect r = {0};
    vivid_rect(ui, key, &r);
    Strip made = {.strip = key, .room = t->vertical ? r.h : r.w, .limit = t->vertical ? limit.y : limit.x,
        .across = !t->vertical};
    if (t->active >= 0) {
        made.tab = t->tabs[t->active];
        const uint64_t now[] = {(uint64_t)t->active, t->count, (uint64_t)made.room},
            all = vivid_hash(now, sizeof(now));
        uint64_t *last = vv_own_state(ui, key, "active", sizeof(*last));
        made.reveal = last && *last != all;
        if (last) *last = all;
    }
    n->id = key;
    n->role = VV_SCROLL;
    n->keep_scroll = true;
    n->flow = t->vertical ? VV_COLUMN : VV_ROW;
    n->align = VV_STRETCH;
    n->paint_context = vivid_copy(ui, &made, sizeof(made));
    n->paint = n->paint_context ? check : NULL;
    return (VvStrip){made.limit > 0.5f};
}
