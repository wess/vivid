#include "../devtools.h"

static const char *copied(Vivid *ui, const char *text) {
    const char *copy = *text ? vivid_copy(ui, text, strlen(text) + 1) : NULL;
    return copy ? copy : "";
}

static const VvPanel *watcher(const VvDev *dev, const Vivid *ui) {
    const VvPanel *p = dev ? dev->panels : NULL;
    while (p && p->target != ui) p = p->next;
    return p;
}

size_t vivid_dev_elements(Vivid *ui, VividDevElement *out, size_t capacity) {
    VvTree t = {0};
    size_t total = 0;
    if (!ui || !ui->frame || ui->building) return 0;
    const VvDev *dev = vv_dev(ui);
    const VvReader reader = vv_dev_reader(dev, watcher(dev, ui));
    if (vv_dev_tree_read(&t, ui, &reader)) total = t.count;
    for (size_t i = 0; out && i < total && i < capacity; ++i) {
        const VvElement *e = &t.items[i];
        out[i] = (VividDevElement){
            .name = e->name, .parent = e->parent, .depth = e->depth, .role = (VividRole)e->role,
                .key = e->key, .rect = e->rect, .id = copied(ui, vv_dev_tree_text(&t, e->key_text)),
                .label = copied(ui, vv_dev_tree_text(&t, e->label)),
                .text = copied(ui, vv_dev_tree_text(&t, e->words)), .source = {e->file, e->line},
                .shown = e->seen, .disabled = e->disabled, .focusable = e->focusable};
    }
    vv_dev_tree_free(&t);
    return total;
}
