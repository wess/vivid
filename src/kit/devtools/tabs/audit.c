#include "../devtools.h"

static void pill(Vivid *ui, VvPanel *p, uint64_t at) { (void)ui; p->pills[VV_DEV_AUDIT] = (unsigned)at; }
static void choose(Vivid *ui, VvPanel *p, uint64_t id) { (void)ui; p->chosen[VV_DEV_AUDIT] = id; }

typedef struct { uint32_t finding; bool head; unsigned count; } Line;
typedef struct { const VvPanel *p; const uint64_t *ids; const Line *lines; } Rows;

static uint64_t number(const VvTree *t, const VvFinding *f) {
    return vv_mix(t->items[f->element].name_id + f->rule + 1);
}

static const VvFinding *find(const VvPanel *p, uint64_t id) {
    for (unsigned i = 0; id && i < p->tree.finding_count; ++i)
        if (number(&p->tree, &p->tree.findings[i]) == id) return &p->tree.findings[i];
    return NULL;
}

static void point(Vivid *ui, VvPanel *p, uint64_t id) {
    (void)ui;
    const VvFinding *f = find(p, id);
    const uint64_t over = f ? p->tree.items[f->element].name_id : 0;
    if (p->over == over) return;
    p->over = over;
    vv_dev_panel_redraw_target(p);
}

static void select_finding(Vivid *ui, VvPanel *p, uint64_t id) {
    const VvFinding *f = find(p, id);
    choose(ui, p, id);
    if (f) vv_dev_panel_select(p, p->tree.items[f->element].name_id, true);
}

static void open(Vivid *ui, VvPanel *p, uint64_t id) {
    select_finding(ui, p, id);
    if (find(p, id)) vv_dev_panel_tab(p, VV_DEV_ELEMENTS);
}

static VividColor tint(const VvInk *ink, unsigned severity) {
    return severity == VV_DEV_SEVERE ? ink->danger : severity == VV_DEV_CAUTION ? ink->warning : ink->info;
}

static void row(Vivid *ui, VividId parent, size_t i, void *data) {
    static const char *const icons[] = {"info", "triangle-alert", "circle-x"};
    static const char *const names[] = {"Notice", "Warning", "Error"};
    const Rows *r = data;
    const VvPanel *p = r->p;
    const VvInk *ink = &p->ink;
    const VvFinding *f = &p->tree.findings[r->lines[i].finding];
    if (r->lines[i].head) {
        const VividId box = VV_NODE(ui, parent, .role = VV_HEADING, .flow = VV_ROW, .align = VV_CENTER,
            .gap = 6, .width = VV_FLEX(1), .height = VV_FILL, .fill = ink->chrome, .pad = {0, 8, 0, 8});
        VividNode title = vv_dev_words(p, vv_dev_rule_names[f->rule], ink->text);
        title.weight = 600;
        vivid_node(ui, box, title);
        vivid_node(ui, box, vv_dev_words(p, vv_dev_count(ui, r->lines[i].count, "", ""), ink->dim));
        return;
    }
    const VvElement *e = &p->tree.items[f->element];
    const bool on = r->ids[i] == p->chosen[VV_DEV_AUDIT];
    const VividId mark = VV_NODE(ui, parent, .role = VV_IMAGE, .label = names[f->severity], .margin = {0, 0,
        0, 10}, .rigid = true);
    vv_icon(ui, mark, icons[f->severity], 12, on ? ink->on_selected : tint(ink, f->severity));
    const char *key = vv_dev_tree_text(&p->tree, e->key_text ? e->key_text : e->label ? e->label : e->words);
    vv_dev_cell(ui, parent, p, *key ? vivid_format(ui, "%s  %s", e->name, key) : e->name,
        vv_dev_panel_width(p) < 480 ? 150 : 220, on ? ink->on_selected : ink->tag, false);
    vv_dev_cell(ui, parent, p, f->message, VV_FLEX(1), on ? ink->on_selected : ink->text, false);
}

void vv_dev_tab_audit(Vivid *ui, VividId parent, VvPanel *p) {
    const VvTree *t = &p->tree;
    unsigned counts[3] = {0};
    for (unsigned i = 0; i < t->finding_count; ++i) counts[t->findings[i].severity]++;
    const VvChoice pills[] = {{"All", NULL}, {vv_dev_count(ui, counts[2], "error", "errors"), NULL},
        {vv_dev_count(ui, counts[1], "warning", "warnings"), NULL},
        {vv_dev_count(ui, counts[0], "notice", "notices"), NULL}};
    const VividId bar = vivid_node(ui, parent, vv_dev_bar(p, 28, false));
    vv_dev_strip(ui, vv_dev_across(ui, bar, p, "severities"), p, "Findings to show", pills, 4,
        p->pills[VV_DEV_AUDIT], false, pill);
    VividNode total = vv_dev_words(p,
        vivid_format(ui, "%s checked", vv_dev_count(ui, p->elements, "node", "nodes")), p->ink.dim);
    total.rigid = true;
    vivid_node(ui, bar, total);
    uint64_t *ids = vv_alloc(&ui->arena, (t->finding_count + VV_DEV_RULES * 3 + 1) * sizeof(*ids));
    Line *lines = vv_alloc(&ui->arena, (t->finding_count + VV_DEV_RULES * 3 + 1) * sizeof(*lines));
    size_t count = 0, head = 0;
    for (unsigned i = 0; ids && lines && i < t->finding_count; ++i) {
        const VvFinding *f = &t->findings[i];
        if (p->pills[VV_DEV_AUDIT] && f->severity != 3 - p->pills[VV_DEV_AUDIT]) continue;
        const VvFinding *last = count ? &t->findings[lines[count - 1].finding] : NULL;
        if (!last || last->rule != f->rule || last->severity != f->severity) {
            head = count;
            ids[count] = 0;
            lines[count++] = (Line){i, true, 0};
        }
        lines[head].count++;
        ids[count] = number(t, f);
        lines[count++] = (Line){i, false, 0};
    }
    if (!count) {
        vv_dev_empty(ui, parent, p, !t->count ? "Nothing to audit yet" :
            t->finding_count ? "None of this kind" : "No issues found");
        return;
    }
    Rows r = {p, ids, lines};
    vv_dev_rows(ui, parent, (VvRows){.panel = p, .part = "findings", .label = "Findings", .row = row,
        .data = &r, .ids = ids, .count = count, .current = p->chosen[VV_DEV_AUDIT], .choose = select_finding,
        .open = open, .point = point});
    if (t->finding_total > t->finding_count) {
        const VividId below = vivid_node(ui, parent, vv_dev_bar(p, 23, true));
        vivid_node(ui, below,
            vv_dev_words(p,
            vivid_format(ui, "%s are not shown", vv_dev_count(ui, t->finding_total - t->finding_count,
            "finding", "findings")), p->ink.dim));
    }
}
