#include "surface.h"

typedef struct { VividColor color; bool vertical; } Rule;

static void dashes(Vivid *ui, VividRect r, void *context) {
    const Rule *rule = context;
    const float x = r.x + r.w / 2, y = r.y + r.h / 2;
    if (rule->vertical)
        vivid_draw_dashes(ui, (VividPoint){x, r.y}, (VividPoint){x, r.y + r.h}, 1, 4, rule->color);
    else vivid_draw_dashes(ui, (VividPoint){r.x, y}, (VividPoint){r.x + r.w, y}, 1, 4, rule->color);
}

static VividNode line(Vivid *ui, VividDivider p, VividColor color) {
    const Rule made = {color, p.vertical};
    VividNode n = {.role = VV_SEPARATOR, .self = VV_SELF_STRETCH, .rigid = true};
    if (p.vertical) n.width = 1;
    else n.height = 1;
    if (!p.dashed) n.fill = color;
    else { n.paint = dashes; n.paint_context = vivid_copy(ui, &made, sizeof(made)); }
    return n;
}

VividId vivid_divider(Vivid *ui, VividId parent, VividDivider p) {
    const VividTheme *t = vivid_theme(ui);
    const VividColor color = vv_unset(p.color) ? t->border : vv_solid(t, p.color);
    const bool labelled = p.label && *p.label;
    VividNode n = labelled ? (VividNode){.role = VV_SEPARATOR, .label = p.label,
        .flow = p.vertical ? VV_COLUMN : VV_ROW, .align = VV_CENTER, .gap = t->spacing[1],
        .self = VV_SELF_STRETCH} : line(ui, p, color);
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.label);
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    if (!labelled) return id;
    VividNode half = line(ui, p, color);
    half.role = VV_GROUP;
    half.self = VV_SELF_CENTER;
    half.rigid = false;
    if (p.vertical) half.height = VV_FILL;
    else half.width = VV_FILL;
    vivid_node(ui, id, half);
    vivid_node(ui, id, vv_line(t, p.label, t->text_size[1], t->dimmed));
    vivid_node(ui, id, half);
    return id;
}
