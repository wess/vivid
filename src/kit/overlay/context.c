#include "items.h"

typedef struct { VividKey key; const VividMenuItem *items; size_t count; } Area;

static bool open(Vivid *ui, const Area *a, VividPoint at, bool first) {
    VvMenuState *s = vv_menu_state(ui, a->key);
    if (!s) return false;
    vv_menu_open(s);
    s->point = at;
    if (first) vv_menu_first(s, a->items, a->count);
    ui->dirty = true;
    return true;
}

static bool ask(Vivid *ui, const VividEvent *e, void *context) {
    return e->kind == VV_MENU && open(ui, context, (VividPoint){e->x, e->y}, !e->button);
}

bool vivid_contextmenu_show(Vivid *ui, const char *key, VividPoint point) {
    const VividId id = ui && !ui->building && key ? vv_lookup(ui, vivid_key(key)) : 0;
    const VividNode *d = id ? &ui->nodes[id].desc : NULL;
    return d && d->handler == ask && isfinite(point.x) && isfinite(point.y) &&
        open(ui, d->context, point, ui->focus_visible);
}

static VvMenuState *shown(Vivid *ui, const char *key) {
    VvMenuState *s = ui && key && *key ? vv_menu_state(ui, vivid_key(key)) : NULL;
    return s && s->open && s->frame + 1 >= ui->frame ? s : NULL;
}

bool vivid_contextmenu_shown(Vivid *ui, const char *key) { return shown(ui, key) != NULL; }

bool vivid_contextmenu_close(Vivid *ui, const char *key) {
    VvMenuState *s = ui && !ui->building ? shown(ui, key) : NULL;
    if (!s) return false;
    s->open = false;
    ui->dirty = true;
    return true;
}

VividId vivid_contextmenu(Vivid *ui, VividId parent, VividContextMenu p) {
    const VividKey key = VV_KEYED(ui, parent, p, "Context menu");
    VvMenuState *s = vv_menu_state(ui, key);
    if (!s) return VV_NONE;
    p.items = vv_items(ui, p.items, &p.count, VV_MENU_DEPTH);
    const bool usable = !p.disabled && p.count;
    if (!usable || s->frame + 1 < ui->frame) s->open = false;
    VividNode n = {.id = key, .align = VV_STRETCH, .focusable = usable && p.focusable, .radius = 4,
                   .ring = vivid_theme(ui)->primary};
    if (usable) {
        n.handler = ask;
        n.context = vivid_copy(ui, &(Area){key, p.items, p.count}, sizeof(Area));
    }
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    vv_menu_panels(ui, parent, s, (VvMenuPanel){.wire = VV_WIRE(key, p), .items = p.items, .count = p.count,
        .size = p.size, .anchor = VV_AT_POINT, .width = p.menu_width});
    return id;
}
