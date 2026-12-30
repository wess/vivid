#include "../kit.h"

static VividColor words(const VividTheme *t, VividColor color) {
    return color.a < 0 && color.r < VV_TONE_TEXT ? vv_ink(t, color) : vv_solid(t, color);
}

static VividColor usual(const Vivid *ui, VividId parent, bool dimmed) {
    VividColor ink = dimmed ? vivid_theme(ui)->dimmed : vivid_theme(ui)->text;
    vv_button_inside(ui, parent, &ink);
    return ink;
}

VividId vivid_label(Vivid *ui, VividId parent, VividLabel p) {
    const VividTheme *t = vivid_theme(ui);
    VividNode n = vv_line(t, p.text ? p.text : "", vv_letters(t, p.size, VV_MD),
                          vv_unset(p.color) ? usual(ui, parent, p.dimmed) : words(t, p.color));
    n.line_height = t->line_height;
    n.weight = p.weight;
    n.bold = p.bold;
    n.italic = p.italic;
    n.underline = p.underline;
    n.strike = p.strike;
    n.wrap = !p.nowrap;
    n.max_lines = p.nowrap ? 1 : p.lines;
    n.ellipsis = p.nowrap || p.lines;
    n.text_align = p.align;
    n.spans = p.spans;
    n.span_count = p.span_count;
    if (p.mono) n.font = vv_mono(t);
    if (p.key || p.id || p.tooltip || p.action) n.id = VV_KEYED(ui, parent, p, p.text);
    VV_PLACE(n, p);
    return vivid_node(ui, parent, n);
}

VividId vivid_title(Vivid *ui, VividId parent, VividTitle p) {
    static const float sizes[] = {34, 26, 22, 18, 16, 14};
    const VividTheme *t = vivid_theme(ui);
    const unsigned order = p.order < 1 ? 1 : p.order > 6 ? 6 : p.order;
    VividNode n = vv_line(t, p.text ? p.text : "", sizes[order - 1],
        vv_unset(p.color) ? usual(ui, parent, false) : words(t, p.color));
    n.role = VV_HEADING;
    n.bold = n.wrap = true;
    n.max_lines = p.lines;
    n.ellipsis = p.lines;
    n.text_align = p.align;
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.text);
    VV_PLACE(n, p);
    return vivid_node(ui, parent, n);
}
