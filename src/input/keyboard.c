#include "../internal.h"

static bool plain(const VividNode *d) {
    return !d->handler && !d->editor && !(d->listen & VV_LISTEN(VV_KEY_DOWN));
}

static bool pressable(const VividNode *d) {
    return d->role != VV_TEXTBOX && d->role != VV_SLIDER && !d->editor && (d->action || d->handler);
}

static bool press(Vivid *ui, VividId id, unsigned modifiers) {
    return vv_dispatch(ui, id, (VividEvent){.kind = VV_PRESS, .modifiers = modifiers, .clicks = 1,
                                            .value = ui->nodes[id].desc.checked ? 0 : 1});
}

static bool control(Vivid *ui, VividId id, VividKeyboardKey key, unsigned modifiers) {
    const VividNode *d = &ui->nodes[id].desc;
    if (modifiers & (VV_CONTROL | VV_ALT | VV_SUPER)) return false;
    if ((key == VV_ENTER || key == VV_SPACE) && pressable(d)) {
        const bool classic = d->role == VV_BUTTON || d->role == VV_TOGGLE;
        return press(ui, id, modifiers) || classic;
    }
    if (d->role != VV_SLIDER || !d->action || d->handler) return false;
    const float step = key == VV_LEFT || key == VV_DOWN ? -0.05f : key == VV_RIGHT || key == VV_UP ? 0.05f :
                       key == VV_PAGE_DOWN ? -0.2f : key == VV_PAGE_UP ? 0.2f :
                       key == VV_HOME ? -1 : key == VV_END ? 1 : 0;
    return step != 0 && vv_deliver(ui, id, (VividEvent){.kind = VV_CHANGE, .modifiers = modifiers,
                                                        .value = vv_clamp(d->value + step, 0, 1)});
}

static bool scroll(Vivid *ui, VividKeyboardKey key) {
    VividId id = vv_lookup(ui, ui->focus);
    if (!id && ui->hover_count) id = vv_lookup(ui, ui->hover[0]);
    for (; id; id = ui->nodes[id].parent) {
        const VvNode *n = &ui->nodes[id];
        if (n->desc.role != VV_SCROLL || !n->desc.keep_scroll || n->limit_y <= 0) continue;
        const float page = n->rect.h * 0.9f;
        const float y = n->scroll_y + (key == VV_PAGE_DOWN ? page : key == VV_PAGE_UP ? -page :
            key == VV_DOWN ? 40 : key == VV_UP ? -40 : key == VV_HOME ? -1e9f : key == VV_END ? 1e9f : 0);
        const float to = vv_clamp(y, 0, n->limit_y);
        if (to == n->scroll_y) continue;
        vivid_scroll_set(ui, n->key, (VividPoint){n->scroll_x, to});
        return true;
    }
    return false;
}

static bool dismiss(Vivid *ui) {
    for (unsigned i = ui->layer_count; i--;)
        if (vv_deliver(ui, ui->layers[i], (VividEvent){.kind = VV_DISMISS})) return true;
    return false;
}

static bool menu(Vivid *ui, VividId id) {
    if (!id) return false;
    const VividRect r = ui->nodes[id].rect;
    return vv_dispatch(ui, id, (VividEvent){.kind = VV_MENU,
        .x = r.x + fminf(r.w / 2, 24), .y = r.y + r.h / 2});
}

static bool writes(const VividNode *d) {
    return d->input || !plain(d) || d->listen & VV_LISTEN(VV_TEXT_INPUT);
}

bool vv_key(Vivid *ui, const VvPress *t) {
    const VividKeyboardKey key = t->key;
    const unsigned modifiers = (t->modifiers & ~(unsigned)VV_FUNCTION) | (ui->modifiers & VV_CAPS);
    const VividId id = vv_lookup(ui, ui->focus);
    const bool usable = id && vv_focusable(&ui->nodes[id]);
    const bool tab = key == VV_TAB && !(modifiers & (VV_CONTROL | VV_ALT | VV_SUPER));
    const VividEvent e = {.kind = VV_KEY_DOWN, .keyboard = key, .modifiers = modifiers, .repeat = t->repeat};
    if (vv_capture(ui, id, e)) return true;
    if (usable && plain(&ui->nodes[id].desc) && control(ui, id, key, modifiers)) return true;
    if (tab) {
        for (VividId up = id; up; up = ui->nodes[up].parent)
            if (!plain(&ui->nodes[up].desc) && vv_deliver(ui, up, e)) return true;
        return vivid_focus_move(ui, (modifiers & VV_SHIFT) != 0);
    }
    if (vv_bubble(ui, id, e)) return true;
    if (usable && !plain(&ui->nodes[id].desc) && control(ui, id, key, modifiers)) return true;
    if (key == VV_ESCAPE && dismiss(ui)) return true;
    if (key == VV_MENU_KEY || (key == VV_F10 && modifiers == VV_SHIFT)) return menu(ui, id);
    if (usable && vv_types(key, modifiers) && (ui->nodes[id].desc.editor || ui->nodes[id].desc.input ||
            ui->nodes[id].desc.role == VV_TEXTBOX || (key >= VV_CHARACTER && writes(&ui->nodes[id].desc))))
        return false;
    VividEvent rest = e;
    rest.target = ui->focus;
    if (vv_app_event(ui, rest)) return !(modifiers & (VV_CONTROL | VV_SUPER));
    return !(modifiers & (VV_CONTROL | VV_ALT | VV_SUPER)) && scroll(ui, key);
}

bool vivid_keystroke(Vivid *ui, VividKeystroke stroke) {
    if (!ui || !ui->frame) return false;
    const VvPress key = vv_typed(&stroke);
    if (!key.key) return false;
    if (key.key >= VV_SHIFT_KEY && key.key <= VV_FUNCTION_KEY) return vv_tap(ui, key.key);
    ui->modifiers = stroke.modifiers;
    ui->inputs++;
    ui->lone.used = true;
    ui->tip.shown = false;
    if (vv_watch(ui, VV_KEY_BEFORE, &key, 0)) return true;
    if (key.key == VV_ESCAPE && ui->drag.live) { vivid_drag_cancel(ui); return true; }
    if (vv_shortcut(ui, &key)) return true;
    const bool used = vv_key(ui, &key);
    vv_watch(ui, VV_KEY_AFTER, &key, 0);
    return used;
}

bool vivid_keyboard(Vivid *ui, VividKeyboardKey key, unsigned modifiers) {
    return vivid_keystroke(ui, (VividKeystroke){.key = key, .modifiers = modifiers});
}

bool vv_menu_key(Vivid *ui, VividKeyboardKey key, unsigned modifiers) {
    vv_chord_flush(ui);
    const bool used = vivid_keyboard(ui, key, modifiers);
    vv_chord_flush(ui);
    return used;
}

bool vivid_key_up(Vivid *ui, VividKeyboardKey key, unsigned modifiers) {
    if (!ui || !ui->frame) return false;
    ui->modifiers = modifiers;
    const VividEvent e = {.kind = VV_KEY_UP, .keyboard = key, .modifiers = modifiers};
    return vv_dispatch(ui, vv_lookup(ui, ui->focus), e) || vv_app_event(ui, e);
}

bool vivid_modifiers(Vivid *ui, unsigned modifiers) {
    if (!ui) return false;
    const bool ran = vv_lone(ui, modifiers);
    if (ui->modifiers == modifiers) return ran;
    ui->modifiers = modifiers;
    return vv_app_event(ui, (VividEvent){.kind = VV_MODIFIERS, .modifiers = modifiers}) || ran;
}

void vv_activate(Vivid *ui, bool active) {
    ui->shown.active = active;
    ui->dirty = true;
    ui->lone.used = true;
    if (!active) { vv_chord_flush(ui); vivid_modifiers(ui, 0); }
    vv_app_event(ui, (VividEvent){.kind = VV_ACTIVE, .value = active});
}

static void name(char out[128], const char *text) {
    size_t n = strlen(text);
    if (n > 127) for (n = 127; n && ((unsigned char)text[n] & 0xc0) == 0x80;) n--;
    memcpy(out, text, n);
    out[n] = 0;
}

void vv_layout_set(VividKeyboardLayout *out, const char *id, const char *title) {
    name(out->id, id ? id : "");
    name(out->name, title && *title ? title : out->id);
}

bool vivid_keyboard_layout(Vivid *ui, VividKeyboardLayout *out) {
    if (!ui || !out) return false;
    *out = (VividKeyboardLayout){0};
    const VvHost *host = ui->hub->host;
    return host->keyboard && host->keyboard(ui->hub->host_data, out) && out->id[0];
}

void vv_keyboard_changed(VvHub *hub) {
    uint64_t at = 0;
    const uint64_t last = hub->opened;
    vv_dirty_all(hub);
    for (Vivid *ui; (ui = vv_window_after(hub, &at, last));) {
        VividKeyboardLayout now;
        vv_app_event(ui, (VividEvent){.kind = VV_KEYBOARD,
            .text = vivid_keyboard_layout(ui, &now) ? now.id : NULL});
    }
}
