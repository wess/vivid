#include "dialog.h"

typedef struct { VvWire wire; int64_t step, count; } Tour;
typedef struct {
    int64_t step;
    bool drawn, moving;
    VividRect now, from;
} State;
typedef struct { State *state; VividKey target; float in; VividColor shade; } Shade;

static VividRect between(VividRect a, VividRect b, float t) {
    return (VividRect){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.w + (b.w - a.w) * t,
        a.h + (b.h - a.h) * t};
}

static void shade(Vivid *ui, VividRect all, void *context) {
    enum { ROOM = 6, ROUND = 8 };
    const Shade *s = context;
    VividRect r;
    if (!s->target || !vivid_rect(ui, s->target, &r) || !(r.w > 0) || !(r.h > 0)) {
        s->state->drawn = false;
        vivid_draw_rect(ui, all, s->shade, 0);
        return;
    }
    r = (VividRect){r.x - ROOM, r.y - ROOM, r.w + 2 * ROOM, r.h + 2 * ROOM};
    if (s->state->moving && s->in < 1) r = between(s->state->from, r, s->in);
    s->state->now = r;
    s->state->drawn = true;
    const float wide = all.w + all.h;
    vivid_draw_quad(ui, (VividQuad){.rect = {r.x - wide, r.y - wide, r.w + 2 * wide, r.h + 2 * wide},
        .border = wide, .radius = wide + fminf(ROUND, fminf(r.w, r.h) / 2), .outline = s->shade});
}

static bool go(Vivid *ui, const Tour *t, int64_t step) {
    if (step < 0) return true;
    if (step >= t->count) { vv_send(ui, &t->wire, (VividEvent){.kind = VV_SUBMIT}); return true; }
    VvWire wire = t->wire;
    wire.index = step;
    vv_send(ui, &wire, (VividEvent){.kind = VV_CHANGE, .value = (float)step});
    return true;
}

static bool next(Vivid *ui, const VividEvent *e, void *context) {
    const Tour *t = context;
    return e->kind == VV_PRESS && go(ui, t, t->step + 1);
}

static bool back(Vivid *ui, const VividEvent *e, void *context) {
    const Tour *t = context;
    return e->kind == VV_PRESS && go(ui, t, t->step - 1);
}

static bool keys(Vivid *ui, const VividEvent *e, void *context) {
    const Tour *t = context;
    if (e->kind != VV_KEY_DOWN || (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER))) return false;
    if (e->keyboard == VV_LEFT) return go(ui, t, t->step - 1);
    return e->keyboard == VV_RIGHT && t->step + 1 < t->count && go(ui, t, t->step + 1);
}

static void foot(Vivid *ui, VividId card, const VividTour *p, Tour *t, VvShut *shut) {
    const VividTheme *theme = vivid_theme(ui);
    const VividKey key = t->wire.key;
    enum { DOTS = 24 };
    const VividId dots = t->count > 1 && t->count <= DOTS ? VV_NODE(ui, card, .flow = VV_ROW, .gap = 5) :
        VV_NONE;
    for (int64_t i = 0; dots != VV_NONE && i < t->count; ++i)
        VV_NODE(ui, dots, .width = 7, .height = 7, .radius = 4,
            .fill = i == t->step ? theme->primary : theme->border);
    const VividId row = VV_NODE(ui, card, .flow = VV_ROW, .align = VV_CENTER, .gap = 8,
        .margin = {4, 0, 0, 0});
    const bool last = t->step + 1 == t->count;
    if (!last)
        vivid_pushbutton(ui, row, (VividPushButton){.label = p->skip ? p->skip : "Skip",
            .id = vivid_subkey(key, "skip"), .size = VV_XS, .variant = VV_SUBTLE, .color = VV_GRAY,
            .on = vv_shut_press, .context = shut, .margin = {0, 0, 0, -10}});
    VV_NODE(ui, row, .width = VV_FILL);
    if (t->step > 0)
        vivid_pushbutton(ui, row, (VividPushButton){.label = p->back ? p->back : "Back",
            .id = vivid_subkey(key, "back"), .size = VV_XS, .variant = VV_NEUTRAL, .on = back, .context = t});
    vivid_pushbutton(ui, row, (VividPushButton){.label = last ? p->finish ? p->finish : "Finish" :
        p->next ? p->next : "Next", .id = vivid_indexkey(vivid_subkey(key, "next"), (uint64_t)t->step),
        .size = VV_XS, .on = next, .context = t, .autofocus = true});
}

VividId vivid_tour(Vivid *ui, VividId parent, VividTour p) {
    if (!p.open || !p.steps || !p.count || p.count > INT64_MAX) return VV_NONE;
    const VividTheme *theme = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, "Tour");
    const int64_t count = (int64_t)p.count, step = p.step < 0 ? 0 : p.step >= count ? count - 1 : p.step;
    const VividTourStep *at = &p.steps[step];
    const VividKey target = vivid_key(at->target);
    const Tour made = {VV_WIRE(key, p), step, count};
    const VvShut shut = {made.wire, true};
    State *s = vv_own_state(ui, key, "tour", sizeof(*s));
    Tour *t = vivid_copy(ui, &made, sizeof(made));
    VvShut *held = vivid_copy(ui, &shut, sizeof(shut));
    if (!s || !t || !held) return VV_NONE;
    if (s->step != step + 1) {
        s->moving = s->drawn;
        s->from = s->now;
        s->step = step + 1;
        if (target) vivid_reveal(ui, target);
        vivid_animate(ui);
    }
    const Shade paint = {s, target, vivid_enter(ui, vivid_indexkey(vivid_subkey(key, "move"), (uint64_t)step),
        0.25f, VV_EASE_OUT_CUBIC), VV_RGBA(0x000000, 0.55f)};
    VividNode scrim = vv_scrim(ui, parent, held, 0);
    VvShade *window = vv_shade(ui);
    if (window) window->tour = true;
    scrim.paint = shade;
    scrim.paint_context = vivid_copy(ui, &paint, sizeof(paint));
    if (!scrim.paint_context) return VV_NONE;
    const VividId behind = vivid_node(ui, parent, scrim);
    const bool points = target && vivid_rect(ui, target, NULL);
    VividNode n = {
        .role = VV_DIALOG, .label = at->title, .id = vivid_subkey(key, "card"),
        .layer = vv_above(ui, behind, VV_LAYER_MODAL), .anchor = points ? at->placement : VV_CENTERED,
        .anchor_to = points ? target : 0, .anchor_gap = 16, .width = 360, .padding = theme->spacing[2],
        .gap = 10, .fill = theme->surface, .radius = vv_corner(theme, VV_MD), .border = 1,
        .outline = theme->border, .shadow = 32, .shadow_y = 8, .shade = VV_RGBA(0x000000, 0.35f),
        .hit = VV_HIT_BLOCK, .align = VV_STRETCH, .handler = keys, .context = t, .focusable = true,
        .tab_index = VV_KEEP_FOCUS, .no_ring = true,
    };
    VV_PLACE(n, p);
    n.margin = (VividEdges){0};
    const VividId card = vivid_node(ui, behind, n);
    const VividId head = VV_NODE(ui, card, .flow = VV_ROW, .align = VV_CENTER, .gap = 12);
    VividNode title = vv_line(theme, at->title ? at->title : "", theme->text_size[2], theme->text);
    title.role = VV_HEADING;
    title.bold = title.wrap = true;
    title.width = VV_FLEX(1);
    vivid_node(ui, head, title);
    vivid_node(ui, head,
        vv_line(theme, vivid_format(ui, "%lld / %lld", (long long)step + 1, (long long)count),
        theme->text_size[0], theme->dimmed));
    if (at->text) vivid_label(ui, card, (VividLabel){.text = at->text, .size = VV_SM, .dimmed = true});
    const VividId body = VV_NODE(ui, card, .align = VV_STRETCH, .gap = 8);
    foot(ui, card, &p, t, held);
    return body;
}
