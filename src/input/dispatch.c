#include "../internal.h"

bool vv_handle(Vivid *ui, VividId id, const VividEvent *event) {
    const VividNode *node = &ui->nodes[id].desc;
    if (!node->handler) return false;
    const VividEvent *outer = ui->cause;
    const void *theme = vv_theme_of(ui, id);
    ui->cause = event;
    ui->handling++;
    const bool handled = node->handler(ui, event, node->context);
    ui->handling--;
    ui->cause = outer;
    ui->theme = theme;
    ui->dirty |= handled;
    return handled;
}

bool vv_update(Vivid *ui, VividEvent event) {
    if (!ui->app.update) return false;
    const void *theme = ui->theme;
    ui->theme = NULL;
    ui->handling++;
    const bool changed = ui->app.update(ui->state, event);
    ui->handling--;
    ui->theme = theme;
    ui->dirty |= changed;
    return changed;
}

static void queue(Vivid *ui, VvLate late) {
    VvLate *l = vv_alloc(&ui->arena, sizeof(*l));
    if (!l) return;
    *l = late;
    if (ui->latest) ui->latest->next = l;
    else ui->late = l;
    ui->latest = l;
}

static bool later(Vivid *ui, VividId id, VividEvent e, bool bubbles) {
    if (id && id <= ui->count && ui->nodes[id].key)
        queue(ui, (VvLate){.key = ui->nodes[id].key, .bubbles = bubbles, .event = e});
    return false;
}

void vv_after(Vivid *ui, VvPost post, const void *context, size_t bytes, VividEvent event) {
    const void *copy = ui->building ? vivid_copy(ui, context, bytes) : NULL;
    if (copy) queue(ui, (VvLate){.post = post, .context = copy, .event = event, .theme = ui->theme});
}

static bool app_event(Vivid *ui, const void *context, VividEvent event) {
    (void)context;
    return event.kind == VV_FOCUS_LOST ? vv_broadcast(ui, event) : vv_app_event(ui, event);
}

void vv_app_later(Vivid *ui, VividEvent event) {
    if (ui->settling || ui->building) queue(ui, (VvLate){.post = app_event, .event = event});
    else app_event(ui, NULL, event);
}

void vv_late(Vivid *ui) {
    for (const VvLate *l = ui->late; l; l = l->next) {
        const VividId id = vv_lookup(ui, l->key);
        ui->theme = l->theme;
        if (l->post) l->post(ui, l->context, l->event);
        else if (l->bubbles) vv_dispatch(ui, id, l->event);
        else vv_deliver(ui, id, l->event);
    }
    ui->late = ui->latest = NULL;
    ui->theme = NULL;
}

bool vv_deliver(Vivid *ui, VividId id, VividEvent e) {
    if (!id || id > ui->count) return false;
    if (ui->settling) return later(ui, id, e, false);
    const VvNode *n = &ui->nodes[id];
    if (n->desc.disabled) return false;
    e.ui = ui;
    e.key = n->key;
    if (e.kind != VV_INVOKE) e.action = n->desc.action;
    if (!e.index) e.index = n->desc.index;
    const VividNode d = n->desc;
    if (vv_handle(ui, id, &e)) return true;
    if (d.editor && vv_editor_event(ui, id, &e)) { ui->dirty = true; return true; }
    const uint64_t standard = VV_LISTEN(VV_PRESS) | VV_LISTEN(VV_CHANGE) | VV_LISTEN(VV_WHEEL) |
        VV_LISTEN(VV_TEXT_INPUT) | VV_LISTEN(VV_DROP) | VV_LISTEN(VV_SUBMIT) |
        VV_LISTEN(VV_DISMISS) | VV_LISTEN(VV_FILES);
    /* Update often returns true just to redraw, so it sees keys last and can't stop typing or Escape. */
    const bool edits = d.role == VV_TEXTBOX && !d.editor && !vv_types(e.keyboard, 0);
    const uint64_t input = d.input ? VV_LISTEN(VV_TEXT_INPUT) | VV_LISTEN(VV_COMPOSE) : 0;
    const uint64_t wanted = d.listen | input | (d.action ? standard |
        (edits ? VV_LISTEN(VV_KEY_DOWN) : 0) : 0);
    return (wanted & VV_LISTEN(e.kind)) && vv_update(ui, e);
}

bool vv_bubble(Vivid *ui, VividId id, VividEvent e) {
    if (ui->settling) return later(ui, id, e, true);
    e.target = id && id <= ui->count ? ui->nodes[id].key : 0;
    while (id && id <= ui->count) {
        const VividId parent = ui->nodes[id].parent;
        if (vv_deliver(ui, id, e)) return true;
        id = parent;
    }
    return false;
}

bool vv_dispatch(Vivid *ui, VividId id, VividEvent e) {
    return vv_capture(ui, id, e) || vv_bubble(ui, id, e);
}
