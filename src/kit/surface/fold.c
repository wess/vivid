#include "surface.h"

void vv_raise(const VividTheme *t, VividNode *n, VividScale step) {
    static const float blur[] = {3, 6, 12, 20, 32};
    if (step < VV_XS || step > VV_XL) return;
    n->shadow = blur[vv_step(step, VV_SM)];
    n->shadow_y = n->shadow / 4;
    n->shade = VV_RGBA(0x000000, t->dark ? 0.4f : 0.12f);
}

typedef struct { VividKey content; float low; bool more; } Watch;

static void watch(Vivid *ui, VividRect bounds, void *context) {
    const Watch *w = context;
    const VividId id = vv_lookup(ui, w->content);
    (void)bounds;
    if (id && (ui->nodes[id].rect.h > w->low + 0.5f) != w->more) vivid_animate(ui);
}

VividId vv_opening(Vivid *ui, VividId parent, VividKey key, VvOpening f, VividNode inner) {
    const VividKey content = vivid_subkey(key, "content");
    const float shown = vivid_tween(ui, vivid_subkey(key, "open"), f.open, 0.18f, VV_EASE_OUT);
    VividRect last = {0};
    vivid_rect(ui, content, &last);
    const Watch made = {content, f.low, last.h > f.low + 0.5f};
    VividNode clip = {.id = vivid_subkey(key, "fold"), .clip = true, .align = VV_STRETCH, .rigid = true,
                      .paint = watch, .paint_context = vivid_copy(ui, &made, sizeof(made))};
    const float low = fminf(f.low, last.h);
    if (shown < 1) clip.height = fmaxf(0.01f, low + (last.h - low) * vv_clamp(shown, 0, 1));
    if (shown <= 0 && f.low > 0) { clip.height = 0; clip.max_height = f.low; }
    if (f.shown) *f.shown = vv_clamp(shown, 0, 1);
    if (f.more) *f.more = made.more;
    inner.id = content;
    inner.rigid = true;
    return vivid_node(ui, vivid_node(ui, parent, clip), inner);
}

VividId vv_slot(const Vivid *ui, VividId from, const char *name) {
    enum { NEAR = 32 };
    if (from == VV_NONE) return 0;
    for (; from && from <= ui->count; from = ui->nodes[from].parent) {
        const VividKey key = ui->nodes[from].key;
        if (!key) continue;
        const VividKey wanted = vivid_subkey(key, name);
        for (VividId id = from + 1; id <= ui->count && id <= from + NEAR; ++id)
            if (ui->nodes[id].key == wanted) return id;
    }
    return 0;
}

VividId vv_disc(Vivid *ui, VividId parent, VividKey key, const char *icon, const char *label, float side) {
    const VividTheme *t = vivid_theme(ui);
    const VividId id = VV_NODE(ui, parent, .role = VV_BUTTON, .id = key, .label = label, .width = side,
        .height = side, .rigid = true, .radius = side / 2, .border = 1, .outline = t->border,
        .focusable = true, .tab_index = VV_KEEP_FOCUS, .fill = vivid_key_hovered(ui, key) ? t->hover :
        t->surface, .align = VV_CENTER, .justify = VV_CENTER);
    vv_icon(ui, id, icon, roundf(side * 0.57f), t->text);
    return id;
}
