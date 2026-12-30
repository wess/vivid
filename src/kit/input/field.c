#include "../kit.h"

static void words(Vivid *ui, VividId parent, const VividTheme *t, const char *text,
                  float size, VividColor ink) {
    VividNode n = vv_line(t, text, size, ink);
    n.wrap = true;
    vivid_node(ui, parent, n);
}

VividId vv_field(Vivid *ui, VividId parent, VividNode box, VvField f) {
    const VividTheme *t = vivid_theme(ui);
    const char *below = f.error ? f.error : f.note;
    box.flow = VV_COLUMN;
    box.align = VV_STRETCH;
    box.gap = 4;
    box.reverse = true;
    const VividId outer = vivid_node(ui, parent, box);
    if (below) words(ui, outer, t, below, t->text_size[0], f.error ? vv_ink(t, VV_DANGER) : t->dimmed);
    const VividId inner = VV_NODE(ui, outer, .gap = 4, .align = VV_STRETCH,
                                  .height = box.height ? VV_FLEX(1) : 0);
    if (!f.label) return inner;
    if (!f.required) {
        words(ui, inner, t, f.label, t->text_size[1], t->text);
        return inner;
    }
    const VividId line = VV_NODE(ui, inner, .flow = VV_ROW, .gap = 4);
    words(ui, line, t, f.label, t->text_size[1], t->text);
    words(ui, line, t, "*", t->text_size[1], vv_ink(t, VV_DANGER));
    return inner;
}

VividId vivid_field(Vivid *ui, VividId parent, VividField p) {
    VividNode box = {0};
    if (p.key || p.id || p.tooltip) box.id = VV_KEYED(ui, parent, p, p.label);
    VV_PLACE(box, p);
    return vv_field(ui, parent, box, VV_FIELD_OF(p));
}

VividNode vv_frame(const VividTheme *t, bool focused, bool error, VividScale size, VividScale radius) {
    return (VividNode){
        .flow = VV_ROW, .align = VV_CENTER, .height = vv_metrics(size).height, .radius = vv_corner(t, radius),
        .border = 1, .outline = error ? t->palette[VV_HUE_RED][6] : focused ? t->primary : t->border,
        .fill = t->surface, .clip = true,
    };
}
