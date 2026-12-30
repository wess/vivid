#include "hold.h"

VvHold *vv_hold(Vivid *ui) { return vivid_state(ui, vivid_key("vvhold"), sizeof(VvHold), NULL); }

typedef struct { VividKey key; const char *kind, *label; void *payload; } Source;

static bool lift(Vivid *ui, const VividEvent *e, void *context) {
    const Source *s = context;
    VvHold *hold = vv_hold(ui);
    if (!hold) return false;
    if (e->kind == VV_PRESS) return true;
    if (e->kind != VV_KEY_DOWN || (e->target && e->target != e->key)) return false;
    const bool held = hold->source == s->key;
    if (held && e->keyboard == VV_ESCAPE) { *hold = (VvHold){0}; ui->dirty = true; return true; }
    if (e->keyboard != VV_ENTER && e->keyboard != VV_SPACE) return false;
    *hold = (VvHold){0};
    if (!held) {
        hold->source = s->key;
        hold->payload = s->payload;
        snprintf(hold->kind, sizeof(hold->kind), "%s", s->kind);
        snprintf(hold->label, sizeof(hold->label), "%s", s->label ? s->label : "");
    }
    ui->dirty = true;
    return true;
}

VividId vivid_draggable(Vivid *ui, VividId parent, VividDraggable p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : p.kind);
    VvHold *hold = vv_hold(ui);
    VividKey from = 0;
    const bool usable = !p.disabled && p.kind && *p.kind && strlen(p.kind) < sizeof(hold->kind);
    const bool dragged = vivid_dragging(ui, &from, NULL, NULL) && from == key;
    const bool held = hold && hold->source == key;
    if (held && !usable) *hold = (VvHold){0};
    VividNode n = {.id = key, .role = VV_BUTTON, .label = p.label, .align = VV_STRETCH,
        .cursor = usable ? VV_CURSOR_GRAB : VV_CURSOR_AUTO, .focusable = usable, .ring = t->primary,
        .radius = vv_corner(t, VV_SCALE_AUTO), .disabled = p.disabled,
        .fade = p.disabled || dragged ? 0.5f : 0};
    if (held) { n.border = 2; n.outline = t->primary; n.dashed = true; }
    if (usable) {
        const Source made = {key, vivid_copy(ui, p.kind, strlen(p.kind) + 1),
            p.label ? vivid_copy(ui, p.label, strlen(p.label) + 1) : NULL, p.payload};
        n.drag = p.kind;
        n.drag_data = p.payload;
        n.context = vivid_copy(ui, &made, sizeof(made));
        n.handler = made.kind && n.context ? lift : NULL;
    }
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    if (dragged) {
        vv_drag_chip(ui, id, p.label);
        vv_drag_scroll(ui, id, false);
    }
    return id;
}
