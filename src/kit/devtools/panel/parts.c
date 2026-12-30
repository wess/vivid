#include "../devtools.h"

VividKey vv_dev_key(const VvPanel *p, const char *part, uint64_t i) {
    const VividKey key = vivid_subkey(p->key, part);
    return i ? vivid_indexkey(key, i) : key;
}

typedef struct { uint64_t serial, value; VvRun run; } Act;

static bool act(Vivid *ui, const VividEvent *e, void *context) {
    const Act a = *(const Act *)context;
    VvPanel *p = e->kind == VV_PRESS ? vv_dev_panel_find(ui, a.serial) : NULL;
    if (!p) return false;
    a.run(ui, p, a.value);
    return true;
}

VividNode vv_dev_control(Vivid *ui, const VvPanel *p, VividKey key, VvRun run, uint64_t value) {
    const Act a = {p->serial, value, run};
    return (VividNode){.role = VV_BUTTON, .id = key, .flow = VV_ROW, .align = VV_CENTER, .focusable = true,
        .rigid = true, .ring = p->ink.accent, .handler = act, .context = vivid_copy(ui, &a, sizeof(a))};
}

VividNode vv_dev_words(const VvPanel *p, const char *text, VividColor ink) {
    return (VividNode){.role = VV_LABEL, .text = text, .font = vv_face(p->ink.theme),
        .font_size = vv_dev_small, .line_height = 1.3f, .ink = ink};
}

VividNode vv_dev_code(const VvPanel *p, const char *text, VividColor ink) {
    VividNode n = vv_dev_words(p, text, ink);
    n.font = vv_mono(p->ink.theme);
    return n;
}

VividId vv_dev_tool(Vivid *ui, VividId parent, const VvPanel *p, const char *icon, const char *label, bool on,
                    VvRun run, uint64_t value) {
    const VvInk *ink = &p->ink;
    const VividKey key = vv_dev_key(p, label, 0);
    VividNode n = vv_dev_control(ui, p, key, run, value);
    n.label = n.tooltip = label;
    n.width = 26;
    n.height = 24;
    n.justify = VV_CENTER;
    n.radius = 4;
    n.checked = on;
    n.fill = on ? ink->active : vivid_key_hovered(ui, key) ? ink->hover : (VividColor){0};
    const VividId id = vivid_node(ui, parent, n);
    vv_icon(ui, id, icon, 14, on ? ink->accent : ink->dim);
    return id;
}

VividNode vv_dev_bar(const VvPanel *p, float height, bool top) {
    return (VividNode){.flow = VV_ROW, .align = VV_CENTER, .height = height, .gap = 6, .pad = {0, 8, 0, 8},
        .rigid = true, .fill = p->ink.chrome, .outline = p->ink.line, .borders = {top ? 1 : 0, 0,
        top ? 0 : 1, 0}, .clip = true};
}

VividId vv_dev_cell(Vivid *ui, VividId parent, const VvPanel *p, const char *text, float width,
                    VividColor ink, bool end) {
    VividNode n = vv_dev_words(p, text, ink);
    n.width = width;
    n.rigid = width > 0;
    n.pad = (VividEdges){0, 6, 0, 6};
    n.ellipsis = true;
    n.text_align = end ? VV_TEXT_END : VV_TEXT_START;
    return vivid_node(ui, parent, n);
}

void vv_dev_head(Vivid *ui, VividId parent, const VvPanel *p, const VvColumn *columns, unsigned count) {
    const VividId row = VV_NODE(ui, parent, .role = VV_TABLE_ROW, .flow = VV_ROW, .align = VV_CENTER,
        .height = 22, .rigid = true, .fill = p->ink.chrome, .outline = p->ink.line,
        .borders = {0, 0, 1, 0}, .pad = {0, 4, 0, 4});
    for (unsigned i = 0; i < count; ++i)
        vv_dev_cell(ui, row, p, columns[i].label, columns[i].width, p->ink.dim, columns[i].end);
}

void vv_dev_section(Vivid *ui, VividId parent, const VvPanel *p, const char *title) {
    const VividId row = VV_NODE(ui, parent, .role = VV_HEADING, .flow = VV_ROW, .align = VV_CENTER,
        .height = 23, .rigid = true, .fill = p->ink.chrome, .outline = p->ink.line,
        .borders = {0, 0, 1, 0}, .pad = {0, 8, 0, 8});
    VividNode n = vv_dev_words(p, title, p->ink.dim);
    n.weight = 600;
    vivid_node(ui, row, n);
}

void vv_dev_pair(Vivid *ui, VividId parent, const VvPanel *p, const char *name, const char *value) {
    const VividId row = VV_NODE(ui, parent, .flow = VV_ROW, .gap = 8, .pad = {3, 8, 3, 8}, .rigid = true);
    VividNode key = vv_dev_words(p, name, p->ink.dim),
        text = vv_dev_code(p, value && *value ? value : "\xe2\x80\x94", p->ink.text);
    key.width = 104;
    key.rigid = key.wrap = true;
    text.width = VV_FLEX(1);
    text.wrap = true;
    vivid_node(ui, row, key);
    vivid_node(ui, row, text);
}

void vv_dev_empty(Vivid *ui, VividId parent, const VvPanel *p, const char *text) {
    const VividId box = VV_NODE(ui, parent, .width = VV_FILL, .height = VV_FLEX(1), .align = VV_CENTER,
        .justify = VV_CENTER, .padding = 16);
    VividNode n = vv_dev_words(p, text, p->ink.dim);
    n.font_size = 13;
    n.wrap = true;
    n.text_align = VV_TEXT_CENTER;
    vivid_node(ui, box, n);
}

VividId vv_dev_scroll(Vivid *ui, VividId parent, const VvPanel *p, const char *part, const char *label) {
    return vivid_scrollarea(ui, parent, (VividScrollArea){.id = vv_dev_key(p, part, 0), .label = label,
        .focusable = true, .width = VV_FILL, .height = VV_FLEX(1)});
}

VividId vv_dev_across(Vivid *ui, VividId parent, const VvPanel *p, const char *part) {
    return VV_NODE(ui, parent, .role = VV_SCROLL, .id = vv_dev_key(p, part, 0), .keep_scroll = true,
        .scroll_across = true, .flow = VV_ROW, .width = VV_FLEX(3), .height = VV_FILL, .align = VV_CENTER);
}

typedef struct { uint64_t serial; char *file; int line; } Link;

static bool follow(Vivid *ui, const VividEvent *e, void *context) {
    const Link *l = context;
    VvPanel *p = e->kind == VV_PRESS ? vv_dev_panel_find(ui, l->serial) : NULL;
    if (p) vv_dev_panel_source(p, (VividDevSource){l->file, l->line});
    return p != NULL;
}

VividId vv_dev_link(Vivid *ui, VividId parent, const VvPanel *p, VividKey key,
                    VividDevSource source, VividColor ink) {
    if (!source.file || !*source.file) return VV_NONE;
    const Link link = {p->serial, vivid_copy(ui, source.file, strlen(source.file) + 1), source.line};
    if (!link.file) return VV_NONE;
    VividNode n = vv_dev_words(p, vv_dev_place(ui, source, false), ink);
    n.role = VV_LINK;
    n.id = key;
    n.label = vivid_format(ui, "Show %s", n.text);
    n.tooltip = vv_dev_place(ui, source, true);
    n.focusable = true;
    n.ring = p->ink.accent;
    n.cursor = VV_CURSOR_POINTER;
    n.underline = vivid_key_hovered(ui, key);
    n.ellipsis = true;
    n.handler = follow;
    n.context = vivid_copy(ui, &link, sizeof(link));
    return vivid_node(ui, parent, n);
}
