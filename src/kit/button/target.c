#include "target.h"

VividId vv_inset(Vivid *ui, VividId button, float width, float height) {
    if (button == VV_NONE) return button;
    VividNode *b = &ui->nodes[button].desc;
    const VividNode look = {
        .flow = b->flow, .align = b->align, .justify = b->justify, .gap = b->gap, .pad = b->pad,
        .width = width, .height = height, .rigid = true, .radius = b->radius, .fill = b->fill,
        .outline = b->outline, .border = b->border,
    };
    b->flow = VV_COLUMN;
    b->align = b->justify = VV_CENTER;
    b->pad = (VividEdges){0};
    b->fill = b->outline = (VividColor){0};
    b->border = 0;
    return vivid_node(ui, button, look);
}
