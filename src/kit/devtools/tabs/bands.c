#include "../devtools.h"

const char *const vv_dev_band_names[VV_DEV_BANDS] = {"Frames", "Layout", "Paint",
    "Application work", "Network"};

VividColor vv_dev_band(const VvInk *ink, unsigned band) {
    const VividColor colors[VV_DEV_BANDS] = {ink->success, ink->warning, ink->tag, ink->accent, ink->info};
    return colors[band < VV_DEV_BANDS ? band : 0];
}

typedef struct { float at, width; } Span;
typedef struct { VividColor color; unsigned count; Span spans[]; } Track;

static void paint(Vivid *ui, VividRect r, void *context) {
    const Track *t = context;
    float drawn = -1;
    for (unsigned i = 0; i < t->count; ++i) {
        const float x = r.x + t->spans[i].at * r.w,
            w = vv_min(vv_max(t->spans[i].width * r.w, 1), vv_max(r.x + r.w - x, 1));
        if (x + w <= drawn + 0.5f) continue;
        vivid_draw_rect(ui, (VividRect){x, r.y + 2, w, r.h - 4}, t->color, 1);
        drawn = x + w;
    }
}

static const VividDevEvent *event(const VvDev *dev, unsigned i) {
    return &((const VvEventRecord *)(void *)vv_dev_ring_at(&dev->events, i))->event;
}

static int earlier(const void *a, const void *b) {
    const Span *x = a, *y = b;
    return x->at < y->at ? -1 : x->at > y->at;
}

void vv_dev_bands(Vivid *ui, VividId parent, VvPanel *p, unsigned band) {
    const VvDev *dev = p->dev;
    double from = 0, to = 0;
    for (unsigned i = 0; i < dev->events.count; ++i) {
        const VividDevEvent *e = event(dev, i);
        if (!i || e->start < from) from = e->start;
        if (!i || e->start + e->duration > to) to = e->start + e->duration;
    }
    const double span = to - from > 1e-6 ? to - from : 1e-6;
    const VividId ruler = VV_NODE(ui, parent, .flow = VV_ROW, .align = VV_CENTER, .height = 22, .rigid = true,
        .pad = {0, 8, 0, 8}, .outline = p->ink.line, .borders = {0, 0, 1, 0}, .fill = p->ink.chrome);
    VV_NODE(ui, ruler, .width = 120, .rigid = true);
    const VividId marks = VV_NODE(ui, ruler, .flow = VV_ROW, .width = VV_FLEX(1), .justify = VV_BETWEEN);
    for (unsigned i = 0; i < 4 && dev->events.count; ++i)
        vivid_node(ui, marks, vv_dev_words(p, vv_dev_clock(ui, from + span * i / 3), p->ink.dim));
    for (unsigned b = 0; b < VV_DEV_BANDS; ++b) {
        if (band != VV_DEV_BANDS && band != b) continue;
        const VividId row = VV_NODE(ui, parent, .flow = VV_ROW, .align = VV_CENTER, .height = 21,
            .rigid = true, .pad = {0, 8, 0, 8}, .outline = p->ink.line, .borders = {0, 0, 1, 0});
        VividNode name = vv_dev_words(p, vv_dev_band_names[b], p->ink.dim);
        name.width = 120;
        name.rigid = name.ellipsis = true;
        vivid_node(ui, row, name);
        Track *t = vv_alloc(&ui->arena, sizeof(*t) + dev->events.count * sizeof(Span));
        if (!t) return;
        t->color = vv_dev_band(&p->ink, b);
        t->count = 0;
        for (unsigned i = 0; i < dev->events.count; ++i) {
            const VividDevEvent *e = event(dev, i);
            if ((unsigned)e->band == b)
                t->spans[t->count++] = (Span){(float)((e->start - from) / span), (float)(e->duration / span)};
        }
        qsort(t->spans, t->count, sizeof(Span), earlier);
        VV_NODE(ui, row, .role = VV_IMAGE, .label = vv_dev_count(ui, t->count, "event", "events"),
            .width = VV_FLEX(1), .height = 14, .radius = 2, .fill = p->ink.stripe, .paint = paint,
            .paint_context = t, .clip = true);
    }
}
