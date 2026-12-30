#include "../kit.h"

static bool usable(const void *rows, size_t i, VvRow row) {
    const char *label = NULL;
    return row(rows, i, &label);
}

static int64_t next(const void *rows, size_t count, VvRow row, int64_t from, int step) {
    const int64_t n = (int64_t)count;
    int64_t i = from;
    for (int64_t tries = 0; tries < n; ++tries) {
        i += step;
        i = i < 0 ? n - 1 : i >= n ? 0 : i;
        if (usable(rows, (size_t)i, row)) return i;
    }
    return -1;
}

static bool begins(const char *label, const char *typed) {
    for (; *typed; ++typed, ++label) {
        const char a = *label >= 'A' && *label <= 'Z' ? (char)(*label + 32) : *label;
        const char b = *typed >= 'A' && *typed <= 'Z' ? (char)(*typed + 32) : *typed;
        if (a != b) return false;
    }
    return true;
}

static bool type(Vivid *ui, VvList *l, const char *text, const void *rows, size_t count, VvRow row) {
    const double now = vv_clock(ui);
    if (now - l->typed_at > 0.8) *l->typed = 0;
    l->typed_at = now;
    const size_t have = strlen(l->typed), more = strlen(text);
    if (have + more >= sizeof(l->typed)) return true;
    memcpy(l->typed + have, text, more + 1);
    const int64_t start = l->at < 0 ? 0 : have ? l->at : l->at + 1;
    for (size_t i = 0; i < count; ++i) {
        const size_t at = ((size_t)start + i) % count;
        const char *label = NULL;
        if (!row(rows, at, &label) || !label || !begins(label, l->typed)) continue;
        l->at = (int64_t)at;
        l->scroll = true;
        break;
    }
    return true;
}

bool vv_list_key(Vivid *ui, VvList *l, const VividEvent *e, const void *rows, size_t count, VvRow row) {
    if (!count) return false;
    if (e->kind == VV_TEXT_INPUT)
        return e->text && (*l->typed || strcmp(e->text, " ")) && type(ui, l, e->text, rows, count, row);
    if (e->kind != VV_KEY_DOWN || (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER))) return false;
    int64_t to;
    switch (e->keyboard) {
        case VV_DOWN: to = next(rows, count, row, l->at, 1); break;
        case VV_UP: to = next(rows, count, row, l->at < 0 ? 0 : l->at, -1); break;
        case VV_HOME: to = next(rows, count, row, -1, 1); break;
        case VV_END: to = next(rows, count, row, 0, -1); break;
        default: return false;
    }
    if (to >= 0) { l->at = to; l->scroll = true; }
    return true;
}

VividId vv_item(Vivid *ui, VividId parent, VividKey key, VvItem p, VividHandler handler,
                void *context, int64_t index) {
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics m = vv_metrics(p.size);
    const VividColor ink = p.danger ? vv_ink(t, VV_DANGER) : t->text;
    const bool lit = p.current || (vivid_key_hovered(ui, key) && !p.disabled);
    const VividId id = vivid_node(ui, parent, (VividNode){
        .role = VV_MENU_ITEM, .label = p.label, .id = key, .flow = VV_ROW, .align = VV_CENTER, .gap = 8,
        .min_height = m.height - 6, .pad = {4, 10, 4, 10}, .radius = vv_corner(t, VV_SCALE_AUTO),
        .fill = lit ? p.danger ? vv_soft(t, VV_RED) : t->hover : (VividColor){0}, .rigid = true,
        .handler = handler, .context = context, .index = index, .focusable = true, .tab_index = VV_KEEP_FOCUS,
        .disabled = p.disabled, .fade = p.disabled ? 0.5f : 0, .checked = p.checked, .no_ring = true});
    if (p.icon) vv_icon(ui, id, p.icon, m.text + 1, p.danger ? ink : t->dimmed);
    const VividId words = VV_NODE(ui, id, .width = VV_FLEX(1));
    VividNode label = vv_line(t, p.label ? p.label : "", m.text, ink);
    label.ellipsis = true;
    vivid_node(ui, words, label);
    if (p.detail) {
        VividNode detail = vv_line(t, p.detail, t->text_size[0], t->dimmed);
        detail.wrap = true;
        vivid_node(ui, words, detail);
    }
    if (p.trailing) vivid_node(ui, id, vv_line(t, p.trailing, t->text_size[0], t->dimmed));
    if (p.checked) vv_icon(ui, id, "check", m.text, t->primary);
    return id;
}

void vv_heading(Vivid *ui, VividId parent, const char *text) {
    const VividTheme *t = vivid_theme(ui);
    VividNode n = vv_line(t, text, t->text_size[0], t->dimmed);
    n.weight = 500;
    n.pad = (VividEdges){6, 10, 2, 10};
    n.rigid = true;
    vivid_node(ui, parent, n);
}

void vv_rule(Vivid *ui, VividId parent) {
    VV_NODE(ui, parent, .role = VV_SEPARATOR, .height = 1, .rigid = true, .margin = {4, 0, 4, 0},
            .fill = vivid_theme(ui)->border);
}
