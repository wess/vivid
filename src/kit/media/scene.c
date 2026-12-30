#include "../kit.h"
#include <vivid/kit/media.h>

typedef struct { float x, y, w, h; } Map;

static Map map(VividRect view, VividSize world, VividFit fit, bool stretch) {
    const float w = world.w > 0 && isfinite(world.w) ? world.w : 1, h = world.h > 0 &&
        isfinite(world.h) ? world.h : 1;
    const VividRect r = vivid_fit((VividSize){w, h}, view, stretch ? VV_FIT_FILL :
        fit == VV_FIT_COVER ? fit : VV_FIT_CONTAIN);
    return (Map){r.x, r.y, r.w / w, r.h / h};
}

VividPoint vivid_gpuview_point(VividRect view, VividSize world, VividFit fit, bool stretch, VividPoint at) {
    const Map m = map(view, world, fit, stretch);
    return (VividPoint){m.w > 0 ? (at.x - m.x) / m.w : 0, m.h > 0 ? (at.y - m.y) / m.h : 0};
}

static VividRect place(const Map *m, VividRect r, float pixels) {
    VividRect out = {m->x + r.x * m->w, m->y + r.y * m->h, r.w * m->w, r.h * m->h};
    if (pixels <= 0) return out;
    const float right = roundf((out.x + out.w) * pixels) / pixels,
        bottom = roundf((out.y + out.h) * pixels) / pixels;
    out.x = roundf(out.x * pixels) / pixels;
    out.y = roundf(out.y * pixels) / pixels;
    return (VividRect){out.x, out.y, right - out.x, bottom - out.y};
}

static bool sane(VividRect r) {
    return isfinite(r.x) && isfinite(r.y) && isfinite(r.w) && isfinite(r.h) && r.w > 0 && r.h > 0;
}

static void draw(Vivid *ui, VividRect bounds, void *context) {
    const VividGpuView *p = context;
    const Map m = map(bounds, p->size, p->fit, p->stretch);
    const float unit = fminf(m.w, m.h), pixels = p->pixelated ? ui->scale : 0;
    vivid_draw_clip(ui, bounds);
    for (size_t i = 0; i < p->count; ++i) {
        const VividSprite *s = &p->sprites[i];
        if (!sane(s->rect) || s->fade >= 1) continue;
        const VividRect r = place(&m, s->rect, pixels), seen = vv_intersect(r, bounds);
        if (seen.w <= 0 || seen.h <= 0) continue;
        const float alpha = 1 - vv_clamp(s->fade, 0, 1), radius = fmaxf(0, s->radius) * unit;
        if (s->image.index) {
            const VividSize size = vivid_image_size(ui, s->image);
            const bool part = sane(s->source);
            vivid_draw_image(ui, r, s->image, part ? (VividRect){s->source.x * size.w, s->source.y * size.h,
                s->source.w * size.w, s->source.h * size.h} : (VividRect){0}, radius, alpha);
            continue;
        }
        VividColor fill = s->fill, outline = s->outline;
        fill.a *= alpha;
        outline.a *= alpha;
        vivid_draw_quad(ui, (VividQuad){.rect = r, .fill = fill, .outline = outline, .radius = radius,
            .border = s->border > 0 ? fmaxf(s->border * unit, 1 / ui->scale) : 0});
    }
    if (p->paint) p->paint(ui, bounds, p->context);
    vivid_draw_unclip(ui);
}

VividId vivid_gpuview(Vivid *ui, VividId parent, VividGpuView p) {
    const VividTheme *t = vivid_theme(ui);
    VividNode n = {.id = VV_KEYED(ui, parent, p, p.label ? p.label : "gpuview"), .role = VV_IMAGE,
        .label = p.label, .width = VV_FILL, .height = 240,
        .fill = vv_or(p.background, t->surface), .clip = true};
    if (!p.sprites) p.count = 0;
    VV_PLACE(n, p);
    VividGpuView *kept = vivid_copy(ui, &p, sizeof(p));
    if (kept) { n.paint = draw; n.paint_context = kept; }
    return vivid_node(ui, parent, n);
}
