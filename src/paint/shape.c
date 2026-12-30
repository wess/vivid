#include "path.h"

static bool drawable(const Vivid *ui, const VividPath *path, VividPoint at, float scale) {
    return ui && ui->painting && path && !path->failed && scale > 0 && isfinite(scale) &&
           isfinite(at.x * ui->scale) && isfinite(at.y * ui->scale);
}

static VvMask shape_at(const Vivid *ui, VividPoint at, float scale) {
    const float x = at.x * ui->scale, y = at.y * ui->scale;
    VvMask s;
    memset(&s, 0, sizeof(s));
    s.scale = scale * ui->scale;
    s.x = x - floorf(x);
    s.y = y - floorf(y);
    return s;
}

void vivid_draw_fill(Vivid *ui, const VividPath *path, VividPoint at, float scale, bool even_odd,
                     VividColor color) {
    if (!drawable(ui, path, at, scale) || color.a <= 0) return;
    VvMask s = shape_at(ui, at, scale);
    s.even_odd = even_odd;
    vv_mask_draw(ui, path, at, &s, (VvStamp){.fill = vv_pack(color, ui->paint_fade)});
}

void vivid_draw_stroke(Vivid *ui, const VividPath *path, VividPoint at, float scale, float width,
                       VividColor color) {
    if (!drawable(ui, path, at, scale) || !(width > 0) || color.a <= 0) return;
    VvMask s = shape_at(ui, at, scale);
    s.width = width * s.scale;
    s.round = 1;
    vv_mask_draw(ui, path, at, &s, (VvStamp){.fill = vv_pack(color, ui->paint_fade)});
}

static bool pattern(VvMask *s, const VividPathStyle *style) {
    if (!style->dash_count || !style->dashes) return true;
    if (style->dash_count > VV_DASHES || !isfinite(style->dash_offset)) return false;
    for (size_t i = 0; i < style->dash_count; ++i) {
        if (!(style->dashes[i] >= 0) || !isfinite(style->dashes[i])) return false;
        s->dashes[i] = style->dashes[i] * s->scale;
    }
    s->offset = style->dash_offset * s->scale;
    s->count = (unsigned)style->dash_count;
    return true;
}

static VividRect spanned(const VividPath *path, const VividPathStyle *style, float scale) {
    VividRect r;
    if (style->area.w > 0 && style->area.h > 0) return style->area;
    if (!vv_path_bounds(path, &r)) return (VividRect){0};
    const float pad = fmaxf(style->width, 0) / 2;
    return (VividRect){style->at.x + (r.x - pad) * scale, style->at.y + (r.y - pad) * scale,
                       (r.w + 2 * pad) * scale, (r.h + 2 * pad) * scale};
}

void vivid_draw_path(Vivid *ui, const VividPath *path, VividPathStyle style) {
    const float scale = style.scale != 0 ? style.scale : 1;
    if (!drawable(ui, path, style.at, scale) ||
            (style.fill.a <= 0 && !(style.use_gradient && style.gradient.a > 0))) return;
    VvMask s = shape_at(ui, style.at, scale);
    if (style.width > 0) {
        s.width = style.width * s.scale;
        s.cap = (float)style.cap;
        s.join = (float)style.join;
        s.miter = style.miter > 0 ? style.miter : 4;
        if (!pattern(&s, &style)) { ui->overflow = true; return; }
    } else {
        s.even_odd = style.even_odd;
    }
    const VvBrush brush = {style.gradient_angle, style.gradient_start, style.gradient_end, style.hatch,
        style.hatch_gap, style.use_gradient, style.oklab};
    vv_mask_draw(ui, path, style.at, &s, (VvStamp){vv_pack(style.fill, ui->paint_fade),
        vv_pack(style.gradient, ui->paint_fade), &brush, style.use_gradient ? spanned(path, &style, scale) :
        (VividRect){0}});
}
