#include "../kit.h"
#include <vivid/kit/overlay.h>

static void park(Vivid *ui, VividKey key, bool visible) {
    VividKey *back = vv_own_state(ui, key, "back", sizeof(*back));
    if (!back) return;
    if (visible && ui->focus && vivid_focus_within(ui, vivid_subkey(key, "content"))) {
        *back = ui->focus;
        ui->focus = 0;
    } else if (!visible && *back) {
        if (!ui->focus) { ui->focus = *back; vivid_animate(ui); }
        *back = 0;
    }
}

/* The nodes are only known after the block has run. */
static void skip(Vivid *ui, VividRect bounds, void *context) {
    const VividId top = *(const VividId *)context;
    (void)bounds;
    for (VividId id = ui->nodes[top].first; id;) {
        ui->nodes[id].desc.tab_index = -1;
        if (ui->nodes[id].first) { id = ui->nodes[id].first; continue; }
        while (id != top && !ui->nodes[id].next) id = ui->nodes[id].parent;
        id = id == top ? 0 : ui->nodes[id].next;
    }
}

static bool hold(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui;
    (void)context;
    return e->kind == VV_PRESS || e->kind == VV_MENU || e->kind == VV_WHEEL;
}

VividId vivid_loadingoverlay(Vivid *ui, VividId parent, VividLoadingOverlay p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, "Loading overlay");
    park(ui, key, p.visible);
    VividNode n = {.id = key, .flow = VV_OVERLAY, .align = VV_STRETCH, .justify = VV_STRETCH};
    VV_PLACE(n, p);
    const VividId outer = vivid_node(ui, parent, n);
    const VividId content = VV_NODE(ui, outer, .id = vivid_subkey(key, "content"), .flow = p.flow,
        .align = p.align, .justify = p.justify, .gap = p.gap);
    if (!p.visible || content == VV_NONE) return content;
    VividId *covered = vivid_copy(ui, &content, sizeof(content));
    const VividId cover = VV_NODE(ui, outer, .role = VV_PROGRESS, .label = p.label ? p.label : "Loading",
        .id = vivid_subkey(key, "cover"), .absolute = true, .width = VV_FILL, .height = VV_FILL,
        .align = VV_CENTER, .justify = VV_CENTER, .hit = VV_HIT_BLOCK, .fill = vivid_alpha(t->body, 0.6f),
        .radius = p.radius ? vv_corner(t, p.radius) : 0, .handler = hold, .paint = covered ? skip : NULL,
        .paint_context = covered);
    vivid_loader(ui, cover, (VividLoader){.kind = p.loader, .size = p.size, .color = p.color});
    return content;
}
