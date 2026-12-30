#include "../kit.h"

typedef struct { VvWire wire; const char *url; } Link;

static bool follow(Vivid *ui, const VividEvent *e, void *context) {
    const Link *l = context;
    if (e->kind != VV_PRESS) return false;
    const VividEvent press = {.kind = VV_PRESS, .text = l->url};
    VvWire update = l->wire;
    VividEvent seen = press;
    seen.ui = ui;
    seen.key = update.key;
    seen.action = update.action;
    seen.index = update.index;
    vv_cause(ui, &seen);
    if (update.on && update.on(ui, &seen, update.context)) return true;
    update.on = NULL;
    vv_send(ui, &update, press);
    if (l->url) vivid_open_url(ui, l->url);
    return true;
}

VividId vivid_anchor(Vivid *ui, VividId parent, VividAnchorLink p) {
    const VividTheme *t = vivid_theme(ui);
    const VvSurface s = vv_surface(t, p.color, VV_TRANSPARENT);
    const VividKey key = VV_KEYED(ui, parent, p, p.text);
    const float size = vv_letters(t, p.size, VV_MD);
    const bool lit = !p.disabled && vivid_key_hovered(ui, key);
    const VividColor ink = lit ? vivid_mix(s.ink, t->text, 0.25f) : s.ink;
    const Link made = {VV_WIRE(key, p), p.url ? vivid_copy(ui, p.url, strlen(p.url) + 1) : NULL};
    VividNode n = {.role = VV_LINK, .min_height = 24, .label = p.text, .flow = VV_ROW, .align = VV_CENTER,
        .gap = 3, .radius = 2, .cursor = VV_CURSOR_POINTER, .ring = t->primary,
        .fade = p.disabled ? 0.5f : 0};
    VV_CONTROL(n, key, p);
    n.handler = follow;
    n.context = vivid_copy(ui, &made, sizeof(made));
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    VividNode text = vv_line(t, p.text ? p.text : "", size, ink);
    text.line_height = t->line_height;
    text.wrap = true;
    text.underline = !p.plain || lit;
    vivid_node(ui, id, text);
    if (p.external) vv_icon(ui, id, "arrow-up-right", size, ink);
    return id;
}
