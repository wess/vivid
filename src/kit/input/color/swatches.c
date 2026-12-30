#include "color.h"

static VividKey grid(const VvColorBox *b) { return vivid_subkey(b->wire.key, "swatches"); }

static bool choose(Vivid *ui, VvColorBox *b, int64_t at) {
    if (at < 0 || (size_t)at >= b->count) return true;
    vv_color_pick(ui, b, b->swatches[at]);
    vv_color_open(ui, b, false);
    return true;
}

static bool press(Vivid *ui, const VividEvent *e, void *context) {
    return e->kind == VV_PRESS && choose(ui, context, e->index);
}

static bool walk(Vivid *ui, const VividEvent *e, void *context) {
    VvColorBox *b = context;
    VvPalette *s = vv_color_state(ui, b->wire.key);
    if (!s || e->kind != VV_KEY_DOWN || (e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER)))
        return false;
    const int64_t last = (int64_t)b->count - 1, row = b->columns;
    int64_t to = s->at < 0 ? 0 : s->at;
    switch (e->keyboard) {
        case VV_LEFT: to -= to > 0; break;
        case VV_RIGHT: to += to < last; break;
        case VV_UP: to -= to >= row ? row : 0; break;
        case VV_DOWN: to += to + row <= last ? row : 0; break;
        case VV_HOME: to = 0; break;
        case VV_END: to = last; break;
        case VV_ENTER: case VV_SPACE: return choose(ui, b, to);
        default: return false;
    }
    s->at = to;
    vivid_reveal(ui, vivid_indexkey(grid(b), (uint64_t)to));
    return ui->dirty = true;
}

void vv_color_swatches(Vivid *ui, VividId parent, VvColorBox *b) {
    const VividTheme *t = vivid_theme(ui);
    const VvPalette *s = vv_color_state(ui, b->wire.key);
    if (!s || !b->count) return;
    const bool small = b->columns > 10, ringed = vivid_key_focused(ui, grid(b)) && vivid_focus_visible(ui);
    const float side = small ? 14 : 24, gap = small ? 2 : 6;
    const VividId id = VV_NODE(ui, parent, .role = VV_LIST, .label = "Swatches", .id = grid(b),
        .flow = VV_ROW, .wrap = true, .gap = gap, .rigid = true, .focusable = true, .no_ring = true,
        .handler = walk, .context = b);
    for (size_t i = 0; i < b->count; ++i) {
        const VividColor c = b->swatches[i];
        const bool current = vv_color_same(c, b->value), at = ringed && (int64_t)i == s->at;
        char hex[10];
        vv_hex(hex, c, c.a < 1);
        VV_NODE(ui, id, .role = VV_BUTTON, .label = hex, .id = vivid_indexkey(grid(b), i), .width = side,
            .height = side, .rigid = true, .radius = small ? 3 : 5, .fill = c, .border = current ||
            at ? 2 : 1, .outline = at ? t->primary : current ? vv_readable(c) : vivid_alpha(t->text, 0.14f),
            .focusable = true, .tab_index = VV_KEEP_FOCUS, .checked = current, .handler = press, .context = b,
            .index = (int64_t)i, .cursor = VV_CURSOR_POINTER);
    }
}
