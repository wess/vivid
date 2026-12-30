#include "dialog.h"

typedef struct { VvShade *shade; VividKey key; VividKey *back; bool leaving; } Scrim;

VvShade *vv_shade(Vivid *ui) {
    VvShade *s = vivid_state(ui, vivid_key("vivid shade"), sizeof(*s), NULL);
    if (s && s->frame != ui->frame) *s = (VvShade){.frame = ui->frame};
    return s;
}

static bool behind(Vivid *ui, const VividEvent *e, void *context) {
    const VvShut *s = context;
    const bool pressed = e->kind == VV_POINTER_DOWN && e->button == VV_PRIMARY &&
        e->target == s->wire.key && !s->sticky;
    if (e->kind != VV_DISMISS && !pressed) return e->kind == VV_PRESS || e->kind == VV_MENU;
    vv_send(ui, &s->wire, (VividEvent){.kind = VV_DISMISS});
    return true;
}

static bool inside(const Vivid *ui, VividId id, VividId top) {
    while (id && id != top) id = ui->nodes[id].parent;
    return id == top;
}

/* The nodes are only known after the block has run. */
static void retire(Vivid *ui, VividId top, VividKey back) {
    const VividId focused = vv_lookup(ui, ui->focus);
    if (focused && inside(ui, focused, top)) vv_focus(ui, vv_lookup(ui, back), ui->focus_visible);
    for (VividId id = top; id;) {
        VividNode *d = &ui->nodes[id].desc;
        d->disabled = true;
        d->trap = false;
        d->hit = VV_HIT_NONE;
        if (ui->nodes[id].first) { id = ui->nodes[id].first; continue; }
        while (id != top && !ui->nodes[id].next) id = ui->nodes[id].parent;
        id = id == top ? 0 : ui->nodes[id].next;
    }
}

static void paint(Vivid *ui, VividRect all, void *context) {
    const Scrim *s = context;
    const VividId top = vv_lookup(ui, s->key);
    if (s->back && s->leaving && top) retire(ui, top, *s->back);
    for (unsigned i = 0; s->back && !s->leaving && i < ui->trap_count; ++i)
        if (ui->traps[i].key == s->key) *s->back = ui->traps[i].back;
    VvShade *shade = s->shade;
    if (shade->tour || (shade->drawn == ui->frame && shade->lowest != s->key)) return;
    shade->drawn = ui->frame;
    shade->lowest = s->key;
    vivid_draw_rect(ui, all, VV_RGBA(0x000000, shade->most), 0);
}

VividNode vv_scrim(Vivid *ui, VividId parent, VvShut *s, float shade) {
    VividNode n = {
        .id = s->wire.key, .layer = vv_above(ui, parent, VV_LAYER_MODAL), .hit = VV_HIT_BLOCK,
        .width = VV_FILL, .height = VV_FILL, .trap = true, .focusable = true, .tab_index = VV_KEEP_FOCUS,
        .no_ring = true, .handler = behind, .context = s,
    };
    const Scrim made = {.shade = vv_shade(ui), .key = s->wire.key};
    if (!made.shade || !(n.paint_context = vivid_copy(ui, &made, sizeof(made)))) return n;
    made.shade->most = fmaxf(made.shade->most, shade);
    n.paint = paint;
    return n;
}

void vv_scrim_leave(Vivid *ui, VividNode *n, bool open) {
    Scrim *s = n->paint_context;
    if (!open) {
        n->trap = n->focusable = false;
        n->hit = VV_HIT_NONE;
        n->handler = NULL;
    }
    if (!s) return;
    s->leaving = !open;
    s->back = vivid_state(ui, vivid_subkey(n->id, "back"), sizeof(*s->back), NULL);
}
