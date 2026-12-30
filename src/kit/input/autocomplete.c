#include "input.h"

typedef struct {
    VvWire wire;
    VividEditor *editor;
    VvPicks picks;
    size_t most;
    bool loose, eager;
} Suggest;

enum { LATER = -2 };

static VvList *list(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "list"), sizeof(VvList), NULL);
}

static void match(Vivid *ui, Suggest *s, VvList *l, bool restart) {
    const char *text = vivid_editor_text(s->editor);
    if (restart && !s->picks.all) { l->at = LATER; return; }
    if (*text || s->eager) vv_picks_match(ui, &s->picks, text, s->most);
    else s->picks.count = 0;
    if (restart) { l->at = s->loose ? -1 : vv_picks_first(&s->picks); l->scroll = true; }
    if (l->at >= (int64_t)s->picks.count) l->at = -1;
}

static bool submit(Vivid *ui, const Suggest *s, const char *text, int64_t index) {
    VvWire wire = s->wire;
    wire.index = index;
    return vv_send(ui, &wire, (VividEvent){.kind = VV_SUBMIT, .text = text});
}

static bool adopt(Vivid *ui, Suggest *s, VvList *l, int64_t at) {
    l->open = false;
    ui->dirty = true;
    if (at < 0 || (size_t)at >= s->picks.count || s->picks.shown[at].disabled) return true;
    const VvPick pick = s->picks.shown[at];
    if (strcmp(pick.label, vivid_editor_text(s->editor))) {
        vivid_editor_replace(s->editor, 0, vivid_editor_length(s->editor), pick.label);
        vv_send(ui, &s->wire, (VividEvent){.kind = VV_CHANGE, .text = pick.label});
    }
    submit(ui, s, pick.label, pick.index);
    return true;
}

static bool first(Vivid *ui, const VividEvent *e, void *context) {
    Suggest *s = context;
    VvList *l = list(ui, s->wire.key);
    if (!l) return false;
    const bool held = e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER);
    switch (e->kind) {
        case VV_CHANGE:
            l->open = true;
            match(ui, s, l, true);
            return false;
        case VV_FOCUS:
            if (e->value > 0) { if (s->eager) { l->open = true; match(ui, s, l, true); } }
            else if (!vv_editmenu_shown(ui, s->wire.key)) l->open = false;
            return false;
        case VV_POINTER_DOWN:
            if (s->eager && e->button == VV_PRIMARY && !l->open) { l->open = true; match(ui, s, l, true); }
            return false;
        case VV_SUBMIT: {
            VvWire wire = s->wire;
            wire.index = VV_NO_OPTION;
            return vv_send_text(ui, &wire, (VividEvent){.kind = VV_SUBMIT}, s->editor);
        }
        case VV_KEY_DOWN: break;
        default: return false;
    }
    if (held) return false;
    const bool arrow = e->keyboard == VV_DOWN || e->keyboard == VV_UP;
    if (arrow && (!l->open || !s->picks.count)) {
        match(ui, s, l, true);
        return l->open = s->picks.count > 0 || !s->picks.all;
    }
    if (!l->open || !s->picks.count) return false;
    if (vv_popup_key(ui, l, e, &s->picks)) return true;
    if (e->keyboard == VV_ESCAPE) { l->open = false; return true; }
    if (e->keyboard == VV_ENTER && l->at >= 0) return adopt(ui, s, l, l->at);
    if (e->keyboard == VV_ENTER) l->open = false;
    return false;
}

static bool pick(Vivid *ui, const VividEvent *e, void *context) {
    Suggest *s = context;
    VvList *l = list(ui, s->wire.key);
    return l && e->kind == VV_PRESS && adopt(ui, s, l, e->index);
}

static bool panel(Vivid *ui, const VividEvent *e, void *context) {
    const Suggest *s = context;
    VvList *l = list(ui, s->wire.key);
    if (!l || (e->kind != VV_OUTSIDE && e->kind != VV_DISMISS)) return false;
    if (e->kind == VV_OUTSIDE && vivid_key_hovered(ui, vv_frame_key(s->wire.key))) return false;
    l->open = false;
    return true;
}

VividId vivid_autocomplete(Vivid *ui, VividId parent, VividAutocomplete p) {
    const VvMetrics m = vv_metrics(p.size);
    const float pad = m.pad - 6;
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label ? p.label : p.placeholder), p);
    VvList *l = list(ui, wire.key);
    const Suggest made = {.wire = wire, .most = p.shown ? p.shown : 8, .loose = p.loose, .eager = p.eager};
    Suggest *s = vivid_copy(ui, &made, sizeof(made));
    if (!l || !s) return VV_NONE;
    const bool focused = !p.disabled && !p.readonly && vv_box_focused(ui, wire.key);
    if (!focused) l->open = false;
    VividNode box = {.fade = p.disabled ? 0.4f : 0, .disabled = p.disabled};
    VV_PLACE_INPUT(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    const VividId frame = vivid_node(ui, inner, vv_box_frame(ui, wire.key, p.error,
        p.disabled, p.size, p.radius));
    if (p.icon) {
        const VividId slot = VV_NODE(ui, frame, .pad = {0, 0, 0, pad}, .rigid = true);
        vv_icon(ui, slot, p.icon, m.text + 2, vivid_theme(ui)->dimmed);
    }
    s->editor = vv_box(ui, frame, &wire, (VvBox){.characters = p.max_length,
        .first = p.readonly ? NULL : first, .context = s, .entry = {.label = VV_NAME(p), .value = p.value,
        .editor = p.editor, .placeholder = p.placeholder ? p.placeholder : "Type…", .text = m.text,
        .pad = p.icon ? 8 : pad, .options = {.readonly = p.readonly, .limit = p.limit},
        .autofocus = p.autofocus}});
    if (!s->editor || !focused) return inner;
    s->picks = vv_picks(ui, p.options, p.count);
    match(ui, s, l, l->at == LATER);
    if (l->open && s->picks.count) vv_popup(ui, inner, (VvPopup){
        .key = wire.key, .anchor = vv_frame_key(wire.key), .options = p.options, .picks = &s->picks,
            .list = l, .size = p.size, .panel = panel, .pick = pick, .context = s});
    return inner;
}
