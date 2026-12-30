#include "input.h"

VividId vv_chip(Vivid *ui, VividId parent, VividKey key, VvChip p, VividHandler handler,
                void *context, int64_t index) {
    const VividTheme *t = vivid_theme(ui);
    const float height = fmaxf(18, p.field - 14), text = fmaxf(10, height * 0.5f + 1);
    const VividId id = VV_NODE(ui, parent, .role = VV_LIST_ITEM, .label = p.label, .id = key, .flow = VV_ROW,
        .align = VV_CENTER, .gap = 2, .height = height, .radius = height / 2, .pad = {0, p.fixed ? 10 : 4, 0,
        10}, .fill = p.current ? vv_soft(t, VV_ACCENT) : t->hover, .border = 1,
        .outline = p.current ? t->primary : t->hover, .cursor = VV_CURSOR_ARROW);
    VividNode label = vv_line(t, p.label, text, t->text);
    label.ellipsis = true;
    vivid_node(ui, id, label);
    if (p.fixed) return id;
    const VividKey remove = vivid_subkey(key, "remove");
    const bool over = vivid_key_hovered(ui, remove);
    const VividId button = VV_NODE(ui, id, .role = VV_BUTTON, .label = vivid_format(ui, "Remove %s", p.label),
        .id = remove, .align = VV_CENTER, .justify = VV_CENTER, .width = height - 6, .height = height - 6,
        .rigid = true, .radius = height / 2, .fill = over ? t->border : (VividColor){0}, .handler = handler,
        .context = context, .index = index, .focusable = true, .tab_index = VV_KEEP_FOCUS);
    vv_icon(ui, button, "x", text, over ? t->text : t->dimmed);
    return id;
}

bool vv_chip_key(const VividEditor *editor, const VividEvent *e, int64_t count, int64_t *at, int64_t *drop) {
    *drop = -1;
    if (*at >= count) *at = -1;
    if (e->kind == VV_TEXT_INPUT) *at = -1;
    if (e->kind != VV_KEY_DOWN || !count || (e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER)))
        return false;
    const VividRange r = vivid_editor_selection(editor);
    const bool start = r.anchor == 0 && r.head == 0;
    switch (e->keyboard) {
        case VV_LEFT:
            if (*at < 0 && !start) return false;
            *at = *at < 0 ? count - 1 : *at > 0 ? *at - 1 : 0;
            return true;
        case VV_RIGHT:
            if (*at < 0) return false;
            *at = *at + 1 < count ? *at + 1 : -1;
            return true;
        case VV_BACKSPACE: case VV_DELETE:
            if (*at >= 0) {
                *drop = *at;
                *at = *at + 1 < count ? *at : count - 2;
                return true;
            }
            if (e->keyboard == VV_DELETE || vivid_editor_length(editor)) return false;
            *drop = count - 1;
            return true;
        default: *at = -1; return false;
    }
}
