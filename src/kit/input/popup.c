#include "input.h"

enum { TALLEST = 280, PAGE = 8 };

typedef struct { const VvPopup *p; float row, detail, heading; } Measure;

static const VividOption *option(const VvPopup *p, size_t row) {
    const int64_t at = p->picks->shown[row].index;
    return at >= 0 ? &p->options[at] : NULL;
}

static const char *group(const VvPopup *p, size_t row) {
    const VividOption *o = option(p, row), *up = row ? option(p, row - 1) : NULL;
    if (!o || !o->group || (up && up->group && (up->group == o->group || !strcmp(up->group, o->group))))
        return NULL;
    return o->group;
}

static float height(const void *context, size_t row) {
    const Measure *m = context;
    const VividOption *o = option(m->p, row);
    return (o && o->detail ? m->detail : m->row) + (group(m->p, row) ? m->heading : 0);
}

void vv_popup(Vivid *ui, VividId parent, VvPopup p) {
    VividNode n = vv_panel(ui, parent, vivid_subkey(p.key, "panel"));
    n.role = VV_LIST;
    n.anchor_to = p.anchor;
    n.match_width = true;
    n.trap = p.trap;
    n.tab_index = p.trap ? 0 : VV_KEEP_FOCUS;
    n.max_height = TALLEST;
    n.handler = p.panel;
    n.context = p.context;
    vv_rows(ui, vivid_node(ui, parent, n), &p, TALLEST);
}

static void row(Vivid *ui, VividId parent, const VvPopup *p, size_t i, float height_of) {
    const VvPick *pick = &p->picks->shown[i];
    const VividOption *o = option(p, i);
    const bool checked = o && p->checked && p->checked(p->context, pick->index);
    const VividKey key = vivid_indexkey(vivid_subkey(p->key, "row"), (uint64_t)pick->index);
    const VividId id = vv_item(ui, parent, key, (VvItem){
        .label = o ? o->label : pick->label, .detail = o ? o->detail : NULL, .size = p->size,
        .icon = p->boxes ? checked ? "square-check" : "square" : o ? o->icon : "plus",
        .disabled = pick->disabled, .checked = checked && !p->boxes, .current = (int64_t)i == p->list->at},
        p->pick, p->context, (int64_t)i);
    if (id == VV_NONE) return;
    VividNode *d = &ui->nodes[id].desc;
    if (p->disabled) d->disabled = true;
    if (p->boxes && checked) {
        d->checked = true;
        const VividColor soft = vv_soft(vivid_theme(ui), VV_ACCENT);
        d->fill = d->fill.a > 0 ? vivid_mix(soft, vivid_theme(ui)->primary, 0.15f) : soft;
    }
    if (height_of > 0) { d->height = height_of; d->clip = true; }
    else if (p->list->scroll && (int64_t)i == p->list->at) vivid_reveal(ui, key);
}

void vv_rows(Vivid *ui, VividId parent, const VvPopup *p, float room) {
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics metrics = vv_metrics(p->size);
    const VvPicks *picks = p->picks;
    const VividKey scroll = vivid_subkey(p->key, "rows");
    const VividId rows = VV_NODE(ui, parent, .role = VV_SCROLL, .id = scroll, .keep_scroll = true,
        .padding = 4, .gap = 2, .align = VV_STRETCH, .height = p->boxes ? VV_FLEX(1) : 0);
    if (!picks->count && p->empty) {
        VividNode none = vv_line(t, p->empty, metrics.text, t->dimmed);
        none.pad = (VividEdges){6, 10, 6, 10};
        vivid_node(ui, rows, none);
    }
    const float detail = t->text_size[0] * 1.3f, plain = metrics.height - 6;
    const Measure m = {p, plain, fmaxf(plain, metrics.text * 1.3f + detail + 8), detail + 10};
    const VvSpan span = vv_span(ui, scroll, picks->count, 2, room,
        p->list->scroll ? p->list->at : -1, height, &m);
    const bool whole = span.last - span.first == picks->count;
    if (span.above > 0) VV_NODE(ui, rows, .height = span.above, .rigid = true);
    for (size_t i = span.first; i < span.last; ++i) {
        const VividOption *o = option(p, i);
        const char *heading = group(p, i);
        if (heading) vv_heading(ui, rows, heading);
        row(ui, rows, p, i, whole ? 0 : o && o->detail ? m.detail : m.row);
    }
    if (span.below > 0) VV_NODE(ui, rows, .height = span.below, .rigid = true);
    p->list->scroll = false;
}

bool vv_popup_key(Vivid *ui, VvList *l, const VividEvent *e, const VvPicks *p) {
    if (e->kind != VV_KEY_DOWN || !p->count || (e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER)))
        return false;
    if (e->keyboard == VV_UP || e->keyboard == VV_DOWN)
        return vv_list_key(ui, l, e, p->shown, p->count, vv_pick_row);
    if (e->keyboard != VV_PAGE_UP && e->keyboard != VV_PAGE_DOWN) return false;
    const int64_t step = e->keyboard == VV_PAGE_UP ? -1 : 1, last = (int64_t)p->count - 1;
    int64_t to = l->at + step * PAGE;
    to = to < 0 ? 0 : to > last ? last : to;
    while (to != l->at && p->shown[to].disabled) {
        if (to + step < 0 || to + step > last) return true;
        to += step;
    }
    l->at = to;
    l->scroll = true;
    return true;
}
