#include "choice.h"

static bool usable(const VvGroup *g, int64_t i) {
    return i >= 0 && (size_t)i < g->count && !g->options[i].disabled;
}

static int64_t *last(Vivid *ui, const VvGroup *g) {
    return vivid_state(ui, vivid_subkey(g->wire.key, "stop"), sizeof(int64_t), NULL);
}

VvGroup *vv_choice_group(Vivid *ui, VvGroup g) {
    g.options = vv_options(ui, g.options, &g.count);
    if (g.checked) g.checked = vivid_copy(ui, g.checked, g.count * sizeof(*g.checked));
    if (g.selected < 0 || (size_t)g.selected >= g.count) g.selected = VV_NO_OPTION;
    const int64_t *at = last(ui, &g);
    g.stop = !g.multiple && g.selected >= 0 ? g.selected : at ? *at : 0;
    for (size_t i = 0; !usable(&g, g.stop) && i < g.count; ++i) g.stop = (int64_t)i;
    return vivid_copy(ui, &g, sizeof(g));
}

bool vv_choice_on(const VvGroup *g, size_t i) {
    return g->multiple ? g->checked && g->checked[i] : g->selected == (int64_t)i;
}

VividKey vv_choice_key(const VvGroup *g, size_t i) {
    return vivid_indexkey(vivid_subkey(g->wire.key, "option"), i);
}

static void choose(Vivid *ui, const VvGroup *g, int64_t i) {
    if (!usable(g, i)) return;
    const bool on = vv_choice_on(g, (size_t)i);
    if (on && !g->multiple && !g->clearable) return;
    VvWire wire = g->wire;
    wire.index = on && !g->multiple ? VV_NO_OPTION : i;
    vv_send(ui, &wire, (VividEvent){.kind = VV_CHANGE, .text = g->options[i].label,
                                    .value = g->multiple ? !on : (float)wire.index});
}

static int64_t next(const VvGroup *g, int64_t from, int step) {
    const int64_t n = (int64_t)g->count;
    for (int64_t tries = 0, i = from; tries < n; ++tries) {
        i += step;
        i = i < 0 ? n - 1 : i >= n ? 0 : i;
        if (usable(g, i)) return i;
    }
    return -1;
}

static bool keys(Vivid *ui, const VvGroup *g, const VividEvent *e) {
    if (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER)) return false;
    int64_t to;
    switch (e->keyboard) {
        case VV_LEFT: case VV_UP: to = next(g, e->index, -1); break;
        case VV_RIGHT: case VV_DOWN: to = next(g, e->index, 1); break;
        case VV_HOME: to = next(g, -1, 1); break;
        case VV_END: to = next(g, 0, -1); break;
        default: return false;
    }
    if (to < 0) return true;
    vivid_focus_key(ui, vv_choice_key(g, (size_t)to));
    if (!g->multiple && to != g->selected) choose(ui, g, to);
    return true;
}

static bool event(Vivid *ui, const VividEvent *e, void *context) {
    const VvGroup *g = context;
    if (e->kind == VV_PRESS) { choose(ui, g, e->index); return true; }
    if (e->kind == VV_KEY_DOWN) return keys(ui, g, e);
    if (e->kind != VV_FOCUS || e->value <= 0) return false;
    int64_t *at = last(ui, g);
    if (at) *at = e->index;
    return false;
}

VividNode vv_choice_node(const VvGroup *g, size_t i, VividRole role) {
    return (VividNode){
        .role = role, .id = vv_choice_key(g, i), .index = (int64_t)i, .label = g->options[i].label,
        .focusable = true, .tab_index = (int64_t)i == g->stop ? 0 : -1, .disabled = g->wire.disabled ||
        g->options[i].disabled, .checked = vv_choice_on(g, i), .handler = event,
        .context = (void *)(uintptr_t)g,
    };
}
