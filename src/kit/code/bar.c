#include "code.h"

enum { CASED = 1, BACK, NEXT, CLOSE, REPLACE, REPLACE_ALL };

static bool press(Vivid *ui, const VividEvent *event, void *context) {
    VvCode *c = context;
    if (event->kind != VV_PRESS) return false;
    const uint64_t revision = c->editor->revision;
    switch (event->index) {
        case CASED: c->find.cased = !c->find.cased; vv_find_first(c); break;
        case BACK: vv_find_step(c, true); break;
        case NEXT: vv_find_step(c, false); break;
        case REPLACE: vv_find_replace(c, false); break;
        case REPLACE_ALL: vv_find_replace(c, true); break;
        default: vv_find_close(ui, c); return true;
    }
    vv_code_touch(ui, c, revision, true);
    return true;
}

static bool keys(Vivid *ui, VvCode *c, const VividEvent *event, bool with) {
    const unsigned m = event->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER);
    const uint64_t revision = c->editor->revision;
    switch ((int)event->keyboard) {
        case VV_ESCAPE: vv_find_close(ui, c); return true;
        case VV_ENTER:
            if (with) vv_find_replace(c, m == VV_COMMAND);
            else vv_find_step(c, m & VV_SHIFT);
            break;
        case VV_F3: vv_find_step(c, m & VV_SHIFT); break;
        case 'g':
            if ((m & ~(unsigned)VV_SHIFT) != VV_COMMAND) return false;
            vv_find_step(c, m & VV_SHIFT);
            break;
        case 'f':
            if ((m & ~(unsigned)VV_ALT) != VV_COMMAND) return false;
            c->find.replacing |= (m & VV_ALT) && !c->readonly;
            vivid_editor_select(c->find.query, 0, vivid_editor_length(c->find.query));
            ui->dirty = true;
            return true;
        default: return false;
    }
    vv_code_touch(ui, c, revision, true);
    return true;
}

static bool query(Vivid *ui, const VividEvent *event, void *context) {
    VvCode *c = context;
    if (event->kind == VV_KEY_DOWN) return keys(ui, c, event, false);
    if (event->kind != VV_CHANGE) return false;
    vv_find_first(c);
    vv_code_touch(ui, c, c->editor->revision, true);
    return true;
}

static bool with(Vivid *ui, const VividEvent *event, void *context) {
    if (event->kind == VV_KEY_DOWN) return keys(ui, context, event, true);
    return event->kind == VV_CHANGE;
}

static VividId field(Vivid *ui, VividId row, VvCode *c, const char *name, VividEditor *editor,
                     const char *label, VividHandler first, bool error) {
    const VividKey key = vivid_subkey(c->key, name);
    VividNode n = vv_box_frame(ui, key, error, false, VV_XS, VV_SCALE_AUTO);
    n.flow = VV_ROW;
    n.align = VV_CENTER;
    n.height = 28;
    n.grow = 1;
    n.min_width = 80;
    n.max_width = 320;
    n.fill = vivid_theme(ui)->body;
    const VividId frame = vivid_node(ui, row, n);
    const VvWire wire = {.key = key};
    vv_box(ui, frame, &wire, (VvBox){.entry = {.label = label, .placeholder = label, .editor = editor,
        .text = 12, .pad = 8, .mono = true, .autofocus = editor == c->find.query},
        .first = first, .context = c});
    return frame;
}

static void tool(Vivid *ui, VividId row, VvCode *c, const char *icon, const char *label,
                 int64_t index, bool off) {
    vv_tool(ui, row, vivid_indexkey(vivid_subkey(c->key, "tool"), (uint64_t)index), (VvTool){.icon = icon,
        .label = label, .side = 26, .glyph = 15, .disabled = off, .index = index, .tab = true}, press, c);
}

void vv_find_bar(Vivid *ui, VividId parent, VvCode *c) {
    VvFind *f = &c->find;
    if (!f->open || !f->query || !f->with) return;
    if (vv_find_run(c)) vivid_animate(ui);
    const VividTheme *t = vivid_theme(ui);
    const bool asked = vivid_editor_length(f->query) > 0, searching = f->scanned < c->editor->bytes,
        none = asked && !f->count && !searching;
    const unsigned at = vv_find_current(c);
    const char *more = f->count >= VV_MATCHES || searching ? "+" : "";
    const char *status = !asked ? "" : none ? "No results" : at ? vivid_format(ui, "%u of %u%s", at, f->count,
        more) : vivid_format(ui, "%u%s result%s", f->count, more, f->count == 1 && !*more ? "" : "s");
    const VividId bar = VV_NODE(ui, parent, .label = "Find", .gap = 6, .pad = {6, 8, 6, 8}, .rigid = true,
        .align = VV_STRETCH, .borders = {0, 0, 1, 0}, .outline = t->border);
    const VividId row = VV_NODE(ui, bar, .flow = VV_ROW, .align = VV_CENTER, .gap = 4);
    const VividId frame = field(ui, row, c, "query", f->query, "Find", query, none);
    const VividKey cased = vivid_indexkey(vivid_subkey(c->key, "tool"), CASED);
    VV_NODE(ui, frame, .id = cased, .role = VV_TOGGLE, .label = "Match case", .tooltip = "Match case",
        .checked = f->cased, .text = "Aa", .font = vv_face(t), .font_size = 11, .weight = 600,
        .align = VV_CENTER, .pad = {2, 5, 2, 5}, .margin = {0, 4, 0, 0}, .radius = 4, .rigid = true,
        .ink = f->cased ? t->primary : t->dimmed, .fill = f->cased ? vv_soft(t, t->primary) :
        vivid_key_hovered(ui, cased) ? t->hover : (VividColor){0}, .focusable = true, .ring = t->primary,
        .handler = press, .context = c, .index = CASED);
    VividNode count = vv_line(t, status, 12, none ? t->danger : t->dimmed);
    count.min_width = 74;
    count.margin.left = 6;
    count.rigid = true;
    vivid_node(ui, row, count);
    tool(ui, row, c, "chevron-up", "Previous match", BACK, !f->count);
    tool(ui, row, c, "chevron-down", "Next match", NEXT, !f->count);
    VV_NODE(ui, row, .grow = 1);
    tool(ui, row, c, "x", "Close", CLOSE, false);
    if (!f->replacing || c->readonly) return;
    const VividId second = VV_NODE(ui, bar, .flow = VV_ROW, .align = VV_CENTER, .gap = 4);
    field(ui, second, c, "with", f->with, "Replace with", with, false);
    tool(ui, second, c, "replace", "Replace", REPLACE, !f->count);
    tool(ui, second, c, "replace-all", "Replace all", REPLACE_ALL, !f->count);
}
