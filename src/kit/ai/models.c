#include "ai.h"
#include "../input/input.h"

enum { TALLEST = 320, WIDEST = 420, NARROWEST = 260 };
typedef struct { VvWire wire; const VividModel *models; size_t count; int64_t selected; } Pick;

static VvList *list(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "models"), sizeof(VvList), NULL);
}

static const char *name(const VividModel *m) { return m->label ? m->label : m->id ? m->id : ""; }

static bool row(const void *rows, size_t i, const char **label) {
    *label = name((const VividModel *)rows + i);
    return true;
}

static const VividModel *copies(Vivid *ui, const VividModel *models, size_t count) {
    VividModel *copy = count && count <= SIZE_MAX / sizeof(*copy) ? vivid_copy(ui, models,
        count * sizeof(*copy)) : NULL;
    for (size_t i = 0; copy && i < count; ++i) {
        copy[i].id = vv_copy_text(ui, copy[i].id);
        copy[i].label = vv_copy_text(ui, copy[i].label);
        copy[i].detail = vv_copy_text(ui, copy[i].detail);
    }
    return copy;
}

static int64_t find(const VividModel *models, size_t count, const char *id) {
    for (size_t i = 0; id && i < count; ++i) if (models[i].id && !strcmp(models[i].id, id)) return (int64_t)i;
    return -1;
}

static bool choose(Vivid *ui, const Pick *c, int64_t at) {
    VvList *l = list(ui, c->wire.key);
    if (l) l->open = false;
    ui->dirty = true;
    if (at < 0 || (size_t)at >= c->count || at == c->selected) return true;
    VividModel model = c->models[at];
    VvWire wire = c->wire;
    wire.index = at;
    vv_send(ui, &wire, (VividEvent){.kind = VV_CHANGE, .text = model.id, .value = (float)at, .data = &model});
    return true;
}

static bool trigger(Vivid *ui, const VividEvent *e, void *context) {
    const Pick *c = context;
    VvList *l = list(ui, c->wire.key);
    const bool arrow = e->kind == VV_KEY_DOWN && (e->keyboard == VV_DOWN || e->keyboard == VV_UP);
    if (!l || (e->kind != VV_PRESS && !arrow)) return false;
    l->open = arrow || !l->open;
    l->at = c->selected;
    l->scroll = true;
    return true;
}

static bool pick(Vivid *ui, const VividEvent *e, void *context) {
    return e->kind == VV_PRESS && choose(ui, context, e->index);
}

static bool panel(Vivid *ui, const VividEvent *e, void *context) {
    const Pick *c = context;
    VvList *l = list(ui, c->wire.key);
    if (!l) return false;
    if (e->kind == VV_OUTSIDE && vivid_key_hovered(ui, c->wire.key)) return false;
    if (e->kind == VV_OUTSIDE || e->kind == VV_DISMISS) { l->open = false; return true; }
    if (vv_list_key(ui, l, e, c->models, c->count, row)) return true;
    if (e->kind != VV_KEY_DOWN) return e->kind == VV_PRESS;
    if (e->keyboard == VV_ENTER || e->keyboard == VV_SPACE) return choose(ui, c, l->at);
    if (e->keyboard == VV_TAB) l->open = false;
    return false;
}

typedef struct { const VividModel *models; float plain, detail; } Heights;
static float height(const void *context, size_t i) {
    const Heights *h = context;
    return h->models[i].detail ? h->detail : h->plain;
}

static void rows(Vivid *ui, VividId parent, const Pick *c, VvList *l, VividScale size) {
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics m = vv_metrics(size);
    const VividKey scroll = vivid_subkey(c->wire.key, "rows"), each = vivid_subkey(c->wire.key, "row");
    const VividId view = VV_NODE(ui, parent, .role = VV_SCROLL, .id = scroll, .keep_scroll = true,
        .padding = 4, .gap = 2, .align = VV_STRETCH);
    if (!c->count) {
        VividNode none = vv_line(t, "No models", m.text, t->dimmed);
        none.pad = (VividEdges){6, 10, 6, 10};
        vivid_node(ui, view, none);
    }
    const Heights h = {c->models, m.height - 6, m.text * 1.3f + t->text_size[0] * 1.3f + 8};
    const VvSpan span = vv_span(ui, scroll, c->count, 2, TALLEST, l->scroll ? l->at : -1, height, &h);
    const bool whole = span.last - span.first == c->count;
    char tokens[VV_COUNT_TEXT];
    if (span.above > 0) VV_NODE(ui, view, .height = span.above, .rigid = true);
    for (size_t i = span.first; i < span.last; ++i) {
        const VividModel *model = &c->models[i];
        const VividKey key = vivid_indexkey(each, i);
        const VividId id = vv_item(ui, view, key, (VvItem){.label = name(model), .detail = model->detail,
            .size = size, .trailing = model->context ? vivid_format(ui, "%s context",
            vv_count_text(tokens, model->context)) : NULL, .checked = (int64_t)i == c->selected,
            .current = (int64_t)i == l->at}, pick, (void *)(uintptr_t)c, (int64_t)i);
        if (id == VV_NONE) return;
        if (!whole) { ui->nodes[id].desc.height = height(&h, i); ui->nodes[id].desc.clip = true; }
        else if (l->scroll && (int64_t)i == l->at) vivid_reveal(ui, key);
    }
    if (span.below > 0) VV_NODE(ui, view, .height = span.below, .rigid = true);
    l->scroll = false;
}

VividId vivid_modelpicker(Vivid *ui, VividId parent, VividModelPicker p) {
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics m = vv_metrics(p.size);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Model");
    VvList *l = list(ui, key);
    if (!p.models) p.count = 0;
    const int64_t selected = find(p.models, p.count, p.selected);
    const VividModel *model = selected >= 0 ? &p.models[selected] : NULL;
    Pick *c = vivid_copy(ui, &(Pick){.wire = VV_WIRE(key, p), .selected = selected}, sizeof(*c));
    if (!l || !c) return VV_NONE;
    if (p.disabled) l->open = false;
    if (l->open) {
        c->models = copies(ui, p.models, p.count);
        c->count = c->models ? p.count : 0;
        if (l->at >= (int64_t)c->count) l->at = -1;
    }
    VividNode box = {.fade = p.disabled ? 0.4f : 0};
    VV_PLACE_INPUT(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    VividNode n = vv_frame(t, l->open || vivid_key_focused(ui, key), p.error, p.size, p.radius);
    n.role = VV_COMBOBOX;
    n.label = VV_NAME(p) ? VV_NAME(p) : "Model";
    n.id = key;
    n.gap = 8;
    n.pad = (VividEdges){0, m.pad - 8, 0, m.pad - 6};
    n.focusable = n.no_ring = true;
    n.disabled = p.disabled;
    n.handler = trigger;
    n.context = c;
    const VividId frame = vivid_node(ui, inner, n);
    vv_icon(ui, frame, "cpu", m.text, t->dimmed);
    VividNode label = vv_line(t, model ? name(model) : p.placeholder ? p.placeholder : "Select a model",
        m.text, model ? t->text : t->dimmed);
    label.width = VV_FLEX(1);
    label.ellipsis = true;
    vivid_node(ui, frame, label);
    char tokens[VV_COUNT_TEXT];
    if (model && model->context)
        vivid_node(ui, frame, vv_line(t, vv_count_text(tokens, model->context), t->text_size[0], t->dimmed));
    vv_icon(ui, frame, "chevrons-up-down", m.text, t->dimmed);
    if (!l->open) return inner;
    VividNode open = vv_panel(ui, inner, vivid_subkey(key, "panel"));
    open.role = VV_LIST;
    open.label = n.label;
    open.anchor_to = key;
    open.match_width = open.trap = true;
    open.tab_index = 0;
    open.min_width = NARROWEST;
    open.max_width = WIDEST;
    open.max_height = TALLEST;
    open.handler = panel;
    open.context = c;
    rows(ui, vivid_node(ui, inner, open), c, l, p.size);
    return inner;
}
