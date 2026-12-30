#include "rove.h"

#include <vivid/kit/nav.h>

typedef struct { VvWire wire; VvRove rove; } Trail;

static bool follow(Vivid *ui, const VividEvent *e, void *context) {
    const Trail *t = context;
    if (e->kind != VV_PRESS) return vv_rove_key(ui, &t->rove, e);
    VvWire wire = t->wire;
    wire.index = e->index;
    return vv_send(ui, &wire, (VividEvent){.kind = VV_PRESS, .value = 1});
}

static void divide(Vivid *ui, VividId row, const char *separator, float size) {
    const VividTheme *t = vivid_theme(ui);
    if (!separator) separator = "/";
    if (vivid_icon_known(separator)) vv_icon(ui, row, separator, size, t->dimmed);
    else vivid_node(ui, row, vv_line(t, separator, size, t->dimmed));
}

VividId vivid_breadcrumbs(Vivid *ui, VividId parent, VividBreadcrumbs p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, "Breadcrumbs");
    const float size = vv_letters(t, p.size, VV_SM);
    const size_t count = p.items && p.count <= VV_MAX_NODES ? p.count : 0;
    const Trail made = {VV_WIRE(key, p), vv_rove(ui, count ? count - 1 : 0)};
    Trail *trail = vivid_copy(ui, &made, sizeof(made));
    VividNode n = {.role = VV_LIST, .label = "Breadcrumbs", .id = key, .flow = VV_ROW, .align = VV_CENTER,
        .gap = 8, .row_gap = 4, .wrap = true};
    VV_PLACE(n, p);
    const VividId row = vivid_node(ui, parent, n);
    if (!trail) return row;
    const bool live = !p.disabled && (p.action || p.on);
    size_t first = count;
    for (size_t i = 0; i < made.rove.count; ++i) {
        made.rove.keys[i] = vivid_indexkey(key, i);
        if (first == count && live && !p.items[i].disabled) first = i;
    }
    const size_t stop = vv_rove_stop(ui, &made.rove, first);
    for (size_t i = 0; i < count; ++i) {
        const VividOption *item = &p.items[i];
        const bool last = i + 1 == count, link = live && !last && !item->disabled;
        const VividKey own = link ? made.rove.keys[i] : 0;
        const VividColor ink = last || vivid_key_hovered(ui, own) ? t->text : t->dimmed;
        if (i) divide(ui, row, p.separator, size);
        VividNode crumb = {.flow = VV_ROW, .align = VV_CENTER, .gap = 5, .radius = 3, .ring = t->primary};
        if (link) {
            crumb.role = VV_LINK;
            crumb.label = item->label;
            crumb.id = own;
            crumb.index = (int64_t)i;
            crumb.focusable = true;
            crumb.tab_index = i == stop ? 0 : -1;
            crumb.cursor = VV_CURSOR_POINTER;
            crumb.handler = follow;
            crumb.context = trail;
        }
        const VividId id = vivid_node(ui, row, crumb);
        vv_icon(ui, id, item->icon, size + 2, ink);
        VividNode text = vv_line(t, item->label ? item->label : "", size, ink);
        text.weight = last ? 600 : 0;
        text.ellipsis = true;
        vivid_node(ui, id, text);
    }
    return row;
}
