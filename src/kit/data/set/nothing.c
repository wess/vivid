#include "../data.h"

void vv_nothing(Vivid *ui, VividId parent, const char *text) {
    const VividTheme *t = vivid_theme(ui);
    const VividId box = VV_NODE(ui, parent, .align = VV_CENTER, .justify = VV_CENTER,
        .pad = {24, 12, 24, 12});
    VividNode n = vv_line(t, text, t->text_size[1], t->dimmed);
    n.wrap = true;
    n.text_align = VV_TEXT_CENTER;
    vivid_node(ui, box, n);
}
