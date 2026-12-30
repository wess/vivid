#include "field.h"

typedef struct { VvWire wire; VvDrop *drop; VvEntered (*commit)(Vivid *, const void *, const char *);
    const void *context; } Shell;

static VividKey button_key(VividKey key) { return vivid_subkey(key, "open"); }
static void drop_editor(void *state) { vivid_editor_free(((VvDrop *)state)->editor); }

VvDrop *vv_date_drop(Vivid *ui, VividKey key) {
    VvDrop *d = vivid_state(ui, vivid_subkey(key, "drop"), sizeof(VvDrop), drop_editor);
    if (d && !d->editor) { d->editor = vivid_editor((VividEditorOptions){0}); d->stale = true; }
    return d && d->editor ? d : NULL;
}

void vv_date_done(VvDrop *d) {
    d->open = d->typed = false;
    d->stale = true;
    d->wrong = VV_TYPED_OK;
}

static void settle(Vivid *ui, const Shell *s, const char *text) {
    VvDrop *d = s->drop;
    if (!d->typed) return;
    d->typed = false;
    d->wrong = s->commit(ui, s->context, text);
    d->stale = d->wrong == VV_TYPED_OK;
}

static bool entry(Vivid *ui, const VividEvent *e, void *context) {
    const Shell *s = context;
    VvDrop *d = s->drop;
    switch (e->kind) {
        case VV_CHANGE:
            d->typed = true;
            d->wrong = VV_TYPED_OK;
            return true;
        case VV_FOCUS: if (e->value <= 0) settle(ui, s, vivid_editor_text(d->editor)); return true;
        case VV_SUBMIT: settle(ui, s, vivid_editor_text(d->editor)); return true;
        case VV_KEY_DOWN:
            if (e->keyboard == VV_DOWN && !(e->modifiers & (VV_CONTROL | VV_SUPER | VV_SHIFT))) {
                settle(ui, s, vivid_editor_text(d->editor));
                d->open = true;
                return true;
            }
            if (e->keyboard != VV_ESCAPE || (!d->typed && d->wrong == VV_TYPED_OK)) return false;
            vv_date_done(d);
            return true;
        default: return false;
    }
}

static bool toggle(Vivid *ui, const VividEvent *e, void *context) {
    const Shell *s = context;
    VvDrop *d = s->drop;
    if (e->kind != VV_PRESS) return false;
    settle(ui, s, vivid_editor_text(d->editor));
    if (!d->open) vv_focus(ui, vv_lookup(ui, s->wire.key), vivid_focus_visible(ui));
    d->open = !d->open;
    return true;
}

static bool clear(Vivid *ui, const VividEvent *e, void *context) {
    const Shell *s = context;
    if (e->kind != VV_PRESS) return false;
    s->commit(ui, s->context, "");
    vv_date_done(s->drop);
    vv_focus(ui, vv_lookup(ui, s->wire.key), false);
    return true;
}

static bool panel(Vivid *ui, const VividEvent *e, void *context) {
    const Shell *s = context;
    if (e->kind != VV_OUTSIDE && e->kind != VV_DISMISS) return e->kind == VV_PRESS;
    if (e->kind == VV_OUTSIDE && vivid_key_hovered(ui, button_key(s->wire.key))) return false;
    vv_date_done(s->drop);
    return true;
}

static void tool(Vivid *ui, VividId parent, const Shell *s, VividKey key, const char *icon, const char *label,
                 float side, VividHandler handler) {
    const VividTheme *t = vivid_theme(ui);
    const bool lit = !s->wire.disabled && vivid_key_hovered(ui, key);
    const VividId id = VV_NODE(ui, parent, .role = VV_BUTTON, .id = key, .label = label, .width = side,
        .height = side, .rigid = true, .align = VV_CENTER, .justify = VV_CENTER,
        .radius = vv_corner(t, VV_SCALE_AUTO), .focusable = true, .tab_index = VV_KEEP_FOCUS, .no_ring = true,
        .disabled = s->wire.disabled, .handler = handler, .context = (void *)(uintptr_t)s,
        .fill = lit ? t->hover : (VividColor){0}, .margin = {0, 4, 0, 0},
        .cursor = s->wire.disabled ? VV_CURSOR_AUTO : VV_CURSOR_ARROW);
    vv_icon(ui, id, icon, roundf(side * 0.6f), lit ? t->text : t->dimmed);
}

VividId vv_date_field(Vivid *ui, VividId parent, VividNode box, VvDrop *d, VvDateField p) {
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics m = vv_metrics(p.size);
    const VividKey key = p.wire.key, shown = vivid_key(p.text);
    const Shell made = {p.wire, d, p.commit, p.context};
    const Shell *s = vivid_copy(ui, &made, sizeof(made));
    if (!s) return VV_NONE;
    if (p.wire.disabled) d->open = d->typed = false;
    if (!d->typed && (d->stale || d->shown != shown)) {
        if (strcmp(vivid_editor_text(d->editor), p.text)) vivid_editor_set(d->editor, p.text);
        d->shown = shown;
        d->stale = false;
        d->wrong = VV_TYPED_OK;
    }
    box.disabled = p.wire.disabled;
    box.fade = p.wire.disabled ? 0.4f : 0;
    const char *name = p.field.label ? p.field.label : box.label ? box.label : p.placeholder;
    box.label = NULL;
    const VividId inner = vv_field(ui, parent, box, p.field);
    VividNode n = vv_frame(t, d->open || vivid_key_focused(ui, key), p.field.error, p.size, p.radius);
    n.id = vivid_subkey(key, "frame");
    const VividId frame = vivid_node(ui, inner, n);
    VvWire typing = p.wire;
    typing.action = 0;
    typing.on = entry;
    typing.context = (void *)(uintptr_t)s;
    vv_entry(ui, frame, &typing, (VvEntry){.label = name, .placeholder = p.placeholder,
             .editor = d->editor, .text = m.text, .pad = m.pad - 6});
    if (p.clearable && !p.wire.disabled && vivid_editor_length(d->editor))
        tool(ui, frame, s, vivid_subkey(key, "clear"), "x", "Clear", m.height - 14, clear);
    tool(ui, frame, s, button_key(key), p.icon, p.open_label, m.height - 12, toggle);
    if (!d->open) return VV_NONE;
    VividNode popup = vv_panel(ui, inner, vivid_subkey(key, "panel"));
    popup.role = VV_DIALOG;
    popup.label = p.open_label;
    popup.anchor_to = n.id;
    popup.trap = true;
    popup.handler = panel;
    popup.context = (void *)(uintptr_t)s;
    return vivid_node(ui, inner, popup);
}
