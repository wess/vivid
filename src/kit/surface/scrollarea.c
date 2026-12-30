#include "surface.h"

VividKey vivid_scrollarea_view(VividKey key) { return vivid_subkey(key, "view"); }

typedef struct { VividKey view; bool across; } Keys;

static bool keys(Vivid *ui, const VividEvent *e, void *context) {
    const Keys *k = context;
    if (e->kind != VV_KEY_DOWN || !vivid_key_focused(ui, e->key) ||
            (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER))) return false;
    const VividPoint limit = vivid_scroll_limit(ui, k->view), from = vivid_scroll_offset(ui, k->view);
    VividRect r = {0};
    vivid_rect(ui, k->view, &r);
    VividPoint to = from;
    float *main = k->across ? &to.x : &to.y;
    const float page = (k->across ? r.w : r.h) * 0.9f, end = k->across ? limit.x : limit.y;
    switch (e->keyboard) {
        case VV_LEFT: to.x -= 40; break;
        case VV_RIGHT: to.x += 40; break;
        case VV_UP: to.y -= 40; break;
        case VV_DOWN: to.y += 40; break;
        case VV_PAGE_UP: *main -= page; break;
        case VV_PAGE_DOWN: *main += page; break;
        case VV_SPACE: *main += e->modifiers & VV_SHIFT ? -page : page; break;
        case VV_HOME: *main = 0; break;
        case VV_END: *main = end; break;
        default: return false;
    }
    to = (VividPoint){vv_clamp(to.x, 0, limit.x), vv_clamp(to.y, 0, limit.y)};
    if (fabsf(to.x - from.x) < 0.01f && fabsf(to.y - from.y) < 0.01f) return false;
    vivid_scroll_set(ui, k->view, to);
    return true;
}

VividId vivid_scrollarea(Vivid *ui, VividId parent, VividScrollArea p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "scroll"),
        view = vivid_scrollarea_view(key);
    const bool row = p.horizontal && !p.both;
    const Keys made = {view, row};
    VividNode box = {.id = key, .label = p.label, .align = VV_STRETCH, .ring = t->primary};
    if (p.focusable) {
        box.focusable = true;
        box.handler = keys;
        box.context = vivid_copy(ui, &made, sizeof(made));
    }
    VV_PLACE(box, p);
    const VividId outer = vivid_node(ui, parent, box);
    VividNode n = {.role = VV_SCROLL, .id = view, .keep_scroll = true, .scroll_both = p.both,
        .height = VV_FILL, .flow = row ? VV_ROW : VV_COLUMN,
        .align = vv_aligned(p.align, row ? VV_START : VV_STRETCH),
        .padding = p.padding ? vv_space(t, p.padding, VV_MD) : 0,
        .gap = p.gap ? vv_space(t, p.gap, VV_MD) : 0};
    const VividId inner = vivid_node(ui, outer, n);
    if (p.bars == VV_BARS_HIDDEN) return inner;
    const VividPoint limit = vivid_scroll_limit(ui, view);
    if (!row)
        vivid_scrollbar(ui, outer, (VividScrollbar){.target = view, .bars = p.bars, .inset = p.both &&
            limit.x > 0.5f ? 9 : 0});
    if (row || p.both)
        vivid_scrollbar(ui, outer, (VividScrollbar){.target = view, .bars = p.bars, .horizontal = true,
            .inset = p.both && limit.y > 0.5f ? 9 : 0});
    return inner;
}
