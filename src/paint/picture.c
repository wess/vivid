#include "../internal.h"

static void swap(float *a, float *b) { const float t = *a; *a = *b; *b = t; }

static float factor(float v) { return v == 0 || !isfinite(v) ? 1 : vv_clamp(v, -1e4f, 1e4f); }

static void zoom(VvInstance *in, VividPoint by) {
    const float x = factor(by.x), y = factor(by.y);
    const float w = in->rect.w * fabsf(x), h = in->rect.h * fabsf(y), round = fminf(fabsf(x), fabsf(y));
    in->rect = (VividRect){in->rect.x + (in->rect.w - w) / 2, in->rect.y + (in->rect.h - h) / 2, w, h};
    float *c = in->corners;
    for (unsigned i = 0; i < 4; ++i) c[i] *= round;
    if (x < 0) { in->uv[0] += in->uv[2]; in->uv[2] = -in->uv[2]; swap(&c[0], &c[1]); swap(&c[3], &c[2]); }
    if (y < 0) { in->uv[1] += in->uv[3]; in->uv[3] = -in->uv[3]; swap(&c[0], &c[3]); swap(&c[1], &c[2]); }
}

void vv_picture_draw(Vivid *ui, VvPicture *p, VividRect to, VividRect clip, const VividImageStyle *s) {
    if (!p || !vv_picture_place(ui, p)) return;
    p->seen = ui->hub->frame;
    const VividRect all = {0, 0, (float)p->width, (float)p->height};
    const VividRect from = s->source.w > 0 && s->source.h > 0 ? vv_intersect(s->source, all) : all;
    if (from.w <= 0 || from.h <= 0) return;
    VvInstance in = {.rect = to, .clip = clip, .uv = {p->uv.x + from.x, p->uv.y + from.y, from.w, from.h},
        .corners = {s->radius + s->corners.top_left, s->radius + s->corners.top_right,
                    s->radius + s->corners.bottom_right, s->radius + s->corners.bottom_left},
        .params = {0, p->mask ? VV_KIND_MASK : VV_KIND_IMAGE, s->turn * 3.14159265f / 180,
                   p->mask ? 0 : s->tint ? 2 : s->gray ? 1 : 0},
        .fill = vv_pack(s->ink, 1 - (1 - ui->paint_fade) * (1 - vv_clamp(s->fade, 0, 1)))};
    if (s->zoom.x != 0 || s->zoom.y != 0) zoom(&in, s->zoom);
    vv_instance(ui, in, p->mask ? 0 : p->slot);
}

void vivid_draw_picture(Vivid *ui, VividRect rect, VividImage image, VividImageStyle style) {
    if (!ui || !ui->painting) return;
    VvPicture *p = vv_picture(ui, image);
    if (!p) return;
    if (!p->mask && !style.tint) style.ink = (VividColor){1, 1, 1, 1};
    if (!isfinite(style.turn)) style.turn = 0;
    vv_picture_draw(ui, p, rect, vv_paint_clip(ui), &style);
}

void vivid_draw_image(Vivid *ui, VividRect rect, VividImage image, VividRect source, float radius,
                      float alpha) {
    if (!ui || !ui->painting) return;
    vv_picture_draw(ui, vv_picture(ui, image), rect, vv_paint_clip(ui),
                    &(VividImageStyle){.source = source, .radius = radius, .ink = {1, 1, 1, alpha}});
}
