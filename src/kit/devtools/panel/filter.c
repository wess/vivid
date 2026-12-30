#include "../devtools.h"

typedef struct { uint64_t serial; VividDevTab tab; } Filter;

static bool typed(Vivid *ui, const VividEvent *e, void *context) {
    const Filter f = *(const Filter *)context;
    VvPanel *p = vv_dev_panel_find(ui, f.serial);
    const bool clear = e->kind == VV_KEY_DOWN && e->keyboard == VV_ESCAPE;
    if (!p || (!clear && (e->kind != VV_CHANGE || !e->text))) return false;
    char *text = p->filters[f.tab];
    if (clear && !*text) return false;
    snprintf(text, sizeof(p->filters[f.tab]), "%s", clear ? "" : e->text);
    return true;
}

static void clear(Vivid *ui, VvPanel *p, uint64_t tab) {
    (void)ui;
    *p->filters[tab] = 0;
}

void vv_dev_filter(Vivid *ui, VividId parent, VvPanel *p, VividDevTab tab, const char *label) {
    const Filter f = {p->serial, tab};
    const VividKey key = vv_dev_key(p, "filter", (uint64_t)tab + 1);
    const VvWire wire = {.key = key, .on = typed, .context = vivid_copy(ui, &f, sizeof(f))};
    const bool focused = vivid_key_focused(ui, key);
    const VividId frame = VV_NODE(ui, parent, .flow = VV_ROW, .align = VV_CENTER, .width = VV_FLEX(1),
        .min_width = 80, .max_width = 260, .height = 22, .radius = 4, .border = 1,
        .outline = focused ? p->ink.accent : p->ink.line, .fill = p->ink.content,
        .pad = {0, 0, 0, 6}, .clip = true);
    if (frame == VV_NONE || !wire.context) return;
    vv_icon(ui, frame, "search", 11, p->ink.dim);
    vv_entry(ui, frame, &wire, (VvEntry){.label = label, .value = p->filters[tab], .placeholder = label,
        .text = vv_dev_small, .pad = 5, .options = {.limit = sizeof(p->filters[tab]) - 1}});
    if (!*p->filters[tab]) return;
    VividNode n = vv_dev_control(ui, p, vv_dev_key(p, "clear", (uint64_t)tab + 1), clear, (uint64_t)tab);
    n.label = n.tooltip = "Clear filter";
    n.width = 24;
    n.height = VV_FILL;
    n.justify = VV_CENTER;
    const VividId id = vivid_node(ui, frame, n);
    vv_icon(ui, id, "x", 11, p->ink.dim);
}
