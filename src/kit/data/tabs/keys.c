#include "tabs.h"

VvTabs *vv_tabs_copy(Vivid *ui, VvWire wire, const VividTab *tabs, size_t count, int64_t active) {
    if (!tabs || count > VV_MAX_NODES) count = 0;
    VvTabs *t = vv_alloc(&ui->arena, sizeof(*t));
    if (!t) return NULL;
    *t = (VvTabs){.wire = wire, .count = count, .active = active >= 0 &&
        (uint64_t)active < count ? active : VV_NO_OPTION};
    if (!count) return t;
    t->tabs = vv_alloc(&ui->arena, count * sizeof(*t->tabs));
    t->items = vivid_copy(ui, tabs, count * sizeof(*tabs));
    if (!t->tabs || !t->items) return NULL;
    const VividKey key = vivid_subkey(wire.key, "tab");
    for (size_t i = 0; i < count; ++i) {
        t->tabs[i] = vivid_indexkey(key, i);
        t->items[i].label = tabs[i].label ? vivid_copy(ui, tabs[i].label, strlen(tabs[i].label) + 1) : NULL;
        t->items[i].icon = NULL;
    }
    return t;
}

size_t vv_tabs_stop(const Vivid *ui, const VvTabs *t) {
    for (size_t i = 0; i < t->count; ++i) if (vivid_key_focused(ui, t->tabs[i])) return i;
    if (t->active >= 0 && !t->items[t->active].disabled) return (size_t)t->active;
    for (size_t i = 0; i < t->count; ++i) if (!t->items[i].disabled) return i;
    return 0;
}

void vv_tabs_send(Vivid *ui, const VvTabs *t, VividEventKind kind, size_t tab, float value) {
    VvWire wire = t->wire;
    wire.index = (int64_t)tab;
    vv_send(ui, &wire, (VividEvent){.kind = kind, .value = value,
        .text = tab < t->count ? t->items[tab].label : NULL});
}

static size_t next(const VvTabs *t, size_t from, bool back) {
    for (size_t i = from, tries = 0; tries < t->count; ++tries) {
        i = back ? (i ? i : t->count) - 1 : (i + 1) % t->count;
        if (!t->items[i].disabled) return i;
    }
    return from;
}

static bool pressed(Vivid *ui, const VvTabs *t, size_t at, const VividEvent *e) {
    const unsigned m = e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER);
    const VividKeyboardKey k = e->keyboard, back = t->vertical ? VV_UP : VV_LEFT,
        on = t->vertical ? VV_DOWN : VV_RIGHT;
    if (m == VV_ALT && t->kind && (k == back || k == on)) {
        const size_t to = k == back ? at - (at > 0) : at + (at + 1 < t->count);
        if (to != at) {
            vv_tabs_send(ui, t, VV_DROP, at, (float)to);
            vivid_focus_key(ui, t->tabs[to]);
        }
        return true;
    }
    if (m) return false;
    if ((k == VV_DELETE || k == VV_BACKSPACE) && t->closes) {
        if (!t->items[at].fixed) vv_tabs_send(ui, t, VV_DISMISS, at, 0);
        return true;
    }
    size_t to;
    if (k == back || k == on) to = next(t, at, k == back);
    else if (k == VV_HOME) to = next(t, t->count - 1, false);
    else if (k == VV_END) to = next(t, 0, true);
    else return false;
    vivid_focus_key(ui, t->tabs[to]);
    if (!t->manual && (int64_t)to != t->active) vv_tabs_send(ui, t, VV_CHANGE, to, 0);
    return true;
}

bool vv_tabs_event(Vivid *ui, const VividEvent *e, void *context) {
    const VvTabs *t = context;
    if (e->index < 0 || (size_t)e->index >= t->count) return false;
    const size_t at = (size_t)e->index;
    if (e->kind == VV_KEY_DOWN) return pressed(ui, t, at, e);
    if (e->kind != VV_PRESS) return false;
    if (e->index != t->active) vv_tabs_send(ui, t, VV_CHANGE, at, 0);
    return true;
}
