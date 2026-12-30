#include "../internal.h"

static bool press(Vivid *ui, VividId id, VividEvent e) {
    if (!id || !vv_focusable(&ui->nodes[id])) return false;
    e.kind = VV_PRESS;
    e.value = ui->nodes[id].desc.checked ? 0 : 1;
    return vv_dispatch(ui, id, e);
}

static bool slides(const VvNode *n) {
    return n->desc.role == VV_SLIDER && n->desc.action && !n->desc.handler;
}

static bool slide(Vivid *ui, VividId id, float x) {
    const VividRect r = ui->nodes[id].rect;
    if (!(r.w > 0)) return false;
    return vv_deliver(ui, id, (VividEvent){.kind = VV_CHANGE, .value = vv_clamp((x - r.x) / r.w, 0, 1)});
}

static VividId control(const Vivid *ui, VividId id) {
    for (; id; id = ui->nodes[id].parent) {
        if (vv_focusable(&ui->nodes[id])) return id;
        if (ui->nodes[id].desc.hit == VV_HIT_BLOCK) return 0;
    }
    return 0;
}

static size_t link_at(Vivid *ui, VividId id, VividEvent e) {
    VvNode *n = &ui->nodes[id];
    if (!id || !n->text || !n->desc.span_count) return 0;
    const VividEdges pad = vv_padding(&n->desc);
    const float width = fmaxf(0, n->rect.w - pad.left - pad.right);
    const VividPoint at = {e.x - n->rect.x - pad.left, e.y - n->rect.y - pad.top};
    vv_text_wrap(ui, n->text, width);
    if (at.y < 0 || at.y > n->text->line * (float)n->text->count) return 0;
    const size_t byte = vv_text_at(ui, n->text, width, at);
    for (size_t i = n->desc.span_count; i--;) {
        const VividSpan *s = &n->desc.spans[i];
        if (!s->action || byte < s->start || byte > s->end) continue;
        const VividRect from = vv_text_caret(ui, n->text, width, s->start);
        const VividRect to = vv_text_caret(ui, n->text, width, s->end);
        if (from.y == to.y && (at.x < from.x || at.x > to.x)) continue;
        return i + 1;
    }
    return 0;
}

static bool link(Vivid *ui, VividId id, VividEvent e) {
    const size_t span = ui->link.span;
    ui->link.span = 0;
    if (!span || !id || ui->nodes[id].key != ui->link.key || link_at(ui, id, e) != span) return false;
    const VvNode *n = &ui->nodes[id];
    e.kind = VV_PRESS;
    e.key = n->key;
    e.action = n->desc.spans[span - 1].action;
    e.index = (int64_t)span - 1;
    e.ui = ui;
    return vv_handle(ui, id, &e) || vv_app_event(ui, e);
}

static void capture(Vivid *ui, VividId id) {
    const VvNode *n = &ui->nodes[id];
    const bool listens = id && n->desc.listen & (VV_LISTEN(VV_DRAG) | VV_LISTEN(VV_POINTER_UP));
    ui->capture = id ? n->key : 0;
    ui->dragged = !listens ? (VividEvent){0} : (VividEvent){.kind = VV_POINTER_UP, .ui = ui, .key = n->key,
        .target = n->key, .action = n->desc.action, .index = n->desc.index,
        .button = VV_PRIMARY, .clicks = 1};
}

void vv_orphan(Vivid *ui) {
    if (!ui->orphaned) return;
    ui->orphaned = false;
    VividEvent e = ui->dragged;
    ui->dragged = (VividEvent){0};
    if (!e.kind) return;
    e.x = ui->pointer.x;
    e.y = ui->pointer.y;
    e.modifiers = ui->modifiers;
    vv_app_event(ui, e);
}

static void remember(Vivid *ui, VividId id) {
    ui->press_count = 0;
    for (; id && ui->press_count < VV_PATH_KEYS; id = ui->nodes[id].parent)
        if (ui->nodes[id].key) ui->press_path[ui->press_count++] = ui->nodes[id].key;
}

static int clicks(Vivid *ui, VividPointer p) {
    if (p.clicks > 0) return ui->clicks = p.clicks;
    const double now = vv_clock(ui);
    const bool near = fabsf(p.x - ui->last_click.x) < 5 && fabsf(p.y - ui->last_click.y) < 5;
    ui->clicks = near && p.button == ui->last_button && now - ui->last_click_time < 0.4 ? ui->clicks + 1 : 1;
    ui->last_click = (VividPoint){p.x, p.y};
    ui->last_click_time = now;
    ui->last_button = p.button;
    return ui->clicks;
}

static void down(Vivid *ui, VividPointer p, VividId id, VividEvent e) {
    e.clicks = clicks(ui, p);
    e.first = p.first;
    ui->inputs++;
    ui->lone.used = true;
    ui->tip.shown = false;
    ui->tip.key = 0;
    vv_chord_flush(ui);
    vv_compose_finish(ui);
    if (vv_capture(ui, id, e)) return;
    VividEvent out = e;
    out.kind = VV_OUTSIDE;
    vv_outside(ui, id, out);
    id = vv_hit(ui, p.x, p.y);
    if (p.button == VV_PRIMARY) {
        ui->primary_down = true;
        ui->press_at = (VividPoint){p.x, p.y};
        remember(ui, id);
        const VividId target = control(ui, id);
        ui->armed = target ? ui->nodes[target].key : 0;
        capture(ui, target ? target : id);
        ui->link.key = id ? ui->nodes[id].key : 0;
        ui->link.span = link_at(ui, id, e);
        if (!target || ui->nodes[target].desc.tab_index != VV_KEEP_FOCUS) vv_focus(ui, target, false);
        id = vv_hit(ui, p.x, p.y);
        if (target && target == vv_lookup(ui, ui->capture) && slides(&ui->nodes[target]))
            slide(ui, target, p.x);
        ui->dirty = true;
    }
    vv_bubble(ui, id, e);
    if (p.button == VV_SECONDARY) {
        e.kind = VV_MENU;
        vv_dispatch(ui, vv_hit(ui, p.x, p.y), e);
    }
}

static void up(Vivid *ui, VividPointer p, VividId id, VividEvent e) {
    e.clicks = ui->clicks ? ui->clicks : 1;
    VividEvent out = e;
    out.kind = VV_OUTSIDE_UP;
    if (p.button != VV_PRIMARY) {
        if (vv_capture(ui, id, e)) return;
        vv_outside(ui, id, out);
        vv_bubble(ui, id, e);
        return;
    }
    const VividKey captured = ui->capture, armed = ui->armed;
    ui->capture = ui->armed = 0;
    ui->primary_down = false;
    ui->dirty = true;
    if (vv_capture(ui, ui->drag.live || !captured ? id : vv_lookup(ui, captured), e)) {
        vivid_drag_cancel(ui);
        return;
    }
    vv_outside(ui, id, out);
    if (vv_drag_end(ui, p.x, p.y)) {
        vv_bubble(ui, vv_lookup(ui, captured), e);
        return;
    }
    const VividId holder = vv_lookup(ui, captured);
    if (holder && slides(&ui->nodes[holder])) { slide(ui, holder, p.x); return; }
    const bool handled = vv_bubble(ui, holder ? holder : id, e);
    if (link(ui, id, e)) return;
    const VividId target = control(ui, id);
    if (!handled && target && ui->nodes[target].key == armed) press(ui, target, e);
}

static void move(Vivid *ui, VividPointer p, VividId id, VividEvent e) {
    if (ui->capture) {
        if (vv_drag_move(ui, p.x, p.y)) return;
        const VividId holder = vv_lookup(ui, ui->capture);
        if (!holder) return;
        if (slides(&ui->nodes[holder])) { slide(ui, holder, p.x); return; }
        e.kind = VV_DRAG;
        e.button = VV_PRIMARY;
        vv_dispatch(ui, holder, e);
        return;
    }
    if (ui->drag.live && vv_drag_move(ui, p.x, p.y)) return;
    vv_dispatch(ui, id, e);
}

bool vivid_mouse(Vivid *ui, VividPointer p) {
    if (!ui || !ui->frame || !isfinite(p.x) || !isfinite(p.y)) return false;
    VividEvent e = {.kind = p.kind, .x = p.x, .y = p.y, .modifiers = p.modifiers,
                    .button = (int)p.button, .dx = p.x - ui->pointer.x, .dy = p.y - ui->pointer.y};
    ui->pointer = (VividPoint){p.x, p.y};
    ui->pointer_inside = true;
    ui->modifiers = p.modifiers;
    vv_hover_update(ui);
    const VividId id = vv_hit(ui, p.x, p.y);
    if (p.kind == VV_POINTER_DOWN) down(ui, p, id, e);
    else if (p.kind == VV_POINTER_UP) up(ui, p, id, e);
    else if (e.dx != 0 || e.dy != 0 || !ui->hover_count) move(ui, p, id, e);
    if (p.kind != VV_POINTER_MOVE) vv_hover_update(ui);
    return ui->dirty;
}

bool vivid_pointer(Vivid *ui, float x, float y, int button) {
    return vivid_mouse(ui, (VividPointer){.x = x, .y = y, .button = VV_PRIMARY,
        .kind = button == 1 ? VV_POINTER_DOWN : button == 0 ? VV_POINTER_UP : VV_POINTER_MOVE});
}

bool vivid_leave(Vivid *ui) {
    if (!ui) return false;
    ui->pointer_inside = false;
    ui->tip.key = 0;
    ui->tip.shown = false;
    vv_hover_update(ui);
    return ui->dirty;
}

bool vivid_activate(Vivid *ui, const char *key) {
    if (!ui) return false;
    const VividId id = vv_named(ui, key);
    if (!id || !vv_focusable(&ui->nodes[id]) || (!ui->app.update && !ui->nodes[id].desc.handler))
        return false;
    press(ui, id, (VividEvent){.clicks = 1});
    return true;
}
