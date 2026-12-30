#include "../data.h"

enum { WIDTH = 12, SHORTEST = 28, EDGE = 2 };

static float thumb(const VvRollState *s, float track) {
    const double share = s->view / (s->limit + s->view);
    return fminf(track, fmaxf(SHORTEST, (float)(track * share)));
}

static bool pull(Vivid *ui, const VividEvent *e, void *context) {
    const VvWire *w = context;
    VvRollState *s = vv_roll_state(ui, w->key);
    VividRect r;
    if (!s || !vivid_rect(ui, e->key, &r)) return false;
    const bool down = e->kind == VV_POINTER_DOWN && e->button == VV_PRIMARY;
    if (!down && e->kind != VV_DRAG) return e->kind == VV_PRESS || e->kind == VV_POINTER_UP;
    const float size = thumb(s, r.h), space = r.h - size, at = e->y - r.y;
    if (down) {
        const float top = s->limit > 0 ? (float)(s->offset / s->limit) * space : 0;
        s->grab = at >= top && at < top + size ? at - top : size / 2;
        if (at >= top && at < top + size) return true;
    }
    if (space > 0) vv_roll_to(ui, w, s, (double)vv_clamp((at - s->grab) / space, 0, 1) * s->limit);
    return true;
}

void vv_roll_bar(Vivid *ui, VividId view, const VvRoll *p, const VvRollState *s) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = vivid_subkey(p->view, "bar");
    const float track = s->view - 2 * EDGE, size = thumb(s, track);
    const bool lit = vivid_key_hovered(ui, key) || ui->capture == key;
    const VividId bar = VV_NODE(ui, view, .id = key, .label = "Scrollbar", .absolute = true, .x_fraction = 1,
        .x = -p->inset, .y = EDGE, .width = WIDTH, .height = track, .focusable = true,
        .tab_index = VV_KEEP_FOCUS, .no_ring = true, .cursor = VV_CURSOR_ARROW, .handler = pull,
        .listen = VV_LISTEN(VV_DRAG), .context = vivid_copy(ui, &p->wire, sizeof(p->wire)));
    if (bar == VV_NONE) return;
    const float wide = lit ? 8 : 6, share = s->limit > 0 ? (float)(fmax(0, s->offset) / s->limit) : 0;
    VV_NODE(ui, bar, .absolute = true, .x = WIDTH - EDGE - wide, .y = share * (track - size), .width = wide,
        .height = size, .radius = wide / 2, .fill = vivid_alpha(t->text, lit ? 0.45f : 0.25f));
}
