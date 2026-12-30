#include "../kit.h"

VividKey vv_kit_key(const Vivid *ui, VividId parent, const char *key, VividKey id, const char *label) {
    if (id) return id;
    if (key && *key) return vivid_key(key);
    const VividKey name = vivid_key(label);
    if (!name || !ui) return 0;
    while (parent && parent <= ui->count && !ui->nodes[parent].key) parent = ui->nodes[parent].parent;
    const VividKey outer = parent && parent <= ui->count ? ui->nodes[parent].key : 0;
    return outer ? vivid_indexkey(outer, name) : name;
}

void vv_cause(const Vivid *ui, VividEvent *e) {
    const VividEvent *by = ui->cause;
    if (!by) return;
    const bool pointed = by->kind == VV_PRESS || by->kind == VV_POINTER_DOWN ||
        by->kind == VV_POINTER_UP || by->kind == VV_MENU;
    if (!pointed && by->kind != VV_KEY_DOWN) return;
    if (!e->modifiers) e->modifiers = by->modifiers;
    if (!pointed) return;
    if (!e->clicks) e->clicks = by->clicks;
    if (!e->button) e->button = by->button;
    if (e->x == 0 && e->y == 0) { e->x = by->x; e->y = by->y; }
}

bool vv_send_text(Vivid *ui, const VvWire *w, VividEvent e, const VividEditor *editor) {
    if (w->disabled) return false;
    e.ui = ui;
    e.key = w->key;
    e.action = w->action;
    if (!e.index) e.index = w->index;
    vv_cause(ui, &e);
    if (editor) e.text = vivid_editor_text(editor);
    if (w->on && w->on(ui, &e, w->context)) { ui->dirty = true; return true; }
    if (editor) e.text = vivid_editor_text(editor);
    return w->action && vv_app_event(ui, e);
}

bool vv_send(Vivid *ui, const VvWire *w, VividEvent e) { return vv_send_text(ui, w, e, NULL); }

const void *vivid_given(Vivid *ui, const char *type, const void *options) {
    VvProbe *probe = ui ? atomic_load_explicit(&ui->hub->probe, memory_order_relaxed) : NULL;
    if (probe) probe->given(probe, ui, type, options);
    return options;
}

static bool post(Vivid *ui, const void *wire, VividEvent e) { return vv_send(ui, wire, e); }

void vv_send_after(Vivid *ui, const VvWire *w, VividEvent e) {
    if (w->on || w->action) vv_after(ui, post, w, sizeof(*w), e);
}

int vv_above(const Vivid *ui, VividId from, int base) {
    int top = 0;
    for (; from && from <= ui->count; from = ui->nodes[from].parent)
        if (ui->nodes[from].desc.layer > top) top = ui->nodes[from].desc.layer;
    return top >= base ? top + 1 : base;
}
