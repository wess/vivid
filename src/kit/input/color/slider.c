#include "color.h"

typedef enum { FIELD, HUE, ALPHA } Part;
typedef struct { VvColorBox *box; VvHsv shade; Part part; bool ringed; VividColor ring; } Slider;

static VividKey key(const VvColorBox *b, Part part) {
    static const char *const names[] = {"field", "hue", "alpha"};
    return vivid_subkey(b->wire.key, names[part]);
}

void vv_color_checks(Vivid *ui, VividRect r, float side) {
    vivid_draw_rect(ui, r, VV_COLOR(0xffffff), 0);
    for (int row = 0; (float)row * side < r.h; ++row)
        for (int column = row & 1; (float)column * side < r.w; column += 2) {
            const float x = (float)column * side, y = (float)row * side;
            vivid_draw_rect(ui, (VividRect){r.x + x, r.y + y, fminf(side, r.w - x), fminf(side, r.h - y)},
                VV_COLOR(0xced4da), 0);
        }
}

static void fade(Vivid *ui, VividRect r, VividColor from, VividColor to, float angle) {
    vivid_draw_quad(ui, (VividQuad){.rect = r, .fill = from, .gradient = to, .gradient_angle = angle,
        .use_gradient = true});
}

static void thumb(Vivid *ui, const Slider *s, VividPoint at, VividColor color) {
    if (s->ringed) vivid_draw_circle(ui, at, 9.5f, s->ring);
    vivid_draw_circle(ui, at, 7.5f, VV_RGBA(0x000000, 0.35f));
    vivid_draw_circle(ui, at, 7, VV_COLOR(0xffffff));
    vivid_draw_circle(ui, at, 5, vivid_alpha(color, 1));
}

static void paint(Vivid *ui, VividRect r, void *context) {
    const Slider *s = context;
    const VvHsv c = s->shade;
    const VividColor full = vv_hsv_color((VvHsv){c.h, 1, 1, 1}), solid = vivid_alpha(vv_hsv_color(c), 1);
    if (s->part == FIELD) {
        vivid_draw_rect(ui, r, full, 0);
        fade(ui, r, VV_COLOR(0xffffff), VV_RGBA(0xffffff, 0), 90);
        fade(ui, r, VV_RGBA(0x000000, 0), VV_COLOR(0x000000), 0);
        thumb(ui, s, (VividPoint){r.x + c.s * r.w, r.y + (1 - c.v) * r.h}, solid);
        return;
    }
    const VividRect bar = {r.x, r.y + (r.h - 10) / 2, r.w, 10};
    if (s->part == HUE) for (int i = 0; i < 6; ++i)
        fade(ui, (VividRect){bar.x + bar.w * (float)i / 6, bar.y, bar.w / 6, bar.h},
            vv_hsv_color((VvHsv){(float)i / 6, 1, 1, 1}),
            vv_hsv_color((VvHsv){(float)((i + 1) % 6) / 6, 1, 1, 1}), 90);
    else {
        vv_color_checks(ui, bar, 5);
        fade(ui, bar, vivid_alpha(solid, 0), solid, 90);
    }
    thumb(ui, s, (VividPoint){r.x + (s->part == HUE ? c.h : c.a) * r.w, r.y + r.h / 2},
        s->part == HUE ? full : solid);
}

static bool set(Vivid *ui, const Slider *s, VvHsv to) {
    VvPalette *kept = vv_color_state(ui, s->box->wire.key);
    if (!kept) return false;
    kept->shade = (VvHsv){vv_clamp(to.h, 0, 0.9999f), vv_clamp(to.s, 0, 1),
        vv_clamp(to.v, 0, 1), vv_clamp(to.a, 0, 1)};
    vv_color_pick(ui, s->box, vv_hsv_color(kept->shade));
    return ui->dirty = true;
}

static bool slide(Vivid *ui, const VividEvent *e, void *context) {
    const Slider *s = context;
    const VvPalette *kept = vv_color_state(ui, s->box->wire.key);
    VividRect r;
    if (!kept) return false;
    VvHsv to = kept->shade;
    float x = 0, y = 0;
    if ((e->kind == VV_POINTER_DOWN && e->button == VV_PRIMARY) || e->kind == VV_DRAG) {
        if (!vivid_rect(ui, key(s->box, s->part), &r) || !(r.w > 0) || !(r.h > 0)) return false;
        x = (e->x - r.x) / r.w;
        y = 1 - (e->y - r.y) / r.h;
        if (s->part == FIELD) { to.s = x; to.v = y; }
        else if (s->part == HUE) to.h = x;
        else to.a = x;
        return set(ui, s, to);
    }
    if (e->kind != VV_KEY_DOWN || (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER))) return false;
    const float by = e->modifiers & VV_SHIFT ? 0.1f : 0.01f;
    switch (e->keyboard) {
        case VV_LEFT: x = -by; break;
        case VV_RIGHT: x = by; break;
        case VV_UP: y = by; break;
        case VV_DOWN: y = -by; break;
        case VV_PAGE_UP: y = 0.1f; break;
        case VV_PAGE_DOWN: y = -0.1f; break;
        case VV_HOME: x = -1; break;
        case VV_END: x = 1; break;
        default: return false;
    }
    if (s->part == FIELD) { to.s += x; to.v += y; }
    else if (s->part == HUE) to.h += x + y;
    else to.a += x + y;
    return set(ui, s, to);
}

static void slider(Vivid *ui, VividId parent, VvColorBox *b, Part part, const char *label, float height) {
    const VvPalette *kept = vv_color_state(ui, b->wire.key);
    if (!kept) return;
    const VvHsv c = kept->shade;
    const Slider s = {b, c, part, vivid_key_focused(ui, key(b, part)) && vivid_focus_visible(ui),
        vivid_theme(ui)->primary};
    void *context = vivid_copy(ui, &s, sizeof(s));
    if (!context) return;
    VV_NODE(ui, parent, .role = VV_SLIDER, .label = label, .id = key(b, part), .height = height,
        .rigid = true, .focusable = true, .no_ring = true, .handler = slide, .context = context,
        .paint = paint, .paint_context = context, .cursor = part == FIELD ? VV_CURSOR_CROSSHAIR :
        VV_CURSOR_POINTER, .value = part == FIELD ? c.s : part == HUE ? c.h : c.a);
}

void vv_color_sliders(Vivid *ui, VividId parent, VvColorBox *b) {
    slider(ui, parent, b, FIELD, "Saturation and brightness", 130);
    slider(ui, parent, b, HUE, "Hue", 16);
    if (b->alpha) slider(ui, parent, b, ALPHA, "Opacity", 16);
}
