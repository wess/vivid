#include "../data.h"

static unsigned digits(size_t n) {
    unsigned count = 1;
    while (n >= 10) { n /= 10; count++; }
    return count;
}

VividId vivid_list(Vivid *ui, VividId parent, VividList p) {
    const VividTheme *t = vivid_theme(ui);
    const float size = vv_letters(t, p.size, VV_MD), line = roundf(size * 1.4f);
    const VividColor ink = vivid_tone(ui, vv_or(p.color, t->dimmed));
    if (!p.items) p.count = 0;
    const size_t start = p.start ? p.start : 1, last = p.count > SIZE_MAX -
        start ? SIZE_MAX : start + p.count;
    const float marker = p.ordered ? size * (0.62f * (float)digits(last - 1) + 0.35f) : size * 1.2f;
    VividNode n = {.role = VV_LIST, .align = VV_STRETCH, .gap = vv_space(t, p.gap, VV_XS)};
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, "list");
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    for (size_t i = 0; i < p.count && id != VV_NONE; ++i) {
        const VividOption *o = &p.items[i];
        if (o->group && (!i || !p.items[i - 1].group || strcmp(o->group, p.items[i - 1].group)))
            vv_heading(ui, id, o->group);
        const VividId row = VV_NODE(ui, id, .role = VV_LIST_ITEM, .flow = VV_ROW, .gap = 8,
            .fade = o->disabled ? 0.5f : 0);
        const VividId mark = VV_NODE(ui, row, .flow = VV_ROW, .width = marker, .height = line, .rigid = true,
            .align = VV_CENTER, .justify = p.ordered ? VV_ALIGN_END : VV_CENTER);
        const char *icon = o->icon ? o->icon : p.icon;
        if (icon) vv_icon(ui, mark, icon, roundf(size * 1.1f), ink);
        else if (p.ordered) vivid_node(ui, mark, vv_line(t, vivid_format(ui, "%zu.", start + i), size, ink));
        else
            VV_NODE(ui, mark, .width = roundf(size * 0.36f), .height = roundf(size * 0.36f), .radius = size,
                .fill = ink, .rigid = true);
        const VividId texts = VV_NODE(ui, row, .grow = 1, .gap = 2, .align = VV_STRETCH);
        VividNode label = vv_line(t, o->label, size, t->text),
            detail = vv_line(t, o->detail, size * 0.86f, t->dimmed);
        label.line_height = detail.line_height = 1.4f;
        label.wrap = detail.wrap = true;
        vivid_node(ui, texts, label);
        if (o->detail) vivid_node(ui, texts, detail);
    }
    return id;
}
