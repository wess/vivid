#include "strip.h"

static VvAccess *access_of(Vivid *ui) {
    return vivid_state(ui, vivid_key("vivid menubar"), sizeof(VvAccess), NULL);
}

VividId vivid_menubar(Vivid *ui, VividId parent, VividMenuBar p) {
    const VvMetrics m = vv_metrics(p.size);
    const VividKey key = VV_KEYED(ui, parent, p, "Menu bar");
    VvAccess *a = access_of(ui);
    VvMenuState *s = vv_menu_state(ui, key);
    if (!a || !s) return VV_NONE;
    if (!p.items) p.count = 0;
    a->key = p.disabled ? 0 : key;
    a->count = p.count < sizeof(a->letters) ? p.count : sizeof(a->letters);
    bool focused = false;
    uint64_t used = 0;
    for (size_t i = 0; i < a->count; ++i) {
        const int64_t at = vv_strip_letter(&p.items[i], &used);
        const char c = at < 0 || p.items[i].disabled ? 0 : vv_menu_label(&p.items[i])[at];
        a->letters[i] = c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
        focused |= vivid_key_focused(ui, vv_strip_key(key, i));
    }
    a->shown = a->shown && (focused || s->open);
    VividNode box = {.label = "Menu bar"};
    VV_PLACE(box, p);
    return vv_strip(ui, parent, box, (VvStrip){.wire = VV_WIRE(key, p), .items = p.items, .count = p.count,
        .size = p.size, .height = m.height, .pad = m.pad - 6, .text = m.text, .gap = 2, .letters = a->shown});
}

static size_t usable(Vivid *ui, const VvAccess *a) {
    size_t i = 0;
    for (; i < a->count; ++i) {
        const VividId id = vv_lookup(ui, vv_strip_key(a->key, i));
        if (id && vv_focusable(&ui->nodes[id])) break;
    }
    return i;
}

static bool toggle(Vivid *ui, VvAccess *a) {
    VvMenuState *s = vv_menu_state(ui, a->key);
    const size_t first = usable(ui, a);
    if (!s || first == a->count) return false;
    const bool there = s->open || a->shown;
    s->open = a->shown = false;
    ui->dirty = true;
    if (there) { vv_focus(ui, vv_lookup(ui, a->back), ui->focus_visible); return true; }
    a->back = ui->focus;
    a->shown = true;
    vv_strip_open(ui, a->key, first, false);
    return true;
}

bool vivid_menubar_key(Vivid *ui, const VividEvent *e) {
    if (!ui || ui->building || !e) return false;
    VvAccess *a = access_of(ui);
    if (!a || !a->key || !vv_lookup(ui, a->key)) return false;
    if (e->kind == VV_MODIFIERS) {
        const unsigned held = e->modifiers & ~(unsigned)VV_CAPS;
        const bool tapped = a->held && !held && a->inputs == ui->inputs &&
                            (ui->shown.active || ui->hub->host == &vv_test_host);
        if (!a->held) a->inputs = ui->inputs;
        a->held = held == VV_ALT && (a->held || !a->modifiers);
        a->modifiers = held;
        return tapped && toggle(ui, a);
    }
    if (e->kind != VV_KEY_DOWN) return false;
    const unsigned modifiers = e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER);
    if (e->keyboard == VV_F10 && !modifiers) return toggle(ui, a);
    if (e->keyboard == VV_ESCAPE && a->shown) return toggle(ui, a);
    if (modifiers != VV_ALT) return false;
    for (size_t i = 0; i < a->count; ++i) {
        if (!a->letters[i] || a->letters[i] != (int)e->keyboard) continue;
        if (!a->shown) a->back = ui->focus;
        a->shown = true;
        vv_strip_open(ui, a->key, i, true);
        return true;
    }
    return false;
}
