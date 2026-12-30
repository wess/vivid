#include "view.h"

typedef struct {
    VividId id;
    VividRect clip;
    VividColor selected;
} Paint;

typedef struct { VividRect clip; VividColor color; } Fill;

static void fill(Vivid *ui, VividRect rect, void *context) {
    const Fill *f = context;
    vv_instance(ui, (VvInstance){.rect = rect, .clip = f->clip, .fill = vv_pack(f->color, ui->paint_fade)},
        0);
}

static void caret(Vivid *ui, VividId id, VividRect clip, VividColor ink, bool hidden) {
    const double blink = 0.53, stop = 10;
    const VividRect c = vv_editor_caret(ui, id);
    const float w = fmaxf(1, roundf(1.5f * ui->scale) / ui->scale);
    ui->caret = (VividRect){c.x, c.y, w, c.h};
    ui->caret_live = true;
    const bool away = !ui->shown.active && ui->hub->host != &vv_test_host;
    if (hidden || away) return;
    const double since = fmax(0, ui->time - ui->caret_time);
    /* The caret stops blinking after a while, so an idle window can sleep. */
    if (since < stop && !ui->hub->reduced_motion) {
        const double phase = floor(since / blink);
        vivid_animate_at(ui, ui->caret_time + (phase + 1) * blink);
        if (fmod(phase, 2) == 1) return;
    }
    const VividRect bar = {roundf(c.x * ui->scale) / ui->scale, c.y + c.h * 0.08f, w, c.h * 0.84f};
    vv_instance(ui, (VvInstance){.rect = bar, .clip = clip, .fill = vv_pack(ink, ui->paint_fade)}, 0);
}

static void placeholder(Vivid *ui, const VividNode *d, VividPoint at, VividRect inner,
                        VividRect clip, VividColor ink) {
    VividText style = vv_node_style(d);
    style.text = d->placeholder;
    style.spans = NULL;
    style.span_count = 0;
    VvText *t = vv_text(ui, &style);
    if (!t) return;
    vv_text_wrap(ui, t, style.wrap ? inner.w : -1);
    vv_text_paint(ui, t, at, inner.w, clip, ink, NULL);
}

static void slide(Vivid *ui, VividId id, VvView *v, VividRect inner, bool focused) {
    VvShown r;
    if (!vv_view_row(ui, id, 0, inner.w, &r)) return;
    const float limit = fmaxf(0, r.text->width + 2 - inner.w);
    if (focused) {
        const size_t head = vv_row_shown(&r, ui->nodes[id].desc.editor->selection.head);
        const float x = vv_text_caret(ui, r.text, inner.w, head).x;
        if (x - v->scroll_x > inner.w - 2) v->scroll_x = x - inner.w + 2;
        if (x < v->scroll_x) v->scroll_x = x;
    }
    v->scroll_x = vv_clamp(v->scroll_x, 0, limit);
}

static bool row(Vivid *ui, const VvShown *r, VividPoint at, void *context) {
    const Paint *p = context;
    const VividNode *d = &ui->nodes[p->id].desc;
    const VividEditor *e = d->editor;
    const size_t low = vv_low(e->selection), high = vv_high(e->selection);
    if (low != high && low <= r->start + r->bytes && high >= r->start && !e->marking) {
        Fill f = {p->clip, p->selected};
        vv_row_bands(ui, r, at, low > r->start ? low - r->start : 0, high - r->start, fill, &f);
    }
    vv_text_paint(ui, r->text, (VividPoint){at.x + r->look.left, at.y + r->look.above}, r->room,
        p->clip, d->ink, NULL);
    return true;
}

void vv_editor_paint(Vivid *ui, VividId id, VividRect clip) {
    const VividNode *d = &ui->nodes[id].desc;
    const VividEditor *e = d->editor;
    const VividRect inner = vv_view_inner(ui, id);
    const bool focused = ui->focus && ui->focus == ui->nodes[id].key;
    VvView *v = vv_view(ui, id);
    if (!v || clip.w <= 0 || clip.h <= 0) return;
    if (vv_view_wraps(ui, id)) {
        float top;
        vv_view_settle(ui, id, inner.w, vv_view_line_at(ui, id, clip.y - inner.y, inner.w, &top));
    } else if (!e->options.multiline) {
        clip = vv_intersect(clip, (VividRect){inner.x - 1, inner.y, inner.w + 2, inner.h});
        slide(ui, id, v, inner, focused);
    }
    const bool dressed = vv_view_dressed(ui, v);
    if (!e->bytes && d->placeholder) {
        const bool own = dressed && v->dress.placeholder.a > 0;
        placeholder(ui, d, vv_view_origin(ui, id), inner, clip,
            own ? v->dress.placeholder : vivid_alpha(d->ink, d->ink.a * 0.45f));
    }
    VividColor selected = d->selection.a > 0 ? d->selection : VV_RGBA(0x4c9ffe, 0.35f);
    if (!focused) selected.a *= 0.6f;
    Paint p = {id, clip, selected};
    vv_view_each(ui, id, clip, row, &p);
    const VividColor ink = dressed && v->dress.caret.a > 0 ? v->dress.caret : d->ink;
    if (focused && (vv_low(e->selection) == vv_high(e->selection) || e->marking) && !d->disabled)
        caret(ui, id, clip, ink, dressed && v->dress.no_caret);
}
