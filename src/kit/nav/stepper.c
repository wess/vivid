#include "../kit.h"
#include <vivid/kit/nav.h>

typedef enum { DONE, CURRENT, AHEAD } Stage;

static void circle(Vivid *ui, VividId step, const VividOption *option, size_t i,
                   Stage stage, const VvSurface *s) {
    const VividTheme *t = vivid_theme(ui);
    const VividColor ink = stage == AHEAD ? t->dimmed : s->ink;
    const VividId id = VV_NODE(ui, step, .width = 30, .height = 30, .rigid = true, .radius = 15,
        .align = VV_CENTER, .justify = VV_CENTER, .fill = stage == AHEAD ? t->surface : s->fill,
        .border = stage == AHEAD, .outline = t->border);
    if (stage == DONE) { vv_icon(ui, id, "check", 16, ink); return; }
    if (vv_icon_drawn(option->icon)) { vv_icon(ui, id, option->icon, 16, ink); return; }
    VividNode number = vv_line(t, vivid_format(ui, "%zu", i + 1), t->text_size[1], ink);
    number.weight = 600;
    vivid_node(ui, id, number);
}

VividId vivid_stepper(Vivid *ui, VividId parent, VividStepper p) {
    static const char *const stages[] = {"done", "current", "not started"};
    const VividTheme *t = vivid_theme(ui);
    const VvSurface s = vv_surface(t, p.color, VV_FILLED);
    VividNode n = {.role = VV_LIST, .flow = VV_ROW, .align = VV_CENTER, .gap = 8};
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.tooltip);
    VV_PLACE(n, p);
    const VividId row = vivid_node(ui, parent, n);
    for (size_t i = 0; p.steps && i < p.count; ++i) {
        const VividOption *o = &p.steps[i];
        const Stage stage = (int64_t)i < p.active ? DONE : (int64_t)i == p.active ? CURRENT : AHEAD;
        const char *label = o->label ? o->label : "";
        const VividId step = VV_NODE(ui, row, .role = VV_LIST_ITEM,
            .label = vivid_format(ui, "%s, %s", label, stages[stage]), .flow = VV_ROW, .align = VV_CENTER,
            .gap = 8, .checked = stage == CURRENT);
        if (step == VV_NONE) break;
        circle(ui, step, o, i, stage, &s);
        const VividId words = VV_NODE(ui, step, .gap = 1);
        VividNode name = vv_line(t, label, t->text_size[1], stage == AHEAD ? t->dimmed : t->text);
        name.weight = 500;
        name.ellipsis = true;
        vivid_node(ui, words, name);
        if (o->detail) {
            VividNode detail = vv_line(t, o->detail, t->text_size[0], t->dimmed);
            detail.ellipsis = true;
            vivid_node(ui, words, detail);
        }
        if (i + 1 < p.count)
            VV_NODE(ui, row, .width = VV_FLEX(1), .min_width = 24, .height = 2, .radius = 1,
                .fill = stage == DONE ? s.fill : t->border);
    }
    return row;
}
