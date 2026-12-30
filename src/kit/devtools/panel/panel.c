#include "../devtools.h"

static void fall(VvPanel *p) {
    VvDev *dev = p->dev;
    VvPanel **at = &dev->panels;
    while (*at && *at != p) at = &(*at)->next;
    if (*at) *at = p->next;
    if (!dev->panels) dev->recording = false;
    vv_dev_sender_drop(dev, p->sender);
    if (p->target != p->ui && vv_dev_panel_alive(p)) vv_dev_panel_redraw_target(p);
    vv_dev_tree_free(&p->tree);
    vv_dev_tree_free(&p->spare);
    vv_dev_file_free(p);
    vivid_keys_free(&p->folded);
    vivid_keys_free(&p->unfolded);
    vv_dev_notes_free(&p->notes);
    free(p->marks);
    free(p->order);
    free(p);
}

static void drop(void *state) { if (*(VvPanel **)state) fall(*(VvPanel **)state); }

VvPanel *vv_dev_panel_open(Vivid *ui, VividKey key) {
    VvDev *dev = vv_dev_make(ui, (VividDevLimits){0});
    VvPanel **slot = dev && key ? vivid_state(ui, vivid_subkey(key, "inspector"), sizeof(*slot), drop) : NULL;
    if (!slot || *slot) return slot ? *slot : NULL;
    VvPanel *p = calloc(1, sizeof(*p));
    if (!p) return NULL;
    if (!vv_dev_sender(dev, ui, &p->sender)) { free(p); return NULL; }
    p->dev = dev;
    p->ui = ui;
    p->key = key;
    p->serial = ++dev->serial;
    p->veil = vivid_indexkey(vivid_subkey(key, "veil"), p->serial);
    p->next = dev->panels;
    dev->panels = p;
    return *slot = p;
}

VvPanel *vv_dev_panel_find(Vivid *ui, uint64_t serial) {
    VvDev *dev = vv_dev(ui);
    VvPanel *p = dev ? dev->panels : NULL;
    while (p && p->serial != serial) p = p->next;
    return p;
}

bool vv_dev_panel_alive(const VvPanel *p) {
    for (unsigned i = 0; p->target && i < p->dev->hub->window_count; ++i)
        if (p->dev->hub->windows[i] == p->target) return true;
    return false;
}

static bool skip(const void *context, const Vivid *ui, VividId id) {
    const VvDev *dev = context;
    const VvNode *n = &ui->nodes[id];
    if (n->desc.role == VV_TOOLTIP && !n->parent && !n->key) return true;
    if (!dev || !n->key) return false;
    for (const VvPanel *p = dev->panels; p; p = p->next)
        if ((p->ui == ui && p->key == n->key) || p->veil == n->key) return true;
    return false;
}

VvReader vv_dev_reader(const VvDev *dev, const VvPanel *panel) { return (VvReader){skip, dev, panel}; }

static bool wants(const VvPanel *p) {
    return p->picking || p->tab == VV_DEV_ELEMENTS || p->tab == VV_DEV_LAYERS || p->tab == VV_DEV_AUDIT ||
        p->tab == VV_DEV_SOURCES;
}

static bool detail(VvPanel *p) {
    const uint32_t at = vv_dev_tree_find(&p->tree, p->selected);
    VvDetail *next = calloc(1, sizeof(*next));
    if (!next) return false;
    if (at != UINT32_MAX) {
        vv_dev_detail_read(next, p->target, p->tree.ids[at]);
        vv_dev_options_read(&next->options, p, p->tree.ids[at]);
    }
    const bool changed = memcmp(next, &p->detail, sizeof(*next)) != 0;
    if (changed) memcpy(&p->detail, next, sizeof(*next));
    free(next);
    return changed;
}

bool vv_dev_panel_read(VvPanel *p) {
    if (!vv_dev_panel_alive(p) || p->target->building || !p->target->frame) return false;
    const VvReader reader = vv_dev_reader(p->dev, p);
    const unsigned before = p->elements;
    if (!wants(p)) {
        p->elements = vv_dev_tree_count(p->target, &reader);
        return p->elements != before;
    }
    if (!vv_dev_tree_read(&p->spare, p->target, &reader)) return false;
    if (p->tab == VV_DEV_AUDIT) vv_dev_tree_audit(&p->spare, p->target);
    p->elements = p->spare.count - 1;
    bool changed = !vv_dev_tree_same(&p->tree, &p->spare);
    const VvTree last = p->tree;
    p->tree = p->spare;
    p->spare = last;
    if (changed) p->version++;
    if (!p->selected) p->selected = p->tree.items[p->tree.count > 1].name_id;
    changed |= p->tab == VV_DEV_ELEMENTS && detail(p);
    return changed;
}

void vv_dev_panel_redraw(VvPanel *p) {
    if (p->ui == p->target && !p->ui->dirty && !p->ui->active) p->echo = p->ui->frame + 1;
    p->ui->dirty = true;
    if (p->ui != p->target) vivid_wake(p->ui);
}

void vv_dev_panel_redraw_target(VvPanel *p) {
    if (!vv_dev_panel_alive(p)) return;
    p->target->dirty = true;
    if (p->ui != p->target) vivid_wake(p->target);
}
