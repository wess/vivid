#include "target.h"

typedef struct { VvWire wire; const char *value; float seconds; } Copy;

static double *until(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "copied"), sizeof(double), NULL);
}

static bool copy(Vivid *ui, const VividEvent *e, void *context) {
    const Copy *c = context;
    if (e->kind != VV_PRESS) return false;
    if (!vivid_clipboard_set(ui, c->value)) return true;
    double *at = until(ui, c->wire.key);
    if (at) *at = vivid_time(ui) + c->seconds;
    ui->dirty = true;
    vv_send(ui, &c->wire, (VividEvent){.kind = VV_PRESS, .text = c->value});
    return true;
}

static void face(Vivid *ui, VividId parent, const char *icon, const char *label, float size,
                 VividColor ink, bool shown) {
    const VividTheme *t = vivid_theme(ui);
    const VividId row = VV_NODE(ui, parent, .flow = VV_ROW, .align = VV_CENTER, .justify = VV_CENTER,
        .gap = 6, .hidden = !shown, .self = VV_SELF_CENTER);
    vv_icon(ui, row, icon, size + 2, ink);
    if (!label) return;
    VividNode text = vv_line(t, label, size, ink);
    text.weight = 500;
    vivid_node(ui, row, text);
}

VividId vivid_copybutton(Vivid *ui, VividId parent, VividCopyButton p) {
    static const VvMetrics sizes[] = {{20, 6, 11}, {24, 8, 12}, {30, 12, 14}, {36, 14, 16}, {44, 18, 18}};
    const VividTheme *t = vivid_theme(ui);
    const char *label = p.label ? p.label : "Copy", *done = p.copied ? p.copied : "Copied";
    const VvMetrics m = sizes[vv_step(p.size, VV_SM)];
    const float target = fmaxf(m.height, VV_TARGET);
    const VividKey key = VV_KEYED(ui, parent, p, label);
    const Copy made = {VV_WIRE(key, p), p.value ? vivid_copy(ui, p.value, strlen(p.value) + 1) : NULL,
                       p.seconds > 0 ? p.seconds : 1.2f};
    const double *at = until(ui, key);
    const bool copied = at && *at > vivid_time(ui), off = p.disabled || !made.value;
    if (copied) vivid_animate_at(ui, *at);
    const VvSurface s = vv_surface(t, copied ? VV_TEAL : VV_GRAY, VV_LIGHT);
    const bool lit = !off && vivid_key_hovered(ui, key);
    VividNode n = {
        .role = VV_BUTTON, .label = copied ? done : label, .flow = VV_OVERLAY, .align = VV_CENTER,
        .justify = VV_CENTER, .height = target, .rigid = true, .pad = {0, m.pad, 0, m.pad},
        .radius = vv_corner(t, p.radius ? p.radius : VV_SM), .fill = copied ? s.fill : lit ? s.hover :
        t->hover, .ring = t->primary, .fade = off ? 0.5f : 0,
    };
    if (p.compact) {
        n.pad = (VividEdges){0};
        n.width = target;
        if (!p.tooltip) p.tooltip = copied ? done : label;
    }
    VV_CONTROL(n, key, p);
    n.disabled = off;
    n.handler = copy;
    n.context = vivid_copy(ui, &made, sizeof(made));
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    const VividId in = m.height < target ? vv_inset(ui, id, p.width != 0 ? VV_FILL : p.compact ? m.height : 0,
        p.height != 0 ? VV_FILL : m.height) : id;
    face(ui, in, "copy", p.compact ? NULL : label, m.text, lit ? t->text : t->dimmed, !copied);
    face(ui, in, "check", p.compact ? NULL : done, m.text, s.ink, copied);
    return id;
}
