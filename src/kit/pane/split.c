#include "pane.h"

typedef struct {
    float ratio, given, grab, extent;
    VividSplitPart closed, asked;
    bool ready, held;
} Split;
typedef struct {
    VvWire wire;
    float usual, handle, min_first, min_second;
    VividSplitPart collapse;
    bool vertical;
    float share;
    unsigned parts;
} Panel;

static float minimum(float given) { return given < 0 ? 0 : given > 0 ? given : 40; }

static Split *state(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "split"), sizeof(Split), NULL);
}

static float shown(const Split *s) {
    return s->closed == VV_SPLIT_FIRST ? 0 : s->closed == VV_SPLIT_SECOND ? 1 : s->ratio;
}

static void set(Vivid *ui, const Panel *p, Split *s, float ratio, VividSplitPart closed) {
    const float before = shown(s);
    s->ratio = ratio;
    s->closed = closed;
    if (shown(s) == before) return;
    ui->dirty = true;
    vv_send(ui, &p->wire, (VividEvent){.kind = VV_CHANGE, .value = shown(s)});
}

static void place(Vivid *ui, const Panel *p, Split *s, float at) {
    const float room = fmaxf(s->extent - p->handle, 1), first = at - p->handle / 2;
    VividSplitPart closed = VV_SPLIT_NONE;
    if ((p->collapse & VV_SPLIT_FIRST) && first < p->min_first / 2) closed = VV_SPLIT_FIRST;
    else if ((p->collapse & VV_SPLIT_SECOND) && room - first < p->min_second / 2) closed = VV_SPLIT_SECOND;
    set(ui, p, s, closed ? s->ratio : vv_split_ratio(at, s->extent, p->handle, p->min_first, p->min_second),
        closed);
}

static float middle(const Panel *p, const Split *s) {
    return p->share * fmaxf(s->extent - p->handle, 1) + p->handle / 2;
}

static bool toggle(Vivid *ui, const Panel *p, Split *s) {
    if (p->collapse == VV_SPLIT_NONE && !s->closed) { set(ui, p, s, p->usual, VV_SPLIT_NONE); return true; }
    const VividSplitPart part = p->collapse == VV_SPLIT_BOTH ? s->ratio > 0.5f ? VV_SPLIT_SECOND :
        VV_SPLIT_FIRST : p->collapse;
    set(ui, p, s, s->ratio, s->closed ? VV_SPLIT_NONE : part);
    return true;
}

static bool pressed(Vivid *ui, const Panel *p, Split *s, const VividEvent *e) {
    if (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER)) return false;
    const VividKeyboardKey back = p->vertical ? VV_UP : VV_LEFT, on = p->vertical ? VV_DOWN : VV_RIGHT;
    const float step = e->modifiers & VV_SHIFT ? 64 : 16, room = fmaxf(s->extent - p->handle, 1);
    if (e->keyboard == VV_ENTER) return toggle(ui, p, s);
    if (e->keyboard == back || e->keyboard == on) {
        if (s->closed) {
            const bool opens = (s->closed == VV_SPLIT_FIRST) == (e->keyboard == on);
            if (opens) set(ui, p, s, s->ratio, VV_SPLIT_NONE);
            return true;
        }
        const float at = middle(p, s) + (e->keyboard == back ? -step : step);
        const float least = p->min_first + p->handle / 2, most = room - p->min_second + p->handle / 2,
            now = middle(p, s);
        if (at < least && now > least + 0.5f) place(ui, p, s, least);
        else if (at > most && now < most - 0.5f) place(ui, p, s, most);
        else if (at < least) place(ui, p, s, p->collapse & VV_SPLIT_FIRST ? 0 : least);
        else if (at > most) place(ui, p, s, p->collapse & VV_SPLIT_SECOND ? s->extent : most);
        else place(ui, p, s, at);
        return true;
    }
    if (e->keyboard == VV_HOME) {
        set(ui, p, s, vv_split_ratio(0, s->extent, p->handle, p->min_first, p->min_second), VV_SPLIT_NONE);
        return true;
    }
    if (e->keyboard == VV_END) {
        set(ui, p, s, vv_split_ratio(s->extent, s->extent, p->handle, p->min_first, p->min_second),
            VV_SPLIT_NONE);
        return true;
    }
    return false;
}

static bool event(Vivid *ui, const VividEvent *e, void *context) {
    const Panel *p = context;
    Split *s = state(ui, p->wire.key);
    VividRect r;
    if (!s || !vivid_rect(ui, p->wire.key, &r)) return false;
    const float at = p->vertical ? e->y - r.y : e->x - r.x;
    switch (e->kind) {
        case VV_KEY_DOWN: return pressed(ui, p, s, e);
        case VV_PRESS: return true;
        case VV_POINTER_DOWN:
            if (e->button != VV_PRIMARY) return false;
            s->grab = at - middle(p, s);
            s->held = e->clicks != 2;
            if (!s->held) set(ui, p, s, p->usual, VV_SPLIT_NONE);
            return true;
        case VV_DRAG:
            if (s->held) place(ui, p, s, at - s->grab);
            return true;
        default: return false;
    }
}

static void check(Vivid *ui, VividRect r, void *context) {
    Panel *p = context;
    Split *s = state(ui, p->wire.key);
    const float extent = p->vertical ? r.h : r.w;
    if (!s) return;
    if (vv_resized(ui, p->wire.key, p->vertical ? (VividSize){r.w, s->extent} : (VividSize){s->extent, r.h},
            r))
        vivid_animate(ui);
    s->extent = extent;
}

VividId vivid_splitpanel(Vivid *ui, VividId parent, VividSplitPanel p) {
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "splitpanel");
    Split *s = state(ui, key);
    if (!s) return VV_NONE;
    const float usual = p.ratio > 0 ? vv_clamp(p.ratio, 0.01f, 0.99f) : 0.5f;
    if (!s->ready || s->given != usual) s->ratio = usual;
    if (!s->ready || s->asked != p.closed) s->closed = p.closed == VV_SPLIT_BOTH ? VV_SPLIT_NONE : p.closed;
    s->ready = true;
    s->given = usual;
    s->asked = p.closed;
    Panel made = {.wire = VV_WIRE(key, p), .usual = usual, .handle = p.handle > 0 ? fmaxf(p.handle, 1) : 6,
        .collapse = p.collapse, .min_first = minimum(p.min_first), .min_second = minimum(p.min_second),
        .vertical = p.vertical};
    made.share = s->closed ? shown(s) : s->ratio;
    if (!s->closed && s->extent > 0)
        made.share = vv_split_ratio(s->ratio * fmaxf(s->extent - made.handle, 1) + made.handle / 2, s->extent,
            made.handle, made.min_first, made.min_second);
    Panel *panel = vivid_copy(ui, &made, sizeof(made));
    if (!panel) return VV_NONE;
    VividNode n = {.id = key, .flow = p.vertical ? VV_COLUMN : VV_ROW, .width = VV_FILL, .height = VV_FILL,
        .align = VV_STRETCH, .clip = true, .paint = check, .paint_context = panel};
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    if (id != VV_NONE) {
        vivid_provide(ui, id, "splitpanel", panel);
        vivid_provide(ui, id, "splitlabel", p.label ? vivid_copy(ui, p.label, strlen(p.label) + 1) :
            "Resize");
    }
    return id;
}

VividId vivid_splitpane(Vivid *ui, VividId parent, VividSplitPane p) {
    Panel *panel = (Panel *)(uintptr_t)vivid_context(ui, parent, "splitpanel");
    if (!panel || panel->parts > 1) return VV_NONE;
    const bool first = panel->parts++ == 0;
    if (!first)
        vv_divider(ui, parent, (VvDivider){.key = vivid_subkey(panel->wire.key, "handle"),
            .label = vivid_context(ui, parent, "splitlabel"), .vertical = panel->vertical,
            .disabled = panel->wire.disabled, .size = panel->handle, .at = panel->share,
            .handler = event, .context = panel});
    const float share = first ? panel->share : 1 - panel->share;
    if (share <= 0) return VV_NONE;
    VividNode n = {.align = VV_STRETCH, .clip = true};
    if (p.key || p.id) n.id = VV_KEYED(ui, parent, p, NULL);
    if (panel->vertical) { n.height = VV_FLEX(share); n.width = VV_FILL; }
    else { n.width = VV_FLEX(share); n.height = VV_FILL; }
    n.margin = p.margin;
    return vivid_node(ui, parent, n);
}
