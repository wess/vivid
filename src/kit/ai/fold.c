#include "ai.h"

typedef struct { VvWire wire; bool open; } Fold;

static bool fold(Vivid *ui, const VividEvent *e, void *context) {
    const Fold *f = context;
    if (e->kind != VV_PRESS) return false;
    vv_send(ui, &f->wire, (VividEvent){.kind = VV_CHANGE, .value = !f->open});
    return true;
}

VividId vv_folder(Vivid *ui, VividId parent, const VvWire *w, VvFolder f) {
    const VividTheme *t = vivid_theme(ui);
    VividNode n = {.flow = VV_ROW, .align = VV_CENTER, .gap = 6, .min_height = 24,
        .radius = vv_corner(t, VV_XS), .self = f.hug ? VV_SELF_START : VV_SELF_AUTO,
        .pad = {0, f.hug ? 6 : 0, 0, 0}, .id = w->key};
    if (f.live && (w->action || w->on)) {
        const Fold made = {*w, f.open};
        n.role = VV_BUTTON;
        n.label = f.label;
        n.checked = f.open;
        n.disabled = w->disabled;
        n.focusable = true;
        n.ring = t->primary;
        n.handler = fold;
        n.context = vivid_copy(ui, &made, sizeof(made));
        if (!n.context) return VV_NONE;
    }
    return vivid_node(ui, parent, n);
}
