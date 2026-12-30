#include "../devtools.h"

static void number(Vivid *ui, VividId parent, const VvPanel *p, float value, VividColor ink, bool side) {
    VividNode n = vv_dev_code(p, value != 0 ? vv_dev_number(ui, value, 1) : "\xe2\x80\x93", ink);
    n.font_size = 10;
    n.text_align = VV_TEXT_CENTER;
    if (side) { n.width = 26; n.rigid = true; }
    vivid_node(ui, parent, n);
}

static VividId level(Vivid *ui, VividId parent, const VvPanel *p, const char *name, VividEdges e,
                     VividColor fill, bool dashed) {
    const VividColor ink = vv_readable(fill);
    const VividId box = VV_NODE(ui, parent, .fill = fill, .radius = 2, .pad = {2, 2, 2, 2},
        .align = VV_STRETCH, .width = VV_FLEX(1), .border = 1,
        .outline = vivid_alpha(ink, 0.35f), .dashed = dashed);
    const VividId top = VV_NODE(ui, box, .flow = VV_ROW, .align = VV_CENTER);
    VividNode title = vv_dev_words(p, name, ink);
    title.font_size = 10;
    title.width = 44;
    title.rigid = true;
    title.pad.left = 3;
    vivid_node(ui, top, title);
    number(ui, VV_NODE(ui, top, .width = VV_FLEX(1), .align = VV_CENTER), p, e.top, ink, false);
    VV_NODE(ui, top, .width = 44, .rigid = true);
    const VividId middle = VV_NODE(ui, box, .flow = VV_ROW, .align = VV_CENTER);
    number(ui, middle, p, e.left, ink, true);
    const VividId inside = VV_NODE(ui, middle, .width = VV_FLEX(1), .flow = VV_ROW, .align = VV_CENTER);
    number(ui, middle, p, e.right, ink, true);
    number(ui, box, p, e.bottom, ink, false);
    return inside;
}

void vv_dev_box(Vivid *ui, VividId parent, const VvPanel *p, const VvElement *e) {
    const VividId box = VV_NODE(ui, parent, .role = VV_IMAGE, .label = "Margin, border, padding and content",
        .padding = 10, .flow = VV_ROW, .rigid = true);
    const float w = vv_max(e->rect.w - e->border.left - e->border.right - e->padding.left - e->padding.right,
        0);
    const float h = vv_max(e->rect.h - e->border.top - e->border.bottom - e->padding.top - e->padding.bottom,
        0);
    const VividId margin = level(ui, box, p, "margin", e->margin, p->ink.margin, true);
    const VividId border = level(ui, margin, p, "border", e->border, p->ink.border, false);
    const VividId padding = level(ui, border, p, "padding", e->padding, p->ink.padding, true);
    const VividId content = VV_NODE(ui, padding, .width = VV_FLEX(1), .fill = p->ink.inner, .radius = 2,
        .pad = {4, 2, 4, 2}, .align = VV_STRETCH);
    VividNode n = vv_dev_code(p, vivid_format(ui, "%s \xc3\x97 %s", vv_dev_number(ui, w, 1),
        vv_dev_number(ui, h, 1)), vv_readable(p->ink.inner));
    n.font_size = 10;
    n.text_align = VV_TEXT_CENTER;
    vivid_node(ui, content, n);
}
