#include "../devtools.h"

enum { ALL, FLOATING };

static void pill(Vivid *ui, VvPanel *p, uint64_t at) { (void)ui; p->pills[VV_DEV_LAYERS] = (unsigned)at; }
static void choose(Vivid *ui, VvPanel *p, uint64_t id) { (void)ui; vv_dev_panel_select(p, id, true); }
static void open(Vivid *ui, VvPanel *p, uint64_t id) {
    vv_dev_panel_tab(p, VV_DEV_ELEMENTS);
    choose(ui, p, id);
}

typedef struct { float area; uint32_t at; } Size;
static int larger(const void *a, const void *b) {
    const Size *x = a, *y = b;
    return x->area != y->area ? x->area > y->area ? -1 : 1 : x->at < y->at ? -1 : x->at > y->at;
}

static void sort(VvPanel *p) {
    const VvTree *t = &p->tree;
    if (p->ordered == p->version && p->order_count) return;
    Size *sizes = malloc(t->count * sizeof(*sizes));
    p->order_count = 0;
    if (!sizes || !vv_reserve((void **)&p->order, &p->order_capacity, t->count,
            sizeof(*p->order), VV_MAX_NODES + 1)) {
        free(sizes);
        return;
    }
    unsigned count = 0;
    for (uint32_t i = 1; i < t->count; ++i) {
        const VvElement *e = &t->items[i];
        if (e->seen) sizes[count++] = (Size){e->rect.w * e->rect.h, i};
    }
    qsort(sizes, count, sizeof(*sizes), larger);
    for (unsigned i = 0; i < count; ++i) p->order[i] = sizes[i].at;
    p->order_count = count;
    p->ordered = p->version;
    free(sizes);
}

typedef struct { const VvPanel *p; const uint64_t *ids; const uint32_t *rows; bool wide; } Rows;

static const char *two(Vivid *ui, float a, const char *between, float b) {
    return vivid_format(ui, "%s%s%s", vv_dev_number(ui, a, 0), between, vv_dev_number(ui, b, 0));
}

static void row(Vivid *ui, VividId parent, size_t i, void *data) {
    const Rows *r = data;
    const VvPanel *p = r->p;
    const VvInk *ink = &p->ink;
    const VvElement *e = &p->tree.items[r->rows[i]];
    const bool on = e->name_id == p->selected;
    const VividColor dim = on ? ink->on_selected : ink->dim;
    const char *key = vv_dev_tree_text(&p->tree, *vv_dev_tree_text(&p->tree, e->key_text) ? e->key_text :
        e->label);
    vv_dev_cell(ui, parent, p, *key ? vivid_format(ui, "%s  %s", e->name, key) : e->name, VV_FLEX(1),
        on ? ink->on_selected : ink->tag, false);
    vv_dev_cell(ui, parent, p, vivid_format(ui, "%d", e->layer), 52, dim, true);
    vv_dev_cell(ui, parent, p, vivid_format(ui, "%u", e->depth), 52, dim, true);
    if (r->wide) vv_dev_cell(ui, parent, p, two(ui, e->rect.x, ", ", e->rect.y), 90, dim, true);
    vv_dev_cell(ui, parent, p, two(ui, e->rect.w, " \xc3\x97 ", e->rect.h), 90, dim, true);
    if (r->wide)
        vv_dev_cell(ui, parent, p, vv_dev_count(ui, (size_t)(e->rect.w * e->rect.h), "", ""), 90, dim, true);
}

void vv_dev_tab_layers(Vivid *ui, VividId parent, VvPanel *p) {
    static const VvChoice pills[] = {{"By area", NULL}, {"Floating layers", NULL}};
    const VvTree *t = &p->tree;
    const VividId bar = vivid_node(ui, parent, vv_dev_bar(p, 28, false));
    vv_dev_strip(ui, bar, p, "Layers to show", pills, 2, p->pills[VV_DEV_LAYERS], false, pill);
    vv_dev_filter(ui, bar, p, VV_DEV_LAYERS, "Filter layers");
    if (t->count) sort(p);
    uint64_t *ids = vv_alloc(&ui->arena, (p->order_count + 1) * sizeof(*ids));
    uint32_t *rows = vv_alloc(&ui->arena, (p->order_count + 1) * sizeof(*rows));
    const char *filter = p->filters[VV_DEV_LAYERS];
    size_t count = 0;
    for (unsigned i = 0; ids && rows && i < p->order_count; ++i) {
        const VvElement *e = &t->items[p->order[i]];
        if (p->pills[VV_DEV_LAYERS] == FLOATING && e->layer <= 0) continue;
        if (!vv_dev_has(e->name, filter) && !vv_dev_has(vv_dev_tree_text(t, e->key_text), filter) &&
                !vv_dev_has(vv_dev_tree_text(t, e->label), filter)) continue;
        ids[count] = e->name_id;
        rows[count++] = p->order[i];
    }
    if (!count) {
        vv_dev_empty(ui, parent, p, !p->order_count ? "No layers" : *filter ? "No layer matches" :
            "Nothing floats above the page");
        return;
    }
    const bool wide = vv_dev_panel_width(p) >= 520;
    const VvColumn columns[] = {{"Element", VV_FLEX(1), false}, {"Layer", 52, true}, {"Depth", 52, true},
        {"Position", 90, true}, {"Size", 90, true}, {"Area, points\xc2\xb2", 90, true}};
    const VvColumn narrow[] = {columns[0], columns[1], columns[2], columns[4]};
    vv_dev_head(ui, parent, p, wide ? columns : narrow, wide ? 6 : 4);
    Rows r = {p, ids, rows, wide};
    vv_dev_rows(ui, parent, (VvRows){.panel = p, .part = "layers", .label = "Layers", .row = row, .data = &r,
        .ids = ids, .count = count, .current = p->selected, .role = VV_TABLE, .choose = choose, .open = open,
        .point = vv_dev_point, .striped = true});
}
