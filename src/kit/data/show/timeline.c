#include "../data.h"

VividId vivid_timeline(Vivid *ui, VividId parent, VividTimeline p) {
    const VividTheme *t = vivid_theme(ui);
    const float size = vv_letters(t, p.size, VV_SM), line = roundf(size * 1.4f);
    if (!p.items) p.count = 0;
    bool icons = false;
    for (size_t i = 0; i < p.count; ++i) icons |= p.items[i].icon != NULL;
    const float rail = icons ? 26 : 20, dot = icons ? 24 : 14;
    VividNode n = {.role = VV_LIST, .align = VV_STRETCH};
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, "timeline");
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    for (size_t i = 0; i < p.count && id != VV_NONE; ++i) {
        const VividMoment *m = &p.items[i];
        const bool reached = p.active >= 0 && i <= (uint64_t)p.active, end = i + 1 == p.count;
        const bool passed = p.active >= 0 && i < (uint64_t)p.active;
        const VividColor color = vv_solid(t, vv_or(m->color, p.color));
        const VividId row = VV_NODE(ui, id, .role = VV_LIST_ITEM, .flow = VV_ROW,
            .gap = 10, .align = VV_STRETCH);
        const VividId side = VV_NODE(ui, row, .width = rail, .rigid = true, .align = VV_CENTER);
        const VividId mark = VV_NODE(ui, side, .width = dot, .height = dot, .rigid = true, .radius = dot,
            .align = VV_CENTER, .justify = VV_CENTER, .margin = {.top = fmaxf(0, (line - dot) / 2)},
            .border = 2, .fill = reached ? color : t->surface, .outline = reached ? color : t->border);
        vv_icon(ui, mark, m->icon, 13, reached ? vv_readable(color) : t->dimmed);
        if (!end)
            VV_NODE(ui, side, .width = 2, .grow = 1, .min_height = 12, .fill = passed ? color : t->border);
        const VividId texts = VV_NODE(ui, row, .grow = 1, .gap = 2, .align = VV_STRETCH,
                                      .pad = {.top = fmaxf(0, (dot - line) / 2), .bottom = end ? 0 : 18});
        VividNode title = vv_line(t, m->title, size, t->text);
        VividNode note = vv_line(t, m->note, size * 0.86f, t->dimmed),
            when = vv_line(t, m->time, size * 0.86f, t->dimmed);
        title.weight = 600;
        title.line_height = note.line_height = when.line_height = 1.4f;
        title.wrap = note.wrap = true;
        vivid_node(ui, texts, title);
        if (m->note) vivid_node(ui, texts, note);
        if (m->time) vivid_node(ui, texts, when);
    }
    return id;
}
