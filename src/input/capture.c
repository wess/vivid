#include "../internal.h"

static bool offer(Vivid *ui, VividId id, VividEvent e) {
    const VvNode *n = &ui->nodes[id];
    const VividNode d = n->desc;
    if (d.disabled) return false;
    e.ui = ui;
    e.key = n->key;
    e.index = d.index;
    if (e.kind != VV_INVOKE && e.kind != VV_KEY_AFTER) e.action = d.action;
    return d.handler ? vv_handle(ui, id, &e) : vv_update(ui, e);
}

bool vv_capture(Vivid *ui, VividId id, VividEvent e) {
    const uint64_t kind = VV_LISTEN(e.kind);
    if (!(ui->captures & kind) || ui->settling || ui->building) return false;
    VividId path[VV_DEPTH + 1];
    unsigned count = 0;
    e.target = id && id <= ui->count ? ui->nodes[id].key : 0;
    for (; id && id <= ui->count && count < sizeof(path) / sizeof(*path); id = ui->nodes[id].parent)
        if (ui->nodes[id].desc.capture & kind) path[count++] = id;
    e.capture = true;
    while (count--) if (offer(ui, path[count], e)) return true;
    return false;
}

bool vv_broadcast(Vivid *ui, VividEvent e) {
    if (!(ui->listens & VV_LISTEN(e.kind))) return false;
    for (VividId id = 1; id <= ui->count; ++id)
        if (ui->nodes[id].desc.listen & VV_LISTEN(e.kind) && offer(ui, id, e) && e.kind == VV_KEY_BEFORE)
            return true;
    return false;
}

bool vv_watch(Vivid *ui, VividEventKind kind, const VvPress *key, unsigned action) {
    if (!(ui->listens & VV_LISTEN(kind)) || ui->settling || ui->building) return false;
    return vv_broadcast(ui, (VividEvent){.kind = kind, .keyboard = key->key, .modifiers = key->modifiers,
        .repeat = key->repeat, .action = action, .text = key->text[0] ? key->text : NULL,
        .target = ui->focus});
}

static bool holds(const Vivid *ui, VividId id, VividId inner) {
    for (; inner; inner = ui->nodes[inner].parent) if (inner == id) return true;
    return false;
}

static void layers(Vivid *ui, VividId target, VividEvent e) {
    for (unsigned i = ui->layer_count; i--;) {
        if (holds(ui, ui->layers[i], target)) break;
        vv_deliver(ui, ui->layers[i], e);
    }
}

void vv_outside(Vivid *ui, VividId target, VividEvent e) {
    if (e.kind == VV_OUTSIDE) layers(ui, target, e);
    if (!(ui->listens & VV_LISTEN(e.kind))) return;
    for (VividId id = 1; id <= ui->count; ++id) {
        const VividNode *d = &ui->nodes[id].desc;
        if (!(d->listen & VV_LISTEN(e.kind)) || (e.kind == VV_OUTSIDE && d->layer > 0)) continue;
        if (!holds(ui, id, target)) vv_deliver(ui, id, e);
    }
}
