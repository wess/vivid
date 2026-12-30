#include "surface.h"

static const float girth = 12, inset = 2.5f, shortest = 24;
static const double held = 0.9, fading = 0.25;

typedef struct { VividPoint last; double moved; float grab; bool dragging, begun; } Bar;
typedef struct { VividKey key, target; Bar *bar; VividColor ink; VividBars bars; float cut;
    bool across, on; } Track;
typedef struct { float from, room, thumb, at, limit; } Shape;

static bool shape(const Vivid *ui, const Track *t, VividRect r, Shape *out) {
    const VividId id = vv_lookup(ui, t->target);
    if (!id) return false;
    const VvNode *n = &ui->nodes[id];
    const float view = t->across ? n->rect.w : n->rect.h, limit = t->across ? n->limit_x : n->limit_y;
    const float room = (t->across ? r.w : r.h) - inset * 2 - t->cut;
    if (!(limit > 0.5f) || !(view > 0) || !(room > 0)) return false;
    const float thumb = fminf(room, fmaxf(shortest, room * view / (view + limit)));
    const float offset = vv_clamp((t->across ? n->scroll_x : n->scroll_y) / limit, 0, 1);
    *out = (Shape){(t->across ? r.x : r.y) + inset, room, thumb, offset * (room - thumb), limit};
    return true;
}

static void move(Vivid *ui, const Track *t, const Shape *s, float pointer) {
    const float travel = s->room - s->thumb;
    const float share = travel > 0 ? vv_clamp((pointer - s->from - t->bar->grab) / travel, 0, 1) : 0;
    VividPoint to = vivid_scroll_offset(ui, t->target);
    *(t->across ? &to.x : &to.y) = share * s->limit;
    vivid_scroll_set(ui, t->target, to);
}

static bool wheel(Vivid *ui, const Track *t, const VividEvent *e) {
    const VividPoint from = vivid_scroll_offset(ui, t->target), limit = vivid_scroll_limit(ui, t->target);
    const VividPoint to = {vv_clamp(from.x + (t->across && e->dx == 0 ? e->dy : e->dx), 0, limit.x),
                           vv_clamp(from.y + (t->across ? 0 : e->dy), 0, limit.y)};
    if (fabsf(to.x - from.x) < 0.01f && fabsf(to.y - from.y) < 0.01f) return false;
    vivid_scroll_set(ui, t->target, to);
    return true;
}

static bool drag(Vivid *ui, const VividEvent *e, void *context) {
    const Track *t = context;
    if (e->kind == VV_WHEEL) return wheel(ui, t, e);
    if (e->kind == VV_POINTER_UP) { t->bar->dragging = false; ui->dirty = true; return true; }
    const bool begins = e->kind == VV_POINTER_DOWN && e->button == VV_PRIMARY;
    VividRect r;
    Shape s;
    if (!begins && !(e->kind == VV_DRAG && t->bar->dragging)) return false;
    if (!vivid_rect(ui, t->key, &r) || !shape(ui, t, r, &s)) return false;
    const float pointer = t->across ? e->x : e->y;
    if (begins) {
        const float grab = pointer - s.from - s.at;
        const bool inside = grab >= 0 && grab <= s.thumb;
        t->bar->grab = inside ? grab : s.thumb / 2;
        t->bar->dragging = true;
        if (inside) return true;
    }
    move(ui, t, &s, pointer);
    return true;
}

static float strength(Vivid *ui, const Track *t, bool busy) {
    Bar *b = t->bar;
    const VividPoint at = vivid_scroll_offset(ui, t->target);
    const double now = vivid_time(ui);
    if (b->begun && (fabsf(at.x - b->last.x) > 0.01f || fabsf(at.y - b->last.y) > 0.01f || busy))
        b->moved = now;
    else if (!b->begun) b->moved = now - 60;
    b->begun = true;
    b->last = at;
    if (t->bars != VV_BARS_ACTIVE) return 1;
    const double since = now - b->moved;
    if (since < held) { if (!busy) vivid_animate_at(ui, b->moved + held); return 1; }
    if (since >= held + fading || vivid_reduced_motion(ui)) return 0;
    vivid_animate(ui);
    return 1 - (float)((since - held) / fading);
}

static void paint(Vivid *ui, VividRect r, void *context) {
    const Track *t = context;
    Shape s;
    const bool any = shape(ui, t, r, &s);
    if (any != t->on) vivid_animate(ui);
    if (!any) return;
    const bool busy = vivid_key_hovered(ui, t->key) || t->bar->dragging;
    const float seen = strength(ui, t, busy), wide = girth - inset * 2;
    if (seen <= 0) return;
    const VividRect thumb = t->across ? (VividRect){s.from + s.at, r.y + inset, s.thumb, wide} :
                                        (VividRect){r.x + inset, s.from + s.at, wide, s.thumb};
    vivid_draw_rect(ui, thumb, vivid_alpha(t->ink, t->ink.a * (busy ? 0.8f : 0.45f) * seen), wide / 2);
}

VividId vivid_scrollbar(Vivid *ui, VividId parent, VividScrollbar p) {
    const VividTheme *t = vivid_theme(ui);
    if (!p.target || p.bars == VV_BARS_HIDDEN) return VV_NONE;
    const VividKey key = p.key || p.id ? VV_KEYED(ui, parent, p, NULL) : vivid_subkey(p.target,
        p.horizontal ? "barx" : "bary");
    Bar *bar = vivid_state(ui, vivid_subkey(key, "bar"), sizeof(*bar), NULL);
    if (!bar) return VV_NONE;
    if (!ui->primary_down) bar->dragging = false;
    const VividPoint limit = vivid_scroll_limit(ui, p.target);
    const Track made = {key, p.target, bar, t->dimmed, p.bars, fmaxf(0, p.inset), p.horizontal,
        (p.horizontal ? limit.x : limit.y) > 0.5f};
    VividNode n = {.id = key, .label = "Scrollbar", .absolute = true, .rigid = true, .paint = paint,
        .cursor = VV_CURSOR_ARROW, .hit = made.on ? VV_HIT_AUTO : VV_HIT_NONE};
    if (p.horizontal) { n.y_fraction = 1; n.width_fraction = 1; n.height = girth; }
    else { n.x_fraction = 1; n.height_fraction = 1; n.width = girth; }
    n.paint_context = vivid_copy(ui, &made, sizeof(made));
    if (made.on) {
        n.focusable = true;
        n.tab_index = VV_KEEP_FOCUS;
        n.no_ring = true;
        n.handler = drag;
        n.context = n.paint_context;
    }
    VV_PLACE(n, p);
    return vivid_node(ui, parent, n);
}
