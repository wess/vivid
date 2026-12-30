#include "../devtools.h"

typedef struct { VvPanel *p; const uint32_t *rows; const uint16_t *levels; } Rows;

static void choose(Vivid *ui, VvPanel *p, uint64_t id) { (void)ui; vv_dev_panel_select(p, id, false); }

static void toggle(Vivid *ui, VvPanel *p, uint64_t id) {
    (void)ui;
    vivid_keys_set(&p->folded, id, !vivid_keys_has(&p->folded, id));
}

static void open(Vivid *ui, VvPanel *p, uint64_t id) {
    choose(ui, p, id);
    toggle(ui, p, id);
}

void vv_dev_point(Vivid *ui, VvPanel *p, uint64_t id) {
    (void)ui;
    if (p->over == id) return;
    p->over = id;
    vv_dev_panel_redraw_target(p);
}

static bool listed(const VvPanel *p, uint32_t i) { return !i || !p->components || p->tree.items[i].marked; }

static bool branch(const VvPanel *p, uint32_t i) {
    const VvElement *e = &p->tree.items[i];
    if (!p->components) return e->end > i + 1;
    for (uint32_t c = i + 1; c < e->end; ++c) if (p->tree.items[c].marked) return true;
    return false;
}

static uint32_t above(const VvPanel *p, uint32_t i) {
    do i = p->tree.items[i].parent; while (!listed(p, i));
    return i;
}

static bool keys(Vivid *ui, VvPanel *p, const VividEvent *e) {
    const uint32_t at = vv_dev_tree_find(&p->tree, p->selected);
    if (at == UINT32_MAX || (e->keyboard != VV_LEFT && e->keyboard != VV_RIGHT)) return false;
    const bool closed = vivid_keys_has(&p->folded, p->selected), inside = branch(p, at);
    if (e->keyboard == VV_LEFT && (closed || !inside)) {
        if (at) vv_dev_panel_select(p, p->tree.items[above(p, at)].name_id, true);
    } else if (e->keyboard == VV_LEFT || (closed && inside)) {
        toggle(ui, p, p->selected);
    } else if (inside) {
        uint32_t child = at + 1;
        while (!listed(p, child)) child++;
        vv_dev_panel_select(p, p->tree.items[child].name_id, true);
    }
    return true;
}

typedef struct { char text[960]; size_t used; VividSpan spans[64]; size_t count; } Markup;

static void put(Markup *m, const char *text, VividColor ink) {
    const size_t n = strlen(text);
    if (m->used + n >= sizeof(m->text) || m->count == sizeof(m->spans) / sizeof(*m->spans)) return;
    memcpy(m->text + m->used, text, n + 1);
    m->spans[m->count++] = (VividSpan){.start = m->used, .end = m->used + n, .ink = ink};
    m->used += n;
}

static void attribute(Markup *m, const VvInk *ink, const char *name, const char *value) {
    if (!*value) return;
    put(m, "  ", ink->dim);
    put(m, name, ink->attribute);
    put(m, "=", ink->dim);
    put(m, value, ink->value);
}

static void option(Vivid *ui, Markup *m, const VvInk *ink, const char *text) {
    const char *value = strchr(text, '=');
    if (!value) return;
    if (!strcmp(value, "=true")) {
        put(m, "  ", ink->dim);
        put(m, vivid_format(ui, "%.*s", (int)(value - text), text), ink->attribute);
    }
    else attribute(m, ink, vivid_format(ui, "%.*s", (int)(value - text), text), value + 1);
}

static void row(Vivid *ui, VividId parent, size_t i, void *data) {
    const Rows *r = data;
    const VvPanel *p = r->p;
    const VvTree *t = &p->tree;
    const VvElement *e = &t->items[r->rows[i]];
    const VvInk *ink = &p->ink;
    const bool on = e->name_id == p->selected, closed = vivid_keys_has(&p->folded, e->name_id) &&
        !*p->filters[VV_DEV_ELEMENTS];
    VV_NODE(ui, parent, .width = 6 + vv_min(r->levels[i] * 12.0f, vv_max(vv_dev_panel_width(p) / 2 - 60, 60)),
        .rigid = true);
    if (branch(p, r->rows[i])) {
        VividNode n = vv_dev_control(ui, p, vivid_indexkey(vv_dev_key(p, "fold", 0), e->name_id), toggle,
            e->name_id);
        n.label = closed ? "Open branch" : "Close branch";
        n.tab_index = VV_KEEP_FOCUS;
        n.no_ring = true;
        n.width = 16;
        n.height = VV_FILL;
        n.justify = VV_CENTER;
        vv_icon(ui, vivid_node(ui, parent, n), closed ? "chevron-right" : "chevron-down", 12,
            on ? ink->on_selected : ink->dim);
    } else {
        VV_NODE(ui, parent, .width = 16, .rigid = true);
    }
    Markup m = {.used = 0};
    put(&m, e->name, e->shown ? ink->tag : ink->dim);
    attribute(&m, ink, "key", vv_dev_tree_text(t, e->key_text));
    attribute(&m, ink, "label", vv_dev_tree_text(t, e->label));
    attribute(&m, ink, "text", vv_dev_tree_text(t, e->words));
    const char *given = vv_dev_tree_text(t, e->options);
    for (uint32_t k = 0; k < e->option_count; ++k, given += strlen(given) + 1) option(ui, &m, ink, given);
    if (e->layer > 0) attribute(&m, ink, "layer", vivid_format(ui, "%d", e->layer));
    if (e->disabled) put(&m, "  disabled", ink->attribute);
    if (e->hidden) put(&m, "  hidden", ink->attribute);
    VividNode n = vv_dev_code(p, m.text, on ? ink->on_selected : ink->text);
    n.width = VV_FLEX(1);
    n.ellipsis = true;
    n.pad = (VividEdges){0, 6, 0, 2};
    if (!on) { n.spans = m.spans; n.span_count = m.count; }
    vivid_node(ui, parent, n);
}

static bool matches(const VvTree *t, const VvElement *e, const char *filter) {
    const char *given = vv_dev_tree_text(t, e->options);
    for (uint32_t i = 0; i < e->option_count; ++i, given += strlen(given) + 1)
        if (vv_dev_has(given, filter)) return true;
    return vv_dev_has(e->name, filter) || vv_dev_has(vv_dev_tree_text(t, e->key_text), filter) ||
        vv_dev_has(vv_dev_tree_text(t, e->label), filter) ||
        vv_dev_has(vv_dev_tree_text(t, e->words), filter);
}

static size_t flatten(Vivid *ui, VvPanel *p, uint64_t **ids, uint32_t **rows, uint16_t **levels) {
    const VvTree *t = &p->tree;
    const char *filter = p->filters[VV_DEV_ELEMENTS];
    size_t count = 0;
    uint8_t *found = *filter ? vv_alloc(&ui->arena, t->count) : NULL;
    uint16_t *depth = vv_alloc(&ui->arena, t->count * sizeof(*depth));
    *ids = vv_alloc(&ui->arena, t->count * sizeof(**ids));
    *rows = vv_alloc(&ui->arena, t->count * sizeof(**rows));
    *levels = vv_alloc(&ui->arena, t->count * sizeof(**levels));
    if (!t->count || (*filter && !found) || !depth || !*ids || !*rows || !*levels) return 0;
    if (found) memset(found, 0, t->count);
    for (uint32_t i = t->count; found && i--;) {
        found[i] |= listed(p, i) && matches(t, &t->items[i], filter);
        if (i) found[t->items[i].parent] |= found[i];
    }
    for (uint32_t i = 0; i < t->count;) {
        const VvElement *e = &t->items[i];
        if (found && !found[i]) { i = e->end; continue; }
        const bool here = listed(p, i);
        depth[i] = (uint16_t)(i ? depth[e->parent] + (here ? 1 : 0) : 0);
        if (here) {
            (*ids)[count] = e->name_id;
            (*rows)[count] = i;
            (*levels)[count++] = depth[i];
        }
        i = !found && here && vivid_keys_has(&p->folded, e->name_id) ? e->end : i + 1;
    }
    return count;
}

static void crumbs(Vivid *ui, VividId parent, const VvPanel *p) {
    enum { MOST = 7 };
    uint32_t path[MOST], count = 0, at = vv_dev_tree_find(&p->tree, p->selected);
    if (at == UINT32_MAX) return;
    for (;; at = above(p, at)) {
        if (count < MOST) path[count++] = at;
        if (!at) break;
    }
    VividNode n = vv_dev_bar(p, 23, true);
    n.gap = 0;
    n.label = "Path of the element";
    const VividId bar = vivid_node(ui, parent, n);
    for (uint32_t i = count; i--;) {
        const VvElement *e = &p->tree.items[path[i]];
        const VividKey key = vv_dev_key(p, "crumb", e->name_id);
        VividNode c = vv_dev_control(ui, p, key, choose, e->name_id);
        c.label = e->name;
        c.height = 18;
        c.pad = (VividEdges){0, 5, 0, 5};
        c.radius = 4;
        c.fill = vivid_key_hovered(ui, key) ? p->ink.hover : (VividColor){0};
        vivid_node(ui, vivid_node(ui, bar, c), vv_dev_code(p, e->name, i ? p->ink.dim : p->ink.tag));
        if (i) vivid_node(ui, bar, vv_dev_words(p, "\xe2\x80\xba", p->ink.dim));
    }
}

static void scope(Vivid *ui, VvPanel *p, uint64_t at) { (void)ui; p->components = at != 0; }

void vv_dev_tab_elements(Vivid *ui, VividId parent, VvPanel *p) {
    static const VvChoice scopes[] = {{"All nodes", NULL}, {"Components", NULL}};
    uint64_t *ids;
    uint32_t *rows;
    uint16_t *levels;
    if (!p->tree.count) {
        vv_dev_empty(ui, parent, p, p->target ? "Waiting for the first frame" :
            "The inspected window is closed");
        return;
    }
    const VividId bar = vivid_node(ui, parent, vv_dev_bar(p, 28, false));
    vv_dev_strip(ui, bar, p, "Nodes to show", scopes, 2, p->components, false, scope);
    vv_dev_filter(ui, bar, p, VV_DEV_ELEMENTS, "Filter elements");
    const size_t count = flatten(ui, p, &ids, &rows, &levels);
    const bool beside = vv_dev_panel_width(p) >= 560;
    const VividId split = VV_NODE(ui, parent, .flow = beside ? VV_ROW : VV_COLUMN, .width = VV_FILL,
        .height = VV_FLEX(1), .align = VV_STRETCH);
    const VividId left = VV_NODE(ui, split, .width = beside ? VV_FLEX(1) : VV_FILL,
        .height = beside ? 0 : VV_FLEX(1), .align = VV_STRETCH, .clip = true);
    Rows r = {p, rows, levels};
    if (p->reveal) {
        for (size_t i = 0; i < count; ++i) if (ids[i] == p->selected) {
            vv_dev_rows_show(ui, p, "elements", i, VV_SHOW_NEAREST);
            break;
        }
        p->reveal = false;
    }
    if (count)
        vv_dev_rows(ui, left, (VvRows){.panel = p, .part = "elements", .label = "Elements", .row = row,
            .data = &r, .ids = ids, .count = count, .current = p->selected, .role = VV_TREE, .choose = choose,
            .open = open, .point = vv_dev_point, .key = keys});
    else vv_dev_empty(ui, left, p, "No element matches");
    crumbs(ui, left, p);
    const VividId side = VV_NODE(ui, split, .width = beside ? VV_DEV_SIDE : VV_FILL,
        .height = beside ? 0 : VV_FLEX(1), .align = VV_STRETCH, .rigid = beside, .outline = p->ink.line,
        .borders = {!beside, 0, 0, beside}, .pad = {!beside, 0, 0, beside}, .clip = true);
    vv_dev_styles(ui, side, p);
}
