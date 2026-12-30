#include "../devtools.h"

static void pill(Vivid *ui, VvPanel *p, uint64_t at) { (void)ui; p->sidebar = (VividDevSidebar)at; }

static void swatch(Vivid *ui, VividId parent, const VvPanel *p, VividColor color) {
    VV_NODE(ui, parent, .width = 10, .height = 10, .radius = 2, .border = 1, .outline = p->ink.line,
        .fill = color, .rigid = true, .margin = {2, 0, 0, 0});
}

static void rules(Vivid *ui, VividId parent, const VvPanel *p, const VvElement *e) {
    const VvFacts *f = &p->detail.styles;
    const VividId block = VV_NODE(ui, parent, .pad = {8, 10, 8, 10}, .gap = 3,
        .align = VV_STRETCH, .rigid = true);
    const VividId head = VV_NODE(ui, block, .flow = VV_ROW, .gap = 8,
        .justify = VV_BETWEEN, .align = VV_CENTER);
    vivid_node(ui, head, vv_dev_code(p, vivid_format(ui, "%s {", e->name), p->ink.tag));
    vv_dev_link(ui, head, p, vv_dev_key(p, "stylesource", 0), (VividDevSource){e->file, e->line}, p->ink.dim);
    if (!f->count) {
        VividNode none = vv_dev_code(p, "/* Nothing is set */", p->ink.dim);
        none.pad.left = 14;
        vivid_node(ui, block, none);
    }
    for (unsigned i = 0; i < f->count; ++i) {
        const VvFact *fact = &f->items[i];
        const VividId line = VV_NODE(ui, block, .flow = VV_ROW, .gap = 5, .pad = {0, 0, 0, 14});
        vivid_node(ui, line, vv_dev_code(p, vivid_format(ui, "%s:", fact->name), p->ink.property));
        if (fact->swatch) swatch(ui, line, p, fact->color);
        VividNode value = vv_dev_code(p, vivid_format(ui, "%s;", fact->value), p->ink.text);
        value.width = VV_FLEX(1);
        value.wrap = true;
        vivid_node(ui, line, value);
    }
    vivid_node(ui, block, vv_dev_code(p, "}", p->ink.tag));
}

static void facts(Vivid *ui, VividId parent, const VvPanel *p, const VvFacts *f) {
    for (unsigned i = 0; i < f->count; ++i) vv_dev_pair(ui, parent, p, f->items[i].name, f->items[i].value);
}

static const char *path(Vivid *ui, const VvPanel *p, uint32_t at) {
    enum { MOST = 12 };
    const char *out = p->tree.items[at].name;
    for (unsigned i = 0; at && out && i < MOST; ++i) {
        at = p->tree.items[at].parent;
        out = vivid_format(ui, "%s \xe2\x80\xba %s", i + 1 == MOST &&
            at ? "\xe2\x80\xa6" : p->tree.items[at].name, out);
    }
    return out;
}

static void node(Vivid *ui, VividId parent, const VvPanel *p, uint32_t at) {
    const VvElement *e = &p->tree.items[at];
    vv_dev_section(ui, parent, p, "Identity");
    vv_dev_pair(ui, parent, p, e->marked ? "Component" : "Node", e->name);
    vv_dev_pair(ui, parent, p, "Path", path(ui, p, at));
    if (e->file && *e->file) {
        const VividId line = VV_NODE(ui, parent, .flow = VV_ROW, .gap = 8,
            .pad = {3, 8, 3, 8}, .rigid = true);
        VividNode name = vv_dev_words(p, "Source", p->ink.dim);
        name.width = 104;
        name.rigid = true;
        vivid_node(ui, line, name);
        vv_dev_link(ui, line, p, vv_dev_key(p, "nodesource", 0),
            (VividDevSource){e->file, e->line}, p->ink.accent);
    }
    if (p->detail.options.count) {
        vv_dev_section(ui, parent, p, "Options");
        facts(ui, parent, p, &p->detail.options);
    }
    vv_dev_section(ui, parent, p, "Attributes");
    facts(ui, parent, p, &p->detail.attributes);
    if (!p->detail.attributes.count) vv_dev_pair(ui, parent, p, "None", "");
}

void vv_dev_styles(Vivid *ui, VividId parent, VvPanel *p) {
    static const VvChoice pills[] = {{"Styles", NULL}, {"Layout", NULL}, {"Node", NULL}};
    const VividId bar = vivid_node(ui, parent, vv_dev_bar(p, 28, false));
    vv_dev_strip(ui, bar, p, "Details", pills, VV_DEV_SIDEBARS, p->sidebar, false, pill);
    const uint32_t at = vv_dev_tree_find(&p->tree, p->selected);
    if (at == UINT32_MAX || !p->detail.live) {
        vv_dev_empty(ui, parent, p, p->selected ? "The element is gone" : "No element selected");
        return;
    }
    const VividId body = vv_dev_scroll(ui, parent, p, "details", "Details of the element");
    if (p->sidebar == VV_DEV_STYLES) rules(ui, body, p, &p->tree.items[at]);
    else if (p->sidebar == VV_DEV_NODE) node(ui, body, p, at);
    else {
        vv_dev_section(ui, body, p, "Box");
        vv_dev_box(ui, body, p, &p->tree.items[at]);
        vv_dev_section(ui, body, p, "Computed");
        facts(ui, body, p, &p->detail.layout);
    }
}
