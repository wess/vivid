#include "../internal.h"

static void remember(Vivid *ui, VividKey key, VividPoint point, bool reveal) {
    const unsigned slots = sizeof(ui->pending) / sizeof(*ui->pending);
    unsigned i = 0;
    while (i < ui->pending_count && (ui->pending[i].key != key || ui->pending[i].reveal != reveal)) i++;
    if (i == slots) {
        memmove(ui->pending, ui->pending + 1, (slots - 1) * sizeof(*ui->pending));
        i = slots - 1;
    }
    if (i >= ui->pending_count) ui->pending_count = i + 1;
    ui->pending[i].key = key;
    ui->pending[i].point = point;
    ui->pending[i].reveal = reveal;
    ui->dirty = true;
}

static void reveal(Vivid *ui, VividId id) {
    VividRect rect = ui->nodes[id].desc.editor ? vv_editor_caret(ui, id) : ui->nodes[id].rect;
    for (VividId up = ui->nodes[id].parent; up; up = ui->nodes[up].parent) {
        VvNode *n = &ui->nodes[up];
        if (n->desc.role != VV_SCROLL || !n->desc.keep_scroll || !n->key) continue;
        const VividEdges pad = vv_padding(&n->desc);
        const VividRect view = {n->rect.x + pad.left, n->rect.y + pad.top,
                                fmaxf(0, n->rect.w - pad.left - pad.right),
                                fmaxf(0, n->rect.h - pad.top - pad.bottom)};
        float x = n->scroll_x, y = n->scroll_y;
        if (rect.y < view.y || rect.h > view.h) y += rect.y - view.y;
        else if (rect.y + rect.h > view.y + view.h) y += rect.y + rect.h - view.y - view.h;
        if (rect.x < view.x || rect.w > view.w) x += rect.x - view.x;
        else if (rect.x + rect.w > view.x + view.w) x += rect.x + rect.w - view.x - view.w;
        x = vv_clamp(x, 0, n->limit_x);
        y = vv_clamp(y, 0, n->limit_y);
        rect.x -= x - n->scroll_x;
        rect.y -= y - n->scroll_y;
        if (fabsf(x - n->scroll_x) < 0.01f && fabsf(y - n->scroll_y) < 0.01f) continue;
        remember(ui, n->key, (VividPoint){x, y}, false);
    }
}

static VividId find(const Vivid *ui, VividKey key) {
    for (VividId id = 1; id <= ui->count; ++id) if (ui->nodes[id].key == key) return id;
    return 0;
}

void vv_scroll_apply(Vivid *ui) {
    VividKey keys[sizeof(ui->pending) / sizeof(*ui->pending)];
    unsigned count = 0, kept = 0;
    for (unsigned i = 0; i < ui->pending_count; ++i) {
        if (ui->pending[i].reveal) keys[count++] = ui->pending[i].key;
        else ui->pending[kept++] = ui->pending[i];
    }
    ui->pending_count = kept;
    if (count) {
        const bool dirty = ui->dirty;
        const VividRect window = {0, 0, ui->width, ui->height};
        ui->dirty = false;
        for (unsigned i = 0; i < count; ++i) {
            const VividId id = find(ui, keys[i]);
            if (id) reveal(ui, id);
        }
        if (ui->dirty) {
            vv_arrange(ui, VV_ROOT, window, window);
            vv_layers(ui);
        }
        ui->dirty = dirty;
    }
    ui->pending_count = 0;
}

static bool phase(Vivid *ui, VividEvent e) {
    const VividId at = vv_hit(ui, e.x, e.y);
    if (vv_capture(ui, at, e)) return true;
    for (VividId id = at; id; id = ui->nodes[id].parent) {
        const VvNode *n = &ui->nodes[id];
        e.value = n->scroll_y;
        e.value_x = n->scroll_x;
        if ((n->desc.listen & VV_LISTEN(VV_WHEEL)) && vv_deliver(ui, id, e)) return true;
    }
    return false;
}

bool vivid_scroll_with(Vivid *ui, VividWheel w) {
    if (!ui || !isfinite(w.dx) || !isfinite(w.dy)) return false;
    const float x = w.x, y = w.y;
    const bool aside = (w.modifiers & VV_SHIFT) && w.dx == 0;
    const float dx = aside ? w.dy : w.dx, dy = aside ? 0 : w.dy;
    const VividEvent wheel = {.kind = VV_WHEEL, .x = x, .y = y, .dx = dx, .dy = dy, .modifiers = w.modifiers,
                              .precise = w.precise, .phase = w.phase};
    if (dx == 0 && dy == 0)
        return (w.phase == VV_PHASE_BEGAN || w.phase == VV_PHASE_ENDED) && phase(ui, wheel);
    ui->inputs++;
    ui->lone.used = true;
    if (vv_capture(ui, vv_hit(ui, x, y), wheel)) return true;
    for (VividId id = vv_hit(ui, x, y); id; id = ui->nodes[id].parent) {
        const VvNode *n = &ui->nodes[id];
        if (n->desc.role == VV_SCROLL) break;
        if (n->desc.handler || n->desc.editor || (n->desc.listen & VV_LISTEN(VV_WHEEL)))
            if (vv_deliver(ui, id, wheel)) return true;
    }
    const VividId id = vv_hit_scroll(ui, x, y, dx, dy);
    if (!id) return false;
    VvNode *n = &ui->nodes[id];
    const bool row = !n->desc.scroll_both && n->limit_x > 0 && n->limit_y <= 0 && dx == 0;
    const float to_x = vv_clamp(n->scroll_x + (row ? dy : dx), 0, n->limit_x);
    const float to_y = vv_clamp(n->scroll_y + (row ? 0 : dy), 0, n->limit_y);
    if (n->desc.keep_scroll) {
        vivid_scroll_set(ui, n->key, (VividPoint){to_x, to_y});
        VividEvent e = wheel;
        e.value = to_y;
        e.value_x = to_x;
        if (n->desc.action || n->desc.handler) vv_deliver(ui, id, e);
        return true;
    }
    VividEvent e = wheel;
    e.value = row ? to_x : to_y;
    e.value_x = to_x;
    return vv_deliver(ui, id, e);
}

bool vivid_scroll(Vivid *ui, float x, float y, float dx, float dy, unsigned modifiers) {
    return vivid_scroll_with(ui, (VividWheel){.x = x, .y = y, .dx = dx, .dy = dy, .modifiers = modifiers});
}

bool vivid_wheel(Vivid *ui, float x, float y, float delta) { return vivid_scroll(ui, x, y, 0, delta, 0); }

VividPoint vivid_scroll_offset(const Vivid *ui, VividKey key) {
    if (!ui) return (VividPoint){0, 0};
    for (unsigned i = 0; i < ui->pending_count; ++i)
        if (!ui->pending[i].reveal && ui->pending[i].key == key) return ui->pending[i].point;
    const VvPlace *place = vv_place(&ui->places, key);
    return place ? (VividPoint){place->scroll_x, place->scroll_y} : (VividPoint){0, 0};
}

VividPoint vivid_scroll_limit(const Vivid *ui, VividKey key) {
    const VvPlace *place = ui ? vv_place(&ui->places, key) : NULL;
    return place ? (VividPoint){place->limit_x, place->limit_y} : (VividPoint){0, 0};
}

void vivid_scroll_set(Vivid *ui, VividKey key, VividPoint offset) {
    if (!ui || !key || !isfinite(offset.x) || !isfinite(offset.y)) return;
    remember(ui, key, offset, false);
    const VividId id = ui->building ? 0 : vv_lookup(ui, key);
    if (id) {
        VvNode *n = &ui->nodes[id];
        n->scroll_x = vv_clamp(offset.x, 0, n->limit_x);
        n->scroll_y = vv_clamp(offset.y, 0, n->limit_y);
    }
}

bool vivid_reveal(Vivid *ui, VividKey key) {
    if (!ui || !key) return false;
    remember(ui, key, (VividPoint){0, 0}, true);
    return true;
}
