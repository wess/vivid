#include "part.h"

typedef struct { VividColor ink; float start, end; bool moving; } Stripes;
enum { SLICES = 12 };

static void lines(Vivid *ui, VividRect part, VividRect bar, const Stripes *s, float shift) {
    const float step = fmaxf(12, bar.h * 1.5f), width = step / 2.83f;
    const float lean = bar.h + 2 * width, first = bar.x + shift * step;
    if (!(part.w > 0) || !(part.h > 0)) return;
    vivid_draw_clip(ui, part);
    const float from = first + floorf((part.x - first - lean - width) / step) * step;
    for (int i = 0; from + (float)i * step < part.x + part.w + width && i < 4096; ++i) {
        const float x = from + (float)i * step;
        vivid_draw_line(ui, (VividPoint){x, bar.y + bar.h + width},
            (VividPoint){x + lean, bar.y - width}, width, s->ink);
    }
    vivid_draw_unclip(ui);
}

static void end(Vivid *ui, VividRect bar, const Stripes *s, float shift, float radius, bool right) {
    const float wide = radius / SLICES;
    for (int i = 0; radius > 0 && i < SLICES; ++i) {
        const float in = ((float)i + 0.5f) * wide, away = radius - in,
            cut = radius - sqrtf(radius * radius - away * away);
        const float x = right ? bar.x + bar.w - (float)(i + 1) * wide : bar.x + (float)i * wide;
        lines(ui, (VividRect){x, bar.y + cut, wide, bar.h - 2 * cut}, bar, s, shift);
    }
}

static void stripes(Vivid *ui, VividRect r, void *context) {
    const Stripes *s = context;
    const VividRect seen = vv_paint_clip(ui);
    const float left = fmaxf(r.x, seen.x), right = fminf(r.x + r.w, seen.x + seen.w);
    if (!(right > left) || r.y >= seen.y + seen.h || r.y + r.h <= seen.y || r.w < s->start + s->end) return;
    const float shift = s->moving ? vivid_cycle(ui, 1) : 0;
    const float from = fmaxf(left, r.x + s->start), to = fminf(right, r.x + r.w - s->end);
    end(ui, r, s, shift, s->start, false);
    lines(ui, (VividRect){from, r.y, to - from, r.h}, r, s, shift);
    end(ui, r, s, shift, s->end, true);
}

VividId vivid_progress(Vivid *ui, VividId parent, VividProgress p) {
    static const float heights[] = {4, 6, 8, 12, 16};
    const VividTheme *t = vivid_theme(ui);
    const float height = p.height > 0 ? p.height : heights[vv_step(p.size, VV_MD)];
    const float round = p.radius ? fminf(vv_corner(t, p.radius), height / 2) : height / 2;
    const bool written = height >= 14;
    size_t count = p.part_count;
    const VvPart *parts = vv_parts(ui, p.parts, &count, p.value, p.color);
    float total = 0;
    for (size_t i = 0; i < count; ++i) total += parts[i].share;
    VividNode n = {
        .role = VV_PROGRESS, .label = p.label, .progress = total, .flow = VV_ROW, .align = VV_STRETCH,
        .width = VV_FILL, .height = height, .rigid = true, .radius = round,
        .fill = t->palette[VV_HUE_GRAY][t->dark ? 7 : 2],
    };
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.tooltip);
    VV_PLACE(n, p);
    n.height = height;
    const VividId bar = vivid_node(ui, parent, n);
    for (size_t i = 0; i < count; ++i) {
        const char *text = p.parts ? parts[i].label : p.label;
        const VividColor ink = vv_readable(parts[i].color), fill = written &&
            text ? vv_legible(parts[i].color, &ink, 1) : parts[i].color;
        const float first = i ? 0 : round, last = i + 1 < count ? 0 : round;
        const Stripes look = {vivid_alpha((VividColor){1, 1, 1, 1}, 0.18f), first, last, p.animated};
        const VividId part = VV_NODE(ui, bar, .width_fraction = parts[i].share, .rigid = true, .fill = fill,
            .corners = {first, last, last, first}, .align = VV_CENTER, .justify = VV_CENTER,
            .paint = p.striped || p.animated ? stripes : NULL,
            .paint_context = vivid_copy(ui, &look, sizeof(look)));
        if (!written || !text) continue;
        VividNode word = vv_line(t, text, fminf(height * 0.7f, t->text_size[1]), ink);
        word.weight = 600;
        word.ellipsis = true;
        word.margin = (VividEdges){0, 6, 0, 6};
        vivid_node(ui, part, word);
    }
    return bar;
}
