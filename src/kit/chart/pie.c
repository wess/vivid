#include "chart.h"

typedef struct { const char *name; double value; float from, sweep; VividColor color; int64_t index; } Slice;
typedef struct {
    VvWire wire;
    Slice *slices;
    size_t count;
    float hole;
    VvChartSpot *spot;
} Pie;
enum { SWELL = 4, MOST = 256 };

static float radius_of(VividRect r) { return fmaxf(1, fminf(r.w, r.h) / 2 - SWELL); }

static void paint(Vivid *ui, VividRect r, void *context) {
    const Pie *p = context;
    const VividPoint middle = {r.x + r.w / 2, r.y + r.h / 2};
    for (size_t i = 0; i < p->count; ++i) {
        const Slice *s = &p->slices[i];
        const float radius = radius_of(r) + (p->spot->on && p->spot->at == (int64_t)i ? SWELL : 0);
        const float gap = 2 / radius * 57.29578f, apart = p->count > 1 ? fminf(gap, s->sweep * 0.4f) : 0;
        const float width = p->hole > 0 ? fmaxf(1, radius - radius_of(r) * p->hole) : 0;
        vivid_draw_arc(ui, middle, radius, width, s->from + apart / 2, s->sweep - apart, s->color);
    }
}

static int64_t under(const Pie *p, VividRect r, float x, float y) {
    const float dx = x - r.x - r.w / 2, dy = y - r.y - r.h / 2, away = hypotf(dx, dy), radius = radius_of(r);
    if (away > radius + SWELL || away < radius * p->hole) return -1;
    float angle = atan2f(dx, -dy) * 57.29578f;
    if (angle < 0) angle += 360;
    for (size_t i = 0; i < p->count; ++i)
        if (angle < p->slices[i].from + p->slices[i].sweep) return (int64_t)i;
    return (int64_t)p->count - 1;
}

static bool go(Pie *p, int64_t to, bool keyed) {
    const VvChartSpot was = *p->spot;
    *p->spot = (VvChartSpot){.at = to < 0 ? was.at : to, .on = to >= 0, .keyed = keyed};
    return was.on != p->spot->on || was.at != p->spot->at;
}

static bool event(Vivid *ui, const VividEvent *e, void *context) {
    Pie *p = context;
    const int64_t n = (int64_t)p->count, at = p->spot->at;
    VividRect r;
    if (!vivid_rect(ui, p->wire.key, &r)) return false;
    switch (e->kind) {
        case VV_POINTER_MOVE: case VV_DRAG: return go(p, under(p, r, e->x, e->y), false);
        case VV_HOVER: return e->value <= 0 && !p->spot->keyed && go(p, -1, false);
        case VV_FOCUS: return e->value <= 0 && go(p, -1, false);
        case VV_KEY_DOWN:
            if (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER)) return false;
            if (e->keyboard == VV_RIGHT || e->keyboard == VV_DOWN) {
                go(p, p->spot->on ? (at + 1) % n : 0, true);
                return true;
            }
            if (e->keyboard == VV_LEFT || e->keyboard == VV_UP) {
                go(p, p->spot->on ? (at + n - 1) % n : n - 1, true);
                return true;
            }
            if (e->keyboard == VV_HOME || e->keyboard == VV_END) {
                go(p, e->keyboard == VV_HOME ? 0 : n - 1, true);
                return true;
            }
            if (e->keyboard == VV_ESCAPE) return go(p, -1, false);
            if (e->keyboard != VV_ENTER && e->keyboard != VV_SPACE) return false;
            break;
        case VV_PRESS: break;
        default: return false;
    }
    if (!p->spot->on || at >= n) return false;
    VvWire wire = p->wire;
    wire.index = p->slices[at].index;
    vv_send(ui, &wire, (VividEvent){.kind = VV_PRESS, .value = 1, .text = p->slices[at].name});
    return true;
}

static size_t cut(Vivid *ui, const VividPieChart *p, Slice *out) {
    double total = 0;
    float from = 0;
    size_t count = 0;
    for (size_t i = 0; p->slices && i < p->count && count < MOST; ++i) {
        const VividSlice *s = &p->slices[i];
        if (!isfinite(s->value) || s->value <= 0) continue;
        out[count++] = (Slice){.name = s->label ? vivid_copy(ui, s->label, strlen(s->label) + 1) : NULL,
            .value = vv_chart_safe(s->value), .color = vv_chart_color(vivid_theme(ui), s->color, i),
            .index = (int64_t)i};
        total += vv_chart_safe(s->value);
    }
    for (size_t i = 0; i < count; ++i) {
        out[i].from = from;
        out[i].sweep = (float)(out[i].value / total * 360);
        from += out[i].sweep;
    }
    return count;
}

VividId vivid_piechart(Vivid *ui, VividId parent, VividPieChart p) {
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Chart");
    const float wide = p.diameter > 0 ? fminf(p.diameter, 2000) : 160;
    const size_t most = p.slices ? p.count < MOST ? p.count : MOST : 0;
    VvChartSpot *spot = vivid_state(ui, vivid_subkey(key, "spot"), sizeof(VvChartSpot), NULL);
    Slice *slices = vv_alloc(&ui->arena, (most + 1) * sizeof(*slices));
    VvEntryRow *rows = vv_alloc(&ui->arena, (most + 1) * sizeof(*rows));
    Pie *pie = vv_alloc(&ui->arena, sizeof(*pie));
    if (!spot || !slices || !rows || !pie) return VV_NONE;
    *pie = (Pie){.wire = VV_WIRE(key, p), .slices = slices, .count = cut(ui, &p, slices),
        .hole = vv_clamp(p.hole, 0, 0.95f), .spot = spot};
    if (p.no_hover || p.disabled || spot->at >= (int64_t)pie->count) *spot = (VvChartSpot){0};
    for (size_t i = 0; i < pie->count; ++i)
        rows[i] = (VvEntryRow){.name = slices[i].name, .color = slices[i].color,
            .value = vivid_chart_value(ui, slices[i].value, p.prefix, p.suffix),
            .extra = slices[i].sweep < 3.6f ? "<1%" : vivid_format(ui, "%.0f%%",
            (double)slices[i].sweep / 3.6)};
    VividNode box = {.flow = VV_ROW, .gap = 24, .align = VV_CENTER, .fade = p.disabled ? 0.5f : 0};
    VV_PLACE(box, p);
    const VividId root = vivid_node(ui, parent, box);
    const bool hover = !p.no_hover && pie->count;
    const VividId canvas = VV_NODE(ui, root, .role = VV_CANVAS, .id = key,
        .label = p.label ? p.label : "Chart", .width = wide + 2 * SWELL, .height = wide + 2 * SWELL,
        .rigid = true, .align = VV_CENTER, .justify = VV_CENTER, .no_ring = true, .disabled = p.disabled,
        .focusable = hover, .handler = hover ? event : NULL, .context = hover ? pie : NULL,
        .paint = pie->count ? paint : NULL, .paint_context = pie, .cursor = p.action ||
        p.on ? VV_CURSOR_POINTER : VV_CURSOR_ARROW);
    vv_chart_ring(ui, canvas, key);
    if (!pie->count) { vv_chart_nothing(ui, canvas, p.empty); return canvas; }
    for (size_t i = 0; i < pie->count && i < VV_NOTES; ++i)
        vv_chart_note(ui, canvas, VV_LIST_ITEM,
            vivid_format(ui, "%s: %s, %s", rows[i].name ? rows[i].name : "Unnamed",
            rows[i].value, rows[i].extra));
    if (spot->on) {
        const Slice *s = &slices[spot->at];
        const float angle = (s->from + s->sweep / 2) / 57.29578f, reach = wide / 2 * (1 + pie->hole) / 2;
        const VvEntryRow one = {.name = rows[spot->at].extra,
            .value = rows[spot->at].value, .color = s->color};
        vv_chart_tip(ui, canvas, key, (VividRect){wide / 2 + SWELL + sinf(angle) * reach,
            wide / 2 + SWELL - cosf(angle) * reach, 1, 1}, VV_ABOVE, s->name, &one, 1);
    }
    if (p.no_legend) return canvas;
    for (size_t i = 0; i < pie->count && !p.values; ++i) rows[i].value = rows[i].extra = NULL;
    vv_chart_legend(ui, root, rows, pie->count, true);
    return canvas;
}
