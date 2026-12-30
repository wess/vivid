#include "../internal.h"

static const float radians = 3.14159265f / 180;

static unsigned slot(const Vivid *ui) { return ui->paint_depth < VV_CLIPS ? ui->paint_depth : VV_CLIPS; }

VividRect vv_paint_clip(const Vivid *ui) { return ui->paint_clip[slot(ui)]; }

void vivid_draw_clip(Vivid *ui, VividRect rect) {
    if (!ui || !ui->painting) return;
    const VividRect clip = vv_intersect(vv_paint_clip(ui), rect);
    ui->paint_depth++;
    ui->paint_clip[slot(ui)] = clip;
    if (ui->paint_depth >= VV_CLIPS) ui->overflow = true;
}

void vivid_draw_unclip(Vivid *ui) { if (ui && ui->painting && ui->paint_depth) ui->paint_depth--; }

void vivid_draw_quad(Vivid *ui, VividQuad q) {
    if (!ui || !ui->painting) return;
    VvInstance in = {.rect = q.rect, .clip = vv_paint_clip(ui),
        .corners = {q.radius + q.corners.top_left, q.radius + q.corners.top_right,
                    q.radius + q.corners.bottom_right, q.radius + q.corners.bottom_left},
        .borders = {q.border + q.borders.top, q.border + q.borders.right,
                    q.border + q.borders.bottom, q.border + q.borders.left},
        .params = {q.blur, VV_KIND_BOX, 0, q.dashed ? VV_DASHED : 0},
        .fill = vv_pack(q.fill, ui->paint_fade), .gradient = vv_pack(q.gradient, ui->paint_fade),
        .stroke = vv_pack(q.outline, ui->paint_fade)};
    vv_brush(&in, &(VvBrush){q.gradient_angle, q.gradient_start, q.gradient_end, q.hatch, q.hatch_gap,
                             q.use_gradient, q.oklab}, q.rect);
    vv_instance(ui, in, 0);
}

void vivid_draw_rect(Vivid *ui, VividRect rect, VividColor color, float radius) {
    vivid_draw_quad(ui, (VividQuad){.rect = rect, .fill = color, .radius = radius});
}

void vivid_draw_circle(Vivid *ui, VividPoint c, float radius, VividColor color) {
    vivid_draw_rect(ui, (VividRect){c.x - radius, c.y - radius, 2 * radius, 2 * radius}, color, radius);
}

void vivid_draw_dashes(Vivid *ui, VividPoint a, VividPoint b, float width, float dash, VividColor color) {
    if (!ui || !ui->painting || !(width > 0)) return;
    const float pad = width / 2 + 1;
    vv_instance(ui, (VvInstance){
        .rect = {fminf(a.x, b.x) - pad, fminf(a.y, b.y) - pad, fabsf(a.x - b.x) + 2 * pad,
                 fabsf(a.y - b.y) + 2 * pad},
        .clip = vv_paint_clip(ui), .borders = {a.x, a.y, b.x, b.y}, .uv = {dash, 0, 0, 0},
        .params = {0, VV_KIND_LINE, 0, width}, .fill = vv_pack(color, ui->paint_fade)}, 0);
}

void vivid_draw_line(Vivid *ui, VividPoint a, VividPoint b, float width, VividColor color) {
    vivid_draw_dashes(ui, a, b, width, 0, color);
}

/* One path, so a translucent color doesn't double up at the joins. */
void vivid_draw_polyline(Vivid *ui, const VividPoint *points, size_t count, float width, VividColor color) {
    if (!ui || !ui->painting || !points || count < 2) return;
    if (color.a * (1 - ui->paint_fade) > 0.996f) {
        for (size_t i = 1; i < count; ++i) vivid_draw_line(ui, points[i - 1], points[i], width, color);
        return;
    }
    VividPath *path = vivid_path();
    if (!path) { ui->overflow = true; return; }
    vivid_path_move(path, points[0].x, points[0].y);
    for (size_t i = 1; i < count; ++i) vivid_path_line(path, points[i].x, points[i].y);
    vivid_draw_stroke(ui, path, (VividPoint){0, 0}, 1, width, color);
    vivid_path_free(path);
}

void vivid_draw_arc(Vivid *ui, VividPoint c, float radius, float width, float start, float sweep,
                    VividColor color) {
    if (!ui || !ui->painting || !(radius > 0) || sweep == 0) return;
    if (sweep < 0) { start += sweep; sweep = -sweep; }
    vv_instance(ui, (VvInstance){.rect = {c.x - radius - 1, c.y - radius - 1, 2 * radius + 2, 2 * radius + 2},
        .clip = vv_paint_clip(ui),
        .borders = {start * radians, fminf(sweep, 360) * radians, fminf(width, radius), radius},
        .params = {0, VV_KIND_ARC, 0, 0}, .fill = vv_pack(color, ui->paint_fade)}, 0);
}

void vivid_draw_text(Vivid *ui, VividPoint at, const VividText *text, float width, VividColor color) {
    if (!ui || !ui->painting || !text) return;
    VvText *t = vv_text(ui, text);
    if (!t) return;
    vv_text_wrap(ui, t, width > 0 ? width : -1);
    vv_text_paint(ui, t, at, width > 0 ? width : t->width, vv_paint_clip(ui), color, NULL);
}
