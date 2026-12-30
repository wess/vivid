#include "ai.h"

static void count(Vivid *ui, VividId parent, const VividTheme *t, float size,
                  const char *what, uint64_t tokens) {
    char text[VV_COUNT_TEXT];
    vivid_node(ui, parent, vv_line(t, vivid_format(ui, "%s %s", what, vv_count_text(text, tokens)), size,
        t->dimmed));
}

VividId vivid_cost(Vivid *ui, VividId parent, VividCost p) {
    const VividTheme *t = vivid_theme(ui);
    const float size = vv_letters(t, p.size, VV_XS);
    VividNode n = {.gap = 2, .align = VV_START};
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.label ? p.label : "Cost");
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, parent, n);
    const VividId line = VV_NODE(ui, box, .flow = VV_ROW, .align = VV_CENTER, .gap = 6);
    vv_icon(ui, line, "coins", size + 2, t->dimmed);
    if (p.label) vivid_node(ui, line, vv_line(t, p.label, size, t->dimmed));
    char text[VV_COST_TEXT];
    vivid_node(ui, line, vv_line(t, vivid_cost_text(text, vivid_usage_cost(p.usage, p.pricing)), size,
        t->text));
    if (!p.breakdown) return box;
    const VividId kinds = VV_NODE(ui, box, .flow = VV_ROW, .gap = 10, .wrap = true, .row_gap = 2);
    count(ui, kinds, t, size, "In", p.usage.input);
    count(ui, kinds, t, size, "Out", p.usage.output);
    if (p.usage.cached) count(ui, kinds, t, size, "Cached", p.usage.cached);
    return box;
}
