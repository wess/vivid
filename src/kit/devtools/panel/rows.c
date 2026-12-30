#include "../devtools.h"

typedef struct {
    uint64_t serial;
    VividKey key, view;
    const uint64_t *ids;
    size_t count;
    uint64_t current;
    VvRun choose, open, point;
    bool (*other)(Vivid *, VvPanel *, const VividEvent *);
} List;
typedef struct { const VvRows *rows; const List *list; } Build;

static size_t find(const List *l, uint64_t id) {
    for (size_t i = 0; id && i < l->count; ++i) if (l->ids[i] == id) return i;
    return SIZE_MAX;
}

static size_t land(const List *l, size_t from, bool back) {
    for (unsigned turn = 0; turn < 2; ++turn, back = !back)
        for (size_t i = from; i < l->count; i = back ? i - 1 : i + 1) if (l->ids[i]) return i;
    return SIZE_MAX;
}

static bool pressed(Vivid *ui, const VividEvent *e, void *context) {
    const List l = *(const List *)context;
    VvPanel *p = vv_dev_panel_find(ui, l.serial);
    if (!p || e->index < 0 || (size_t)e->index >= l.count) return false;
    const uint64_t id = l.ids[e->index];
    if (!id) return false;
    if (e->kind == VV_HOVER && l.point) { l.point(ui, p, e->value > 0 ? id : 0); return false; }
    if (e->kind != VV_POINTER_DOWN || e->button != VV_PRIMARY) return false;
    if (e->clicks == 2 && l.open) l.open(ui, p, id);
    else if (l.choose) l.choose(ui, p, id);
    return true;
}

static bool keyed(Vivid *ui, const VividEvent *e, void *context) {
    const List l = *(const List *)context;
    VvPanel *p = e->kind == VV_KEY_DOWN && e->key == e->target ? vv_dev_panel_find(ui, l.serial) : NULL;
    if (!p) return false;
    if (l.other && l.other(ui, p, e)) return true;
    if (!l.count || (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER | VV_SHIFT))) return false;
    const size_t at = find(&l, l.current), last = l.count - 1;
    const size_t shown = vivid_virtuallist_view(ui, l.view).count, page = shown > 2 ? shown - 1 : 10;
    size_t to = at;
    switch (e->keyboard) {
        case VV_UP: to = at == SIZE_MAX ? last : at ? at - 1 : 0; break;
        case VV_DOWN: to = at == SIZE_MAX ? 0 : at < last ? at + 1 : last; break;
        case VV_PAGE_UP: to = at == SIZE_MAX || at < page ? 0 : at - page; break;
        case VV_PAGE_DOWN: to = at == SIZE_MAX ? 0 : last - at > page ? at + page : last; break;
        case VV_HOME: to = 0; break;
        case VV_END: to = last; break;
        case VV_ENTER: case VV_SPACE:
            if (at == SIZE_MAX || !l.open) return false;
            l.open(ui, p, l.ids[at]);
            return true;
        default: return false;
    }
    const bool back = e->keyboard == VV_UP || e->keyboard == VV_PAGE_UP || e->keyboard == VV_END;
    const size_t row = land(&l, to, back);
    if (row == SIZE_MAX) return true;
    if (l.choose) l.choose(ui, p, l.ids[row]);
    vivid_virtuallist_show(ui, l.view, row && !l.ids[row - 1] && back ? row - 1 : row, VV_SHOW_NEAREST);
    return true;
}

static uint64_t identify(size_t i, void *data) {
    const uint64_t id = ((const Build *)data)->list->ids[i];
    return id ? id : vv_mix(i + 1);
}

static void build(Vivid *ui, VividId parent, size_t i, void *data) {
    const Build *b = data;
    const VvInk *ink = &b->rows->panel->ink;
    const VividKey key = vivid_indexkey(b->list->key, identify(i, data));
    const bool on = b->list->ids[i] && b->list->ids[i] == b->list->current && !b->rows->plain;
    const VividColor rest = b->rows->striped && i % 2 ? ink->stripe : (VividColor){0};
    const VividId id = VV_NODE(ui, parent, .id = key, .index = (int64_t)i,
        .flow = b->rows->varied ? VV_COLUMN : VV_ROW, .align = b->rows->varied ? VV_STRETCH : VV_CENTER,
        .width = VV_FILL, .height = b->rows->varied ? 0 : VV_FILL, .clip = true,
        .pad = {0, b->rows->role == VV_TABLE ? 4 : 0, 0, b->rows->role == VV_TABLE ? 4 : 0},
        .fill = on ? ink->selected : vivid_key_hovered(ui, key) ? ink->hover : rest, .handler = pressed,
        .context = (void *)(uintptr_t)b->list);
    if (id != VV_NONE) b->rows->row(ui, id, i, b->rows->data);
}

VividId vv_dev_rows(Vivid *ui, VividId parent, VvRows r) {
    const VvPanel *p = r.panel;
    const VividKey key = vv_dev_key(p, r.part, 0), view = vivid_subkey(key, "view");
    const List made = {p->serial, key, view, r.ids, r.count, r.current, r.choose, r.open, r.point, r.key};
    const List *list = vivid_copy(ui, &made, sizeof(made));
    if (!list || (!r.ids && r.count)) return VV_NONE;
    const VividId outer = VV_NODE(ui, parent, .role = r.role ? r.role : VV_LIST, .label = r.label, .id = key,
        .focusable = true, .ring = p->ink.accent, .width = VV_FILL, .height = VV_FLEX(1), .align = VV_STRETCH,
        .handler = keyed, .context = (void *)(uintptr_t)list);
    if (outer == VV_NONE) return outer;
    Build b = {&r, list};
    const bool top = r.newest && vivid_virtuallist_view(ui, view).offset < 1;
    vivid_virtuallist(ui, outer, (VividVirtualList){.id = view, .disabled = true, .height = VV_FILL,
        .count = r.count, .row = build, .identify = top ? NULL : identify, .data = &b, .varied = r.varied,
        .row_height = VV_DEV_ROW, .follow = r.follow});
    return outer;
}

void vv_dev_rows_show(Vivid *ui, const VvPanel *p, const char *part, size_t row, VividShow how) {
    vivid_virtuallist_show(ui, vivid_subkey(vv_dev_key(p, part, 0), "view"), row, how);
}
