#include "tabs.h"

typedef struct { const VividTheme *theme; const VividTabs *p; VividColor color, fill; float size; } Look;

static VividNode shape(Vivid *ui, const Look *l, VividKey key, bool on, bool disabled) {
    const VividTheme *t = l->theme;
    const bool lit = !disabled && !on && vivid_key_hovered(ui, key), across = l->p->vertical;
    const float r = vv_corner(t, VV_SCALE_AUTO);
    VividNode n = {.id = key, .role = VV_TAB_ITEM, .align = VV_STRETCH, .justify = VV_CENTER,
        .ring = t->primary, .disabled = disabled, .fade = disabled ? 0.45f : 0, .checked = on,
        .focusable = true, .rigid = !l->p->full, .min_height = l->size * 2.6f};
    if (l->p->full) n.width = across ? 0 : VV_FLEX(1);
    if (l->p->style == VV_TABS_PILLS) {
        n.radius = r;
        n.fill = on ? l->fill : lit ? t->hover : (VividColor){0};
    } else if (l->p->style == VV_TABS_OUTLINE) {
        n.corners = across ? (VividCorners){r, 0, 0, r} : (VividCorners){r, r, 0, 0};
        n.outline = on ? t->border : (VividColor){0};
        n.borders = across ? (VividEdges){1, 0, 1, 1} : (VividEdges){1, 1, 0, 1};
        n.fill = on ? t->surface : lit ? t->hover : (VividColor){0};
    } else {
        n.corners = across ? (VividCorners){r, 0, 0, r} : (VividCorners){r, r, 0, 0};
        n.fill = lit ? t->hover : (VividColor){0};
    }
    return n;
}

static void tab(Vivid *ui, VividId parent, const Look *l, const VvTabs *s, size_t i, bool stop) {
    const VividTheme *t = l->theme;
    const VividTab *from = &l->p->tabs[i];
    const bool on = s->active == (int64_t)i, pill = l->p->style == VV_TABS_PILLS;
    VividNode n = shape(ui, l, s->tabs[i], on, l->p->disabled || from->disabled);
    n.label = from->label;
    n.index = (int64_t)i;
    n.handler = vv_tabs_event;
    n.context = (void *)(uintptr_t)s;
    n.tab_index = stop ? 0 : -1;
    const VividId box = vivid_node(ui, parent, n);
    if (box == VV_NONE) return;
    const VividId id = VV_NODE(ui, box, .flow = VV_ROW, .align = VV_CENTER, .gap = 8,
        .justify = l->p->vertical ? VV_START : VV_CENTER, .pad = VV_XY(l->size * 1.15f, l->size * 0.58f));
    const VividColor ink = pill && on ? vv_readable(l->fill) : on ? t->text : t->dimmed;
    if (!vv_unset(from->dot))
        VV_NODE(ui, id, .width = 6, .height = 6, .radius = 3, .rigid = true,
            .fill = vivid_tone(ui, from->dot));
    vv_icon(ui, id, from->icon, l->size + 2, ink);
    if (from->label) {
        VividNode text = vv_line(t, from->label, l->size, ink);
        text.weight = on ? 600 : 500;
        vivid_node(ui, id, text);
    }
    if (from->modified)
        VV_NODE(ui, id, .width = 6, .height = 6, .radius = 3, .rigid = true,
            .fill = pill && on ? ink : l->color);
    if (l->p->style != VV_TABS_LINE) return;
    VividNode line = {.absolute = true, .fill = l->color, .hit = VV_HIT_NONE};
    if (l->p->vertical) { line.x_fraction = 1; line.width = 2; line.height_fraction = 1; }
    else { line.y_fraction = 1; line.height = 2; line.width_fraction = 1; }
    if (on) vivid_node(ui, box, line);
}

VividId vivid_tabs(Vivid *ui, VividId parent, VividTabs p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "tabs");
    VvTabs *s = vv_tabs_copy(ui, VV_WIRE(key, p), p.tabs, p.count, p.active);
    if (!s) return VV_NONE;
    s->vertical = p.vertical;
    s->manual = p.manual;
    const Look look = {t, &p, vv_solid(t, p.color), vv_filled(t, p.color).fill, vv_letters(t, p.size, VV_SM)};
    VividNode root = {.id = key, .width = VV_FILL, .flow = p.vertical ? VV_ROW : VV_COLUMN,
        .align = VV_STRETCH, .gap = 12};
    VV_PLACE(root, p);
    const VividId id = vivid_node(ui, parent, root);
    VividNode view = {.rigid = true};
    vv_tabs_strip(ui, s, &view);
    const VividId scroll = vivid_node(ui, id, view);
    VividNode list = {.role = VV_TAB_LIST, .label = p.label, .flow = p.vertical ? VV_COLUMN : VV_ROW,
        .align = VV_STRETCH, .justify = p.justify, .grow = 1,
        .gap = p.style == VV_TABS_PILLS ? 6 : 0, .rigid = true};
    if (p.style != VV_TABS_PILLS) {
        list.outline = t->border;
        list.borders = p.vertical ? (VividEdges){.right = 1} : (VividEdges){.bottom = 1};
    }
    const VividId tabs = vivid_node(ui, scroll, list);
    const size_t stop = vv_tabs_stop(ui, s);
    for (size_t i = 0; i < s->count && tabs != VV_NONE; ++i) tab(ui, tabs, &look, s, i, i == stop);
    return VV_NODE(ui, id, .id = vivid_indexkey(vivid_subkey(key, "panel"), (uint64_t)s->active + 1),
        .align = VV_STRETCH, .gap = 8, .grow = 1);
}
