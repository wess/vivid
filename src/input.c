#include "internal.h"

static bool focusable(const VvNode *n) {
    return n->key && n->desc.action && !n->desc.disabled && n->desc.role != VV_SCROLL &&
           n->clip.w > 0 && n->clip.h > 0;
}

static VividId lookup(const Vivid *ui, VividKey key) {
    if (key)
        for (VividId id = 1; id <= ui->count; ++id)
            if (ui->nodes[id].key == key) return id;
    return 0;
}

static VividId hit(const Vivid *ui, VividId id, float x, float y, bool wheel) {
    const VvNode *n = &ui->nodes[id];
    VividId found = 0;
    if (vv_inside(n->clip, x, y) && !n->desc.disabled &&
        (wheel ? n->desc.role == VV_SCROLL && n->desc.action : focusable(n)))
        found = id;
    if ((n->desc.clip || n->desc.role == VV_SCROLL || id == VV_ROOT) &&
        !vv_inside(n->clip, x, y)) return found;
    for (VividId child = n->first; child; child = ui->nodes[child].next) {
        VividId candidate = hit(ui, child, x, y, wheel);
        if (candidate) found = candidate;
    }
    return found;
}

static bool send(Vivid *ui, VividId id, VividEvent event) {
    if (!id || !ui->app.update || ui->nodes[id].desc.disabled) return false;
    event.key = ui->nodes[id].key;
    event.action = ui->nodes[id].desc.action;
    bool changed = ui->app.update(ui->state, event);
    ui->dirty |= changed;
    return changed;
}

static bool focus(Vivid *ui, VividId id) {
    VividKey key = id ? ui->nodes[id].key : 0;
    if (ui->focus == key) return false;
    ui->focus = key;
    ui->dirty = true;
    return true;
}

static bool press(Vivid *ui, VividId id) {
    if (!id || !focusable(&ui->nodes[id])) return false;
    VvNode *n = &ui->nodes[id];
    return send(ui, id, (VividEvent){.kind = VV_PRESS, .value = n->desc.checked ? 0 : 1});
}

static bool slide(Vivid *ui, VividId id, float x) {
    VividRect r = ui->nodes[id].rect;
    return send(ui, id, (VividEvent){.kind = VV_CHANGE, .value = vv_clamp((x - r.x) / r.w, 0, 1)});
}

bool vivid_pointer(Vivid *ui, float x, float y, int button) {
    if (!ui || !isfinite(x) || !isfinite(y)) return false;
    VividId id = hit(ui, 0, x, y, false);
    VividKey key = id ? ui->nodes[id].key : 0;
    if (key != ui->hover) { ui->dirty = true; ui->hover = key; }
    VividId captured = lookup(ui, ui->capture);
    bool slider = captured && ui->nodes[captured].desc.role == VV_SLIDER;
    if (button == 1) {
        ui->capture = key;
        focus(ui, id);
        if (id && ui->nodes[id].desc.role == VV_SLIDER) slide(ui, id, x);
    } else if (button == 0) {
        ui->capture = 0;
        if (slider) slide(ui, captured, x);
        else if (captured == id) press(ui, id);
    } else if (slider) {
        slide(ui, captured, x);
    }
    return ui->dirty;
}

bool vivid_wheel(Vivid *ui, float x, float y, float delta) {
    if (!ui || !isfinite(delta)) return false;
    VividId id = hit(ui, 0, x, y, true);
    if (!id) return false;
    const VvNode *n = &ui->nodes[id];
    const float scroll = vv_clamp(n->desc.scroll, 0, n->scroll_limit);
    return send(ui, id, (VividEvent){.kind = VV_WHEEL,
        .value = vv_clamp(scroll + delta, 0, n->scroll_limit), .x = x, .y = y});
}

bool vivid_activate(Vivid *ui, const char *key) {
    if (!ui || !ui->app.update) return false;
    VividId id = lookup(ui, vivid_key(key));
    if (!id || !focusable(&ui->nodes[id])) return false;
    press(ui, id);
    return true;
}

bool vivid_focus(Vivid *ui, const char *key) {
    if (!ui) return false;
    VividId id = lookup(ui, vivid_key(key));
    if (!id || !focusable(&ui->nodes[id])) return false;
    focus(ui, id);
    return true;
}

static VividId next_node(const Vivid *ui, VividId id) {
    if (ui->nodes[id].first) return ui->nodes[id].first;
    while (id && !ui->nodes[id].next) id = ui->nodes[id].parent;
    return ui->nodes[id].next;
}

static VividId tab(const Vivid *ui, VividId current, bool reverse) {
    VividId first = 0, last = 0, previous = 0, next = 0;
    bool seen = false;
    for (VividId id = next_node(ui, VV_ROOT); id; id = next_node(ui, id)) {
        if (!focusable(&ui->nodes[id])) continue;
        if (!first) first = id;
        if (id == current) { previous = last; seen = true; }
        else if (seen && !next) next = id;
        last = id;
    }
    return reverse ? (previous ? previous : last) : (next ? next : first);
}

bool vivid_keyboard(Vivid *ui, VividKeyboardKey key, unsigned modifiers) {
    if (!ui) return false;
    VividId id = lookup(ui, ui->focus);
    if (key == VV_TAB) return focus(ui, tab(ui, id, (modifiers & VV_SHIFT) != 0));
    if (!id || !focusable(&ui->nodes[id])) return false;
    const VividNode d = ui->nodes[id].desc;
    if (d.role == VV_BUTTON || d.role == VV_TOGGLE) {
        if (key == VV_ENTER || key == VV_SPACE) return press(ui, id);
    }
    if (d.role == VV_SLIDER && key >= VV_LEFT && key <= VV_DOWN) {
        const float delta = key == VV_LEFT || key == VV_DOWN ? -0.05f : 0.05f;
        return send(ui, id, (VividEvent){.kind = VV_CHANGE, .value = vv_clamp(d.value + delta, 0, 1)});
    }
    return send(ui, id, (VividEvent){.kind = VV_KEY_DOWN, .keyboard = key, .modifiers = modifiers});
}

bool vivid_text(Vivid *ui, const char *utf8) {
    if (!ui || !utf8 || !*utf8) return false;
    VividId id = lookup(ui, ui->focus);
    return id && ui->nodes[id].desc.role == VV_TEXTBOX &&
           send(ui, id, (VividEvent){.kind = VV_TEXT_INPUT, .text = utf8});
}
