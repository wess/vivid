#include "svg.h"

static bool place(const VvSvg *c, unsigned node, const VvStyle *s, float w, float h,
                  const VividRect *given, VividRect *port) {
    if (given) { *port = *given; return given->w > 0 && given->h > 0; }
    float wide = vv_svg_measure(c, node, VV_AT_WIDTH, s, VV_OF_WIDTH, -1);
    float high = vv_svg_measure(c, node, VV_AT_HEIGHT, s, VV_OF_HEIGHT, -1);
    if (wide < 0) wide = high < 0 ? w : high * w / h;
    if (high < 0) high = wide * h / w;
    *port = (VividRect){vv_svg_measure(c, node, VV_AT_X, s, VV_OF_WIDTH, 0),
        vv_svg_measure(c, node, VV_AT_Y, s, VV_OF_HEIGHT, 0), wide, high};
    return wide > 0 && high > 0;
}

static void outline(VividRect r, VvMatrix m, VvPoint p[4]) {
    p[0] = (VvPoint){.x = r.x, .y = r.y, .move = true};
    p[1] = (VvPoint){.x = r.x + r.w, .y = r.y};
    p[2] = (VvPoint){.x = r.x + r.w, .y = r.y + r.h};
    p[3] = (VvPoint){.x = r.x, .y = r.y + r.h};
    vv_outline_transform(&(VvOutline){p, 4, 4}, m);
}

static void raster(VvSvg *c, unsigned node, const VvStyle *s, const VvSvgPicture *p, VividRect port) {
    const VividRect whole = {0, 0, (float)p->width, (float)p->height};
    const VvMatrix fit = vv_svg_fit(whole, vv_svg_get(c->doc, node, VV_AT_ASPECT), port);
    vv_svg_pixels(c, s, p->pixels, p->width, p->height, fit, vv_intersect(vv_map_box(fit, whole), port));
}

void vv_svg_pixels(VvSvg *c, const VvStyle *s, const uint32_t *pixels, unsigned w, unsigned h,
                   VvMatrix m, VividRect shown) {
    VvSource source = {.kind = VV_SOURCE_PIXELS, .pixels = pixels, .width = w, .height = h,
                       .alpha = (uint32_t)(s->alpha * 255 + 0.5f)};
    if (!vv_source_place(&source, vv_matrix(s->matrix, m))) return;
    const float across = hypotf(source.from.a, source.from.c), down = hypotf(source.from.b, source.from.d);
    VvPoint points[4];
    const VvBounds seen = vv_bounds_overlap(vv_bounds_around(vv_map_box(s->matrix, shown)), c->to->box);
    outline(shown, s->matrix, points);
    source.filter = fminf(across, down) < 0.99f ? VV_CUBIC_FILTER : VV_LINEAR_FILTER;
    if ((int64_t)(seen.right - seen.left) * (seen.bottom - seen.top) *
        vv_source_cost(&source) > *c->doc->work / 4)
        source.filter = VV_LINEAR_FILTER;
    if (s->pixelated) source.filter = VV_NEAREST_FILTER;
    else vv_pixels_shrink(c, &source);
    vv_layer_paint(c, &(VvOutline){points, 4, 4}, false, &source);
    vv_source_free(c, &source);
}

static void drawing(VvSvg *c, unsigned node, const VvStyle *s, const uint8_t *data, size_t bytes,
                    const VividRect *given) {
    VvSvgDoc doc = {.text = (const char *)data, .bytes = bytes,
        .memory = c->doc->memory, .work = c->doc->work};
    VvScratch scratch = {0};
    VvSvg inner = *c;
    VividRect box = {0}, port;
    inner.doc = &doc;
    inner.scratch = &scratch;
    inner.context = NULL;
    inner.nested++;
    if (vv_svg_parse(&doc)) {
        const bool viewed = vv_svg_box(vv_svg_get(&doc, 1, VV_AT_VIEW_BOX), &box);
        VvStyle own = vv_svg_initial;
        own.across = viewed ? box.w : 100;
        own.down = viewed ? box.h : 100;
        const float w = vv_svg_measure(&inner, 1, VV_AT_WIDTH, &own, VV_OF_WIDTH, own.across);
        const float h = vv_svg_measure(&inner, 1, VV_AT_HEIGHT, &own, VV_OF_HEIGHT, own.down);
        VvLayer layer;
        if (w > 0 && h > 0 && place(c, node, s, w, h, given, &port) &&
            vv_layer_open(c, vv_bounds_around(vv_map_box(s->matrix, port)), &layer)) {
            const VvMatrix fit = vv_svg_fit((VividRect){0, 0, w, h},
                vv_svg_get(c->doc, node, VV_AT_ASPECT), port);
            inner.to = &layer;
            vv_svg_draw(&inner, vv_matrix(s->matrix, fit), w, h);
            vv_layer_trim(&inner, &layer, s->matrix, port);
            vv_layer_blend(c, &layer, s->alpha);
            vv_layer_close(c, &layer);
        }
    }
    vv_scratch_free(&scratch);
    vv_svg_free(&doc);
}

void vv_svg_picture_in(VvSvg *c, unsigned node, const VvStyle *s, const VividRect *given) {
    enum { NESTED = 4 };
    if (c->nested > NESTED || (s->invisible && !c->measure)) return;
    VividRect port;
    if (c->measure) {
        if (place(c, node, s, 1, 1, NULL, &port)) vv_svg_include(c->measure, vv_map_box(s->matrix, port));
        return;
    }
    const VvSvgPicture *p = c->doc->pictures;
    while (p && p->node != node && vv_spend(c->doc, 5)) p = p->next;
    if (p && p->node != node) return;
    size_t bytes = 0;
    uint8_t *data = p ? NULL : vv_data_uri(c->doc, vv_svg_get(c->doc, node, VV_AT_HREF), &bytes);
    size_t at = bytes > 3 && !memcmp(data, "\xef\xbb\xbf", 3) ? 3 : 0;
    while (at < bytes && data[at] <= ' ') at++;
    const bool packed = bytes > 2 && data[0] == 0x1f && data[1] == 0x8b;
    const bool inside = packed || (at < bytes && data[at] == '<');
    if (inside) drawing(c, node, s, data, bytes, given);
    else if (data) p = vv_svg_picture(c->doc, node, data, bytes);
    free(data);
    if (p && !p->pixels) p = NULL;
    if (!c->masking && (p || inside)) c->colored = true;
    if (p && place(c, node, s, (float)p->width, (float)p->height, given, &port)) raster(c, node, s, p, port);
}

void vv_svg_image(VvSvg *c, unsigned node, const VvStyle *s) { vv_svg_picture_in(c, node, s, NULL); }
