#include "hold.h"

static bool accepts(const char *kinds, const char *kind) {
    const size_t size = strlen(kind);
    while (kinds && *kinds) {
        kinds += strspn(kinds, " ");
        const size_t n = strcspn(kinds, " ");
        if (n && n == size && !memcmp(kinds, kind, n)) return true;
        kinds += n;
    }
    return false;
}

static bool drop(Vivid *ui, const VividEvent *e, void *context) {
    const VvWire *w = context;
    if (e->kind == VV_DROP) {
        vv_send(ui, w, (VividEvent){.kind = VV_DROP, .data = e->data, .text = e->text, .source = e->source,
            .x = e->x, .y = e->y});
        return true;
    }
    VvHold *hold = vv_hold(ui);
    if (!hold || !hold->source || (e->target && e->target != e->key)) return false;
    if (e->kind == VV_PRESS) return true;
    if (e->kind != VV_KEY_DOWN) return false;
    const VvHold held = *hold;
    if (e->keyboard == VV_ESCAPE || e->keyboard == VV_ENTER || e->keyboard == VV_SPACE) {
        *hold = (VvHold){0};
        vivid_focus_key(ui, held.source);
        ui->dirty = true;
        if (e->keyboard != VV_ESCAPE)
            vv_send(ui, w, (VividEvent){.kind = VV_DROP, .data = held.payload, .text = held.kind,
                .source = held.source});
        return true;
    }
    return false;
}

VividId vivid_droptarget(Vivid *ui, VividId parent, VividDropTarget p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : p.accept);
    const VvHold *hold = vv_hold(ui);
    const VvWire wire = VV_WIRE(key, p);
    const bool waits = hold && hold->source && !p.disabled && accepts(p.accept, hold->kind);
    const bool over = !p.disabled &&
        ((ui->drag.live && ui->drag.over == key) || (waits && vivid_key_focused(ui, key)));
    VividNode n = {.id = key, .label = p.label, .align = VV_STRETCH, .accept = p.disabled ? NULL : p.accept,
        .disabled = p.disabled, .handler = drop, .context = vivid_copy(ui, &wire, sizeof(wire)),
        .focusable = waits, .ring = t->primary, .radius = vv_corner(t, p.radius),
        .no_ring = waits && !p.plain};
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    if (id == VV_NONE) return id;
    const VividId inside = VV_NODE(ui, id, .align = VV_STRETCH, .grow = 1);
    if (over && !p.plain)
        VV_NODE(ui, id, .absolute = true, .width_fraction = 1, .height_fraction = 1, .border = 2,
            .outline = t->primary, .radius = n.radius, .fill = vivid_alpha(t->primary, 0.08f),
            .hit = VV_HIT_NONE);
    else if (waits && !p.plain)
        VV_NODE(ui, id, .absolute = true, .width_fraction = 1, .height_fraction = 1, .border = 1,
            .dashed = true, .outline = t->primary, .radius = n.radius, .hit = VV_HIT_NONE);
    return inside;
}
