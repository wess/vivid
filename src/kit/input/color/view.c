#include "color.h"

VvPalette *vv_color_state(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "color"), sizeof(VvPalette), NULL);
}

static void show(const VvColorBox *b) {
    char hex[10];
    vv_hex(hex, b->value, b->alpha);
    if (strcmp(hex, vivid_editor_text(b->editor)))
        vivid_editor_replace(b->editor, 0, vivid_editor_length(b->editor), hex);
}

static bool send(Vivid *ui, VvColorBox *b, VividEventKind kind) {
    char hex[10];
    VividColor color = b->value;
    vv_hex(hex, color, b->alpha);
    return vv_send(ui, &b->wire, (VividEvent){.kind = kind, .text = hex, .data = &color});
}

static bool adopt(Vivid *ui, VvColorBox *b, VividColor color) {
    if (!b->alpha) color.a = 1;
    if (vv_color_same(color, b->value)) return false;
    b->value = color;
    send(ui, b, VV_CHANGE);
    return ui->dirty = true;
}

void vv_color_pick(Vivid *ui, VvColorBox *b, VividColor color) {
    if (b->readonly) return;
    adopt(ui, b, color);
    show(b);
}

void vv_color_open(Vivid *ui, VvColorBox *b, bool open) {
    VvPalette *s = vv_color_state(ui, b->wire.key);
    if (!s || (open && (b->readonly || (b->plain && !b->count)))) return;
    if (open) vv_focus(ui, vv_lookup(ui, b->wire.key), false);
    s->open = open;
    s->at = -1;
    for (size_t i = 0; open && s->at < 0 && i < b->count; ++i)
        if (vv_color_same(b->swatches[i], b->value)) s->at = (int64_t)i;
    ui->dirty = true;
}

static bool first(Vivid *ui, const VividEvent *e, void *context) {
    VvColorBox *b = context;
    VividColor color;
    const bool blur = e->kind == VV_FOCUS && e->value <= 0;
    if (e->kind == VV_KEY_DOWN && e->keyboard == VV_DOWN &&
            !(e->modifiers & (VV_SHIFT | VV_CONTROL | VV_SUPER))) {
        vv_color_open(ui, b, true);
        return true;
    }
    if (e->kind == VV_CHANGE) {
        if (vivid_css(e->text, &color)) adopt(ui, b, color);
        return true;
    }
    if (!blur && e->kind != VV_SUBMIT) return false;
    if (!b->readonly) show(b);
    if (blur) return false;
    return send(ui, b, VV_SUBMIT);
}

static bool swatch(Vivid *ui, const VividEvent *e, void *context) {
    VvColorBox *b = context;
    const VvPalette *s = vv_color_state(ui, b->wire.key);
    if (!s || e->kind != VV_PRESS) return false;
    vv_color_open(ui, b, !s->open);
    return true;
}

static void sample(Vivid *ui, VividRect r, void *context) {
    const VividColor c = *(const VividColor *)context;
    if (c.a < 1) vv_color_checks(ui, (VividRect){r.x + 1, r.y + 1, r.w - 2, r.h - 2}, 5);
    vivid_draw_rect(ui, r, c, 4);
}

static VividColor *swatches(Vivid *ui, const VividColorInput *p, VvColorBox *b) {
    const VividTheme *t = vivid_theme(ui);
    b->count = p->swatches ? p->swatch_count : VV_HUES * 10;
    b->columns = p->swatches ? 8 : VV_HUES;
    if (!b->count || b->count > SIZE_MAX / sizeof(VividColor)) { b->count = 0; return NULL; }
    VividColor *all = vv_alloc(&ui->arena, b->count * sizeof(*all));
    if (!all) b->count = 0;
    for (size_t i = 0; i < b->count; ++i)
        all[i] = p->swatches ? vv_solid(t, p->swatches[i]) : t->palette[i % VV_HUES][i / VV_HUES];
    return all;
}

VividId vivid_colorinput(Vivid *ui, VividId parent, VividColorInput p) {
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics m = vv_metrics(p.size);
    const float pad = m.pad - 6, side = m.height - 12;
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label), p);
    const VividColor set = vv_unset(p.value) ? p.value : vv_solid(t, p.value);
    VvPalette *s = vv_color_state(ui, wire.key);
    VvColorBox *b = vivid_copy(ui, &(VvColorBox){.wire = wire, .value = vivid_alpha(set, p.alpha ? set.a : 1),
        .alpha = p.alpha, .readonly = p.readonly, .plain = p.no_picker}, sizeof(*b));
    if (!s || !b) return VV_NONE;
    if (p.disabled || p.readonly) s->open = false;
    if (!vv_color_same(vv_hsv_color(s->shade), b->value)) s->shade = vv_hsv(b->value, s->shade);
    b->swatches = swatches(ui, &p, b);
    VividNode box = {.fade = p.disabled ? 0.4f : 0, .disabled = p.disabled};
    VV_PLACE_INPUT(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    VividNode f = vv_box_frame(ui, wire.key, p.error, p.disabled, p.size, p.radius);
    if (s->open && !p.error) f.outline = t->primary;
    const VividId frame = vivid_node(ui, inner, f);
    const VividKey button = vivid_subkey(wire.key, "swatch");
    VV_NODE(ui, frame, .role = VV_BUTTON, .label = "Pick a color", .id = button, .width = side,
        .height = side, .rigid = true, .margin = {0, 0, 0, pad - 1}, .radius = 4, .border = 1,
        .outline = vivid_key_hovered(ui, button) ? t->dimmed : t->border, .paint = sample,
        .paint_context = vivid_copy(ui, &b->value, sizeof(b->value)), .handler = swatch, .context = b,
        .focusable = true, .tab_index = VV_KEEP_FOCUS, .disabled = p.disabled || p.readonly,
        .cursor = VV_CURSOR_POINTER);
    b->editor = vv_box(ui, frame, &wire, (VvBox){.first = first, .context = b, .entry = {
        .label = VV_NAME(p), .text = m.text, .pad = 8, .options = {.readonly = p.readonly, .limit = 64},
        .autofocus = p.autofocus, .mono = true}});
    if (!b->editor) return inner;
    VividColor typed;
    const char *text = vivid_editor_text(b->editor);
    bool same = vivid_css(text, &typed);
    if (same && !p.alpha) typed.a = 1;
    same = same && vv_color_same(typed, b->value);
    if (!s->begun) { char hex[10]; vv_hex(hex, b->value, p.alpha); vivid_editor_set(b->editor, hex); }
    else if (!vv_box_focused(ui, wire.key) || (!vv_color_same(s->seen, b->value) && !same)) show(b);
    s->begun = true;
    s->seen = b->value;
    if (s->open) vv_color_popup(ui, inner, b);
    return inner;
}
