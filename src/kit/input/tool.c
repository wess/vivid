#include "input.h"

VividId vv_tool(Vivid *ui, VividId parent, VividKey key, VvTool p, VividHandler handler, void *context) {
    const VividTheme *t = vivid_theme(ui);
    const bool over = !p.disabled && vivid_key_hovered(ui, key);
    const VividId id = VV_NODE(ui, parent, .role = VV_BUTTON, .label = p.label, .id = key, .align = VV_CENTER,
        .justify = VV_CENTER, .rigid = true, .width = p.side, .height = p.height > 0 ? p.height : p.side,
        .margin = p.margin, .radius = p.height > 0 ? 0 : p.framed ? 6 : 4,
        .fill = over ? t->hover : p.framed ? t->surface : (VividColor){0}, .border = p.framed ? 1 : 0,
        .outline = t->border, .ring = t->primary, .fade = p.faded ? 0.5f : 0, .handler = handler,
        .context = context, .focusable = true, .tab_index = p.tab ? 0 : VV_KEEP_FOCUS, .disabled = p.disabled,
        .cursor = VV_CURSOR_ARROW, .tooltip = p.plain ? NULL : p.label, .index = p.index);
    vv_icon(ui, id, p.icon, p.glyph, over ? t->text : t->dimmed);
    return id;
}
