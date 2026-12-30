#include "input.h"

typedef struct { VvWire wire; VividEditor *editor; } Clear;

static bool clear(Vivid *ui, const VividEvent *e, void *context) {
    const Clear *c = context;
    if (e->kind != VV_PRESS) return false;
    vivid_editor_replace(c->editor, 0, vivid_editor_length(c->editor), "");
    vv_send(ui, &c->wire, (VividEvent){.kind = VV_CHANGE, .text = ""});
    vivid_focus_key(ui, c->wire.key);
    return true;
}

VividId vivid_textinput(Vivid *ui, VividId parent, VividTextInput p) {
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics m = vv_metrics(p.size);
    const float pad = m.pad - 6, icon = m.text + 2;
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label ? p.label : p.placeholder), p);
    VividNode box = {.fade = p.disabled ? 0.4f : 0, .disabled = p.disabled};
    VV_PLACE_INPUT(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    const VividId frame = vivid_node(ui, inner, vv_box_frame(ui, wire.key, p.error,
        p.disabled, p.size, p.radius));
    if (p.icon) {
        const VividId slot = VV_NODE(ui, frame, .pad = {0, 0, 0, pad}, .rigid = true);
        vv_icon(ui, slot, p.icon, icon, t->dimmed);
    }
    VividEditor *editor = vv_box(ui, frame, &wire, (VvBox){.characters = p.max_length, .entry = {
        .label = VV_NAME(p), .value = p.value, .placeholder = p.placeholder, .editor = p.editor,
            .text = m.text, .pad = p.icon ? 8 : pad, .options = {.readonly = p.readonly, .limit = p.limit},
            .autofocus = p.autofocus, .mono = p.mono}});
    if (p.clearable && editor && vivid_editor_length(editor) && !p.readonly) {
        const Clear c = {wire, editor};
        vv_tool(ui, frame, vivid_subkey(wire.key, "clear"), (VvTool){.icon = "x", .label = "Clear",
            .side = m.height - 14, .glyph = m.text, .disabled = p.disabled, .margin = {0, p.trailing ? 0 : 6,
            0, 0}}, clear, vivid_copy(ui, &c, sizeof(c)));
    }
    if (p.trailing) {
        const VividId slot = VV_NODE(ui, frame, .pad = {0, pad, 0, 0}, .rigid = true);
        vv_icon(ui, slot, p.trailing, icon, t->dimmed);
    }
    return inner;
}
