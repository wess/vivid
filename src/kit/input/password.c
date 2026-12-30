#include "input.h"

typedef struct { bool shown, begun; } Eye;

static bool flip(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind != VV_PRESS) return false;
    Eye *eye = vivid_state(ui, *(const VividKey *)context, sizeof(*eye), NULL);
    if (eye) eye->shown = !eye->shown;
    return true;
}

VividId vivid_passwordinput(Vivid *ui, VividId parent, VividPasswordInput p) {
    const VvMetrics m = vv_metrics(p.size);
    const float pad = m.pad - 6;
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label ? p.label : p.placeholder), p);
    const VividKey kept = vivid_subkey(wire.key, "eye");
    Eye *eye = vivid_state(ui, kept, sizeof(*eye), NULL);
    if (!eye) return VV_NONE;
    if (!eye->begun) *eye = (Eye){p.visible, true};
    VividNode box = {.fade = p.disabled ? 0.4f : 0, .disabled = p.disabled};
    VV_PLACE_INPUT(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    const VividId frame = vivid_node(ui, inner, vv_box_frame(ui, wire.key, p.error,
        p.disabled, p.size, p.radius));
    if (p.icon) {
        const VividId slot = VV_NODE(ui, frame, .pad = {0, 0, 0, pad}, .rigid = true);
        vv_icon(ui, slot, p.icon, m.text + 2, vivid_theme(ui)->dimmed);
    }
    vv_box(ui, frame, &wire, (VvBox){.characters = p.max_length, .reveal = eye->shown, .entry = {
        .label = VV_NAME(p), .value = p.value, .placeholder = p.placeholder, .editor = p.editor,
            .text = m.text, .pad = p.icon ? 8 : pad, .options = {.readonly = p.readonly, .limit = p.limit,
            .secret = true}, .autofocus = p.autofocus}});
    vv_tool(ui, frame, vivid_subkey(wire.key, "reveal"), (VvTool){
        .icon = eye->shown ? "eye-off" : "eye", .label = eye->shown ? "Hide text" : "Show text",
            .side = m.height - 12, .glyph = m.text + 2, .disabled = p.disabled, .tab = true, .margin = {0, 5,
            0, 0}}, flip, vivid_copy(ui, &kept, sizeof(kept)));
    return inner;
}
