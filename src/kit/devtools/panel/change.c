#include "../devtools.h"

void vv_dev_panel_send(VvPanel *p, VividDevChange change) {
    change.tab = p->tab;
    change.picking = p->picking;
    vv_send(p->ui, &p->wire, (VividEvent){.kind = VV_CHANGE, .data = &change});
}

static void unfold(VvPanel *p, uint32_t at) {
    while (at != UINT32_MAX && at) {
        at = p->tree.items[at].parent;
        vivid_keys_set(&p->folded, p->tree.items[at].name_id, false);
    }
}

void vv_dev_panel_select(VvPanel *p, uint64_t element, bool reveal) {
    p->selected = element;
    p->aimed = element != 0;
    vv_dev_panel_read(p);
    if (reveal) {
        unfold(p, vv_dev_tree_find(&p->tree, element));
        p->reveal = true;
    }
    vv_dev_panel_redraw(p);
    vv_dev_panel_redraw_target(p);
}

void vv_dev_panel_tab(VvPanel *p, VividDevTab tab) {
    if ((unsigned)tab >= VV_DEV_TABS || p->tab == tab) return;
    p->tab = tab;
    p->over = 0;
    vv_dev_panel_read(p);
    vv_dev_panel_redraw(p);
    vv_dev_panel_redraw_target(p);
    vv_dev_panel_send(p, (VividDevChange){.what = VV_DEV_OPENED});
}

void vv_dev_panel_pick(VvPanel *p, bool on) {
    if (p->picking == on || (on && !vv_dev_panel_alive(p))) return;
    p->picking = on;
    p->over = 0;
    if (on) vv_dev_panel_read(p);
    vv_dev_panel_redraw(p);
    vv_dev_panel_redraw_target(p);
    vv_dev_panel_send(p, (VividDevChange){.what = VV_DEV_PICKING});
}

void vv_dev_panel_record(VvPanel *p, bool on) {
    VvDev *dev = p->dev;
    if (dev->recording == on) return;
    dev->recording = on;
    if (on) { dev->frame_count = 0; dev->frame_last = 0; }
    vv_dev_panel_redraw(p);
}

void vv_dev_panel_source(VvPanel *p, VividDevSource source) {
    if (!source.file || !*source.file) return;
    const size_t n = strlen(source.file) + 1;
    char *path = malloc(n);
    if (!path) return;
    memcpy(path, source.file, n);
    vv_dev_file_free(p);
    p->file.path = path;
    p->source = (VividDevSource){path, source.line};
    p->file.show = true;
    vv_dev_file_load(p);
    vv_dev_panel_tab(p, VV_DEV_SOURCES);
    vv_dev_panel_redraw(p);
    vv_dev_panel_send(p, (VividDevChange){.what = VV_DEV_SHOWN, .source = p->source});
}

static VvPanel *shown(Vivid *ui, VividKey key) {
    const VvDev *dev = vv_dev(ui);
    VvPanel *p = dev && key ? dev->panels : NULL;
    while (p && (p->ui != ui || p->key != key)) p = p->next;
    return p;
}

void vivid_devtools_tab(Vivid *ui, VividKey key, VividDevTab tab) {
    VvPanel *p = shown(ui, key);
    if (p) vv_dev_panel_tab(p, tab);
}

void vivid_devtools_drawer(Vivid *ui, VividKey key, bool open) {
    VvPanel *p = shown(ui, key);
    if (p) { p->drawer = open; vv_dev_panel_redraw(p); }
}

void vivid_devtools_pick(Vivid *ui, VividKey key, bool on) {
    VvPanel *p = shown(ui, key);
    if (p) vv_dev_panel_pick(p, on);
}

void vivid_devtools_record(Vivid *ui, VividKey key, bool on) {
    VvPanel *p = shown(ui, key);
    if (p) vv_dev_panel_record(p, on);
}

void vivid_devtools_source(Vivid *ui, VividKey key, VividDevSource source) {
    VvPanel *p = shown(ui, key);
    if (p) vv_dev_panel_source(p, source);
}

static bool choose(VvPanel *p, uint32_t at) {
    if (at >= p->tree.count) return false;
    vv_dev_panel_tab(p, VV_DEV_ELEMENTS);
    vv_dev_panel_select(p, p->tree.items[at].name_id, true);
    return true;
}

static bool fresh(VvPanel *p) {
    const VvReader reader = vv_dev_reader(p->dev, p);
    p->version++;
    return vv_dev_panel_alive(p) && !p->target->building && p->target->frame &&
        vv_dev_tree_read(&p->tree, p->target, &reader);
}

bool vivid_devtools_pick_at(Vivid *ui, VividKey key, float x, float y) {
    VvPanel *p = shown(ui, key);
    VividRect own;
    if (!p || (p->target == ui && vivid_rect(ui, key, &own) && vv_inside(own, x, y)) || !fresh(p))
        return false;
    const VvReader reader = vv_dev_reader(p->dev, p);
    const VividId id = vv_dev_tree_at(p->target, x, y, &reader);
    return id && choose(p, vv_dev_tree_place(&p->tree, id));
}

bool vivid_devtools_select(Vivid *ui, VividKey key, VividKey element) {
    VvPanel *p = shown(ui, key);
    if (!p || !element || !fresh(p)) return false;
    for (uint32_t i = 0; i < p->tree.count; ++i) if (p->tree.items[i].key == element) return choose(p, i);
    return false;
}

bool vivid_devtools_view(Vivid *ui, VividKey key, VividDevView *view) {
    const VvPanel *p = shown(ui, key);
    if (!p || !view) return false;
    *view = (VividDevView){.tab = p->tab, .drawer = p->drawer, .picking = p->picking,
        .recording = p->dev->recording, .elements = p->elements};
    const uint32_t at = vv_dev_tree_find(&p->tree, p->selected);
    if (at == UINT32_MAX) return true;
    const VvElement *e = &p->tree.items[at];
    view->selected = true;
    view->key = e->key;
    view->rect = e->rect;
    snprintf(view->name, sizeof(view->name), "%s", e->name);
    return true;
}
