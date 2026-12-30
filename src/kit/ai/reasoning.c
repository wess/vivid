#include "ai.h"
#include <vivid/kit/markdown.h>

static bool link(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind == VV_URL) vv_send(ui, context, (VividEvent){.kind = VV_URL, .text = e->text});
    return true;
}

VividId vivid_reasoning(Vivid *ui, VividId parent, VividReasoning p) {
    const VividTheme *t = vivid_theme(ui);
    const char *label = p.label ? p.label : p.streaming ? "Thinking\u2026" : "Reasoning";
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, "Reasoning"), p);
    VividNode n = {.gap = 6, .align = VV_STRETCH, .fade = p.disabled ? 0.5f : 0};
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, parent, n);
    const VividId head = vv_folder(ui, box, &wire, (VvFolder){.label = label, .open = p.open,
        .live = true, .hug = true});
    if (head == VV_NONE) return head;
    const float size = t->text_size[0], icon = size + 2;
    const VividColor ink = vv_wired(&wire) && vivid_key_hovered(ui, wire.key) ? t->text : t->dimmed;
    if (p.action || p.on) vv_icon(ui, head, p.open ? "chevron-down" : "chevron-right", icon, ink);
    vv_icon(ui, head, "brain", icon, ink);
    vivid_node(ui, head, vv_line(t, label, size, ink));
    if (!p.open || !p.text || !*p.text) return box;
    const VividId inner = VV_NODE(ui, box, .align = VV_STRETCH, .pad = {0, 0, 0, 10},
        .borders = {0, 0, 0, 2}, .outline = t->border);
    vivid_markdownview(ui, inner, (VividMarkdownView){.text = p.text, .id = vivid_subkey(wire.key, "text"),
        .label = label, .size = p.size, .ink = t->dimmed, .on = p.action || p.on ? link : NULL,
        .context = vivid_copy(ui, &wire, sizeof(wire)), .disabled = p.disabled});
    return box;
}
