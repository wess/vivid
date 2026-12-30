#include "input.h"

typedef struct { VvWire wire; VividEditor *editor; bool submit; } Area;

static bool first(Vivid *ui, const VividEvent *e, void *context) {
    const Area *a = context;
    if (e->kind != VV_KEY_DOWN || e->keyboard != VV_ENTER || (e->modifiers & VV_ALT)) return false;
    const VividRange marked = vivid_editor_marked(a->editor);
    if (marked.anchor != marked.head) return false;
    const bool command = e->modifiers & VV_COMMAND;
    if (!command && (!a->submit || (e->modifiers & (VV_SHIFT | VV_CONTROL | VV_SUPER)))) return false;
    return vv_send_text(ui, &a->wire, (VividEvent){.kind = VV_SUBMIT}, a->editor) || a->submit;
}

VividId vivid_textarea(Vivid *ui, VividId parent, VividTextArea p) {
    enum { PAD = 8, MOST = 10000 };
    const VvMetrics m = vv_metrics(p.size);
    const float line = m.text * 1.5f;
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label ? p.label : p.placeholder), p);
    const unsigned rows = p.rows > MOST ? MOST : p.rows ? p.rows : 3;
    const unsigned most = p.max_rows > MOST ? MOST : p.max_rows;
    Area *a = vivid_copy(ui, &(Area){wire, NULL, p.submit}, sizeof(*a));
    if (!a) return VV_NONE;
    VividNode box = {.fade = p.disabled ? 0.4f : 0, .disabled = p.disabled};
    VV_PLACE_INPUT(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    VividNode n = vv_box_frame(ui, wire.key, p.error, p.disabled, p.size, p.radius);
    const float least = line * (float)rows, edges = 2 * PAD;
    n.align = VV_STRETCH;
    n.radius = fminf(n.radius, m.height / 2);
    n.height = p.height != 0 ? VV_FLEX(1) : p.autosize ? 0 : least + edges;
    n.min_height = p.autosize ? least + edges : 0;
    n.max_height = p.autosize && most ? line * (float)(most > rows ? most : rows) + edges : 0;
    const VividId frame = vivid_node(ui, inner, n);
    const VividId scroll = VV_NODE(ui, frame, .role = VV_SCROLL, .id = vivid_subkey(wire.key, "scroll"),
        .keep_scroll = true, .width = VV_FLEX(1), .align = VV_STRETCH, .pad = {PAD, 0, PAD, 0});
    a->editor = vv_box(ui, scroll, &wire, (VvBox){.characters = p.max_length, .first = first, .context = a,
            .area = least, .entry = {
        .label = VV_NAME(p), .value = p.value, .placeholder = p.placeholder, .editor = p.editor,
            .text = m.text, .pad = m.pad - 6, .options = {.multiline = true, .readonly = p.readonly,
            .limit = p.limit}, .autofocus = p.autofocus, .mono = p.mono}});
    return inner;
}
