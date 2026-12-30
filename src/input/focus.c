#include "../internal.h"

bool vv_focus(Vivid *ui, VividId id, bool visible) {
    const VividKey key = id ? ui->nodes[id].key : 0;
    if (visible != ui->focus_visible) { ui->focus_visible = visible; ui->dirty = true; }
    if (ui->focus == key) return false;
    vv_chord_flush(ui);
    vv_compose_finish(ui);
    const VividKey before = ui->focus;
    if (before == key) return false;
    const VividId last = vv_lookup(ui, before);
    ui->focus = key;
    ui->caret_time = vv_clock(ui);
    ui->dirty = true;
    if (last) vv_dispatch(ui, last, (VividEvent){.kind = VV_FOCUS, .value = 0});
    if (id && ui->focus == key)
        vv_dispatch(ui, vv_lookup(ui, key), (VividEvent){.kind = VV_FOCUS, .value = 1});
    if (key && visible) vivid_reveal(ui, key);
    return true;
}

static VividId trap(const Vivid *ui) {
    VividId found = 0;
    for (unsigned i = 0; i < ui->layer_count; ++i) {
        const VividId id = ui->layers[i];
        if (ui->nodes[id].desc.trap && (!found || ui->nodes[id].desc.layer >= ui->nodes[found].desc.layer))
            found = id;
    }
    if (found) return found;
    for (VividId id = 1; id <= ui->count; ++id) if (ui->nodes[id].desc.trap) found = id;
    return found;
}

static bool within(const Vivid *ui, VividId id, VividId parent) {
    for (; id; id = ui->nodes[id].parent) if (id == parent) return true;
    return !parent;
}

bool vivid_focus_move(Vivid *ui, bool backward) {
    if (!ui || !ui->frame) return false;
    const VividId top = trap(ui);
    VividId current = vv_lookup(ui, ui->focus);
    if (current && !within(ui, current, top)) current = 0;
    return vv_focus(ui, vv_tab_step(ui, top, current, backward), true) || ui->dirty;
}

static bool trapped(const Vivid *ui, VividKey key) {
    const VividId id = vv_lookup(ui, key);
    return id && ui->nodes[id].desc.trap;
}

static void retrap(Vivid *ui, VividId top, VividKey key) {
    enum { TRAPS = sizeof(ui->traps) / sizeof(*ui->traps) };
    const bool visible = ui->focus_visible;
    VividKey back = 0;
    while (ui->trap_count && ui->traps[ui->trap_count - 1].key != key &&
           (!key || !trapped(ui, ui->traps[ui->trap_count - 1].key))) back = ui->traps[--ui->trap_count].back;
    if (key && (!ui->trap_count || ui->traps[ui->trap_count - 1].key != key)) {
        if (ui->trap_count == TRAPS) memmove(ui->traps, ui->traps + 1, --ui->trap_count * sizeof(*ui->traps));
        ui->traps[ui->trap_count].key = key;
        ui->traps[ui->trap_count++].back = back ? back : ui->focus;
    }
    ui->trap_return = ui->trap_count ? ui->traps[ui->trap_count - 1].back : 0;
    ui->trap = key;
    const VividId current = vv_lookup(ui, ui->focus);
    if (current && within(ui, current, top)) return;
    VividId to = vv_lookup(ui, back);
    if (to && (!vv_focusable(&ui->nodes[to]) || !within(ui, to, top))) to = 0;
    if (!to && top) to = vv_tab_step(ui, top, 0, false);
    if (!to && top && vv_focusable(&ui->nodes[top])) to = top;
    vv_focus(ui, to, visible);
}

void vv_input_settle(Vivid *ui) {
    const VividId top = trap(ui);
    const VividKey key = top ? (ui->nodes[top].key ? ui->nodes[top].key : 1) : 0, before = ui->focus;
    if (key != ui->trap) retrap(ui, top, key);
    for (VividId id = 1; id <= ui->count; ++id) {
        if (!ui->nodes[id].desc.autofocus || !vv_focusable(&ui->nodes[id])) continue;
        VividKey *seen = vivid_state(ui, vivid_subkey(ui->nodes[id].key, "autofocus"), sizeof(*seen), NULL);
        if (!seen || *seen) continue;
        *seen = 1;
        vv_focus(ui, id, ui->focus_visible);
    }
    const VividId focused = vv_lookup(ui, ui->focus);
    if (ui->focus && (!focused || ui->nodes[focused].desc.disabled)) {
        vv_chord_flush(ui);
        vv_compose_finish(ui);
        ui->focus = 0;
        ui->active = true;
    }
    const VividId last = before && !ui->focus ? vv_lookup(ui, before) : 0;
    if (before && !ui->focus && (!last || ui->nodes[last].desc.disabled))
        vv_app_later(ui, (VividEvent){.kind = VV_FOCUS_LOST, .target = before});
    if (ui->capture && !vv_lookup(ui, ui->capture)) {
        ui->capture = 0;
        ui->orphaned = true;
        vivid_wake(ui);
    }
    vv_hover_update(ui);
}

bool vivid_focus_key(Vivid *ui, VividKey key) {
    const VividId id = ui ? vv_lookup(ui, key) : 0;
    if (!id || !vv_focusable(&ui->nodes[id])) return false;
    vv_focus(ui, id, true);
    return true;
}

VividId vv_named(const Vivid *ui, const char *name) {
    VividId id = vv_lookup(ui, vivid_key(name));
    if (id || !name || !*name) return id;
    for (id = 1; id <= ui->count; ++id) {
        const VvNode *n = &ui->nodes[id];
        const char *label = n->desc.label ? n->desc.label : n->desc.text;
        if (label && vv_focusable(n) && !strcmp(label, name)) return id;
    }
    return 0;
}

bool vivid_focus(Vivid *ui, const char *key) {
    const VividId id = ui ? vv_named(ui, key) : 0;
    return id && vivid_focus_key(ui, ui->nodes[id].key);
}

void vivid_blur(Vivid *ui) { if (ui) vv_focus(ui, 0, false); }

bool vivid_key_focused(const Vivid *ui, VividKey key) { return ui && key && ui->focus == key; }
bool vivid_focused(const Vivid *ui, const char *key) { return vivid_key_focused(ui, vivid_key(key)); }
bool vivid_focus_visible(const Vivid *ui) { return ui && ui->focus_visible; }

bool vivid_focus_within(const Vivid *ui, VividKey key) {
    if (!ui || !key || !ui->focus || ui->building) {
        const VvPlace *outer = ui && key ? vv_place(&ui->places, key) : NULL;
        const VvPlace *inner = ui && ui->focus ? vv_place(&ui->places, ui->focus) : NULL;
        return outer && inner && inner->id >= outer->id &&
               vv_inside(outer->rect, inner->rect.x + inner->rect.w / 2, inner->rect.y + inner->rect.h / 2);
    }
    for (VividId id = vv_lookup(ui, ui->focus); id; id = ui->nodes[id].parent)
        if (ui->nodes[id].key == key) return true;
    return false;
}
