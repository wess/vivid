#include "../code/highlight.h"

#include <vivid/kit/text.h>

VividId vivid_code(Vivid *ui, VividId parent, VividCode p) {
    const VividTheme *t = vivid_theme(ui);
    const VvSurface s = vv_surface(t, p.color, VV_LIGHT);
    const bool plain = vv_unset(p.color) || p.language;
    const VividColor fill = plain ? vv_code_fill(t) : s.fill;
    const VividKey key = p.key || p.id || p.tooltip || p.block ? VV_KEYED(ui, parent, p, "code") : 0;
    VividNode n = {.id = key, .fill = fill, .radius = t->radius[1], .pad = {2, 6, 2, 6}};
    VividNode text = vv_line(t, p.text ? p.text : "", vv_letters(t, p.size, VV_SM), plain ? t->text : s.ink);
    text.font = vv_mono(t);
    const size_t bytes = strlen(text.text);
    if (!p.block) {
        text.ellipsis = true;
        text.spans = vivid_code_spans(ui, p.language, text.text, bytes, &text.span_count);
        VV_PLACE(n, p);
        const VividId id = vivid_node(ui, parent, n);
        vivid_node(ui, id, text);
        return id;
    }
    text.line_height = 1.5f;
    text.wrap = p.wrap;
    text.rigid = !p.wrap;
    n.pad = (VividEdges){0};
    n.radius = vv_corner(t, VV_SCALE_AUTO);
    n.align = VV_STRETCH;
    VV_PLACE(n, p);
    const VividEdges pad = {t->spacing[0], p.copy ? 38 : t->spacing[1], t->spacing[0], t->spacing[1]};
    const VividId id = vivid_node(ui, parent, n), view = p.wrap ? VV_NODE(ui, id, .pad = pad) : VV_NODE(ui,
        id, .role = VV_SCROLL, .id = vivid_subkey(key, "view"), .flow = VV_ROW, .keep_scroll = true,
        .scroll_both = true, .pad = pad);
    if (p.language) {
        const VividId lines = VV_NODE(ui, view, .align = VV_STRETCH, .rigid = !p.wrap);
        vv_code_text(ui, lines, p.language, vv_code_tokens(ui, p.language, text.text, bytes),
            text.text, bytes, text);
    } else vivid_node(ui, view, text);
    if (p.copy) {
        const VividId corner = VV_NODE(ui, id, .absolute = true, .rigid = true,
            .x_fraction = 1, .x = -6, .y = 6);
        vivid_copybutton(ui, corner, (VividCopyButton){.value = p.text,
            .id = vivid_subkey(key, "copy"), .compact = true});
    }
    return id;
}
