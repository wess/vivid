#include "surface.h"

typedef struct { VvWire wire; bool open; } Toggle;

static bool toggle(Vivid *ui, const VividEvent *e, void *context) {
    const Toggle *t = context;
    if (e->kind != VV_PRESS) return false;
    vv_send(ui, &t->wire, (VividEvent){.kind = VV_CHANGE, .value = !t->open});
    return true;
}

VividId vivid_spoiler(Vivid *ui, VividId parent, VividSpoiler p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, "spoiler");
    bool more = false;
    VividNode n = {.id = key, .gap = t->spacing[0], .align = VV_STRETCH};
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, parent, n);
    const VividId inner = vv_opening(ui, box, key, (VvOpening){.low = p.limit > 0 ? p.limit : 100,
        .open = p.expanded, .more = &more}, (VividNode){.gap = t->spacing[0], .align = VV_STRETCH});
    if (!more) return inner;
    const Toggle made = {VV_WIRE(key, p), p.expanded};
    vivid_anchor(ui, box, (VividAnchorLink){.text = p.expanded ? p.hide ? p.hide : "Hide" : p.show ? p.show :
        "Show more", .id = vivid_subkey(key, "toggle"), .size = p.size ? p.size : VV_SM, .color = p.color,
        .self = VV_SELF_START, .plain = true, .disabled = p.disabled, .on = toggle,
        .context = vivid_copy(ui, &made, sizeof(made))});
    return inner;
}
