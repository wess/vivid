#include "internal.h"

void vv_instance(Vivid *ui, VvInstance instance) {
    const float blur = instance.shape[2];
    VividRect bounds = {instance.rect.x - blur, instance.rect.y - blur,
                        instance.rect.w + 2 * blur, instance.rect.h + 2 * blur};
    VividRect r = vv_intersect(bounds, instance.clip);
    if (r.w <= 0 || r.h <= 0) return;
    if (ui->instance_count == ui->app.instances) { ui->overflow = true; return; }
    ui->instances[ui->instance_count++] = instance;
}

static void paint(Vivid *ui, VividId id, VividRect clip) {
    const VvNode *n = &ui->nodes[id];
    const VividNode d = n->desc;
    VividRect r = n->rect;
    if (r.w > 0 && r.h > 0) {
        if (d.shadow > 0 && d.shade.a > 0) {
            VividRect shadow = r;
            shadow.y += d.shadow * 0.35f;
            vv_instance(ui, (VvInstance){.rect = shadow, .clip = clip, .top = d.shade,
                                          .bottom = d.shade, .shape = {d.radius, 0, d.shadow, 0}});
        }
        VividColor outline = d.outline;
        float border = d.border;
        if (n->key && ui->focus == n->key && !d.disabled) {
            outline = VV_COLOR(0x82d6bb);
            border = fmaxf(border, 1.5f);
        }
        if (d.fill.a > 0 || (d.use_gradient && d.gradient.a > 0) || (border && outline.a > 0)) {
            vv_instance(ui, (VvInstance){.rect = r, .clip = clip, .top = d.fill,
                         .bottom = d.use_gradient ? d.gradient : d.fill, .stroke = outline,
                         .shape = {d.radius, border, 0, 0}});
        }
        if (d.image.index && d.image.index <= ui->image_count &&
            d.image.generation == ui->atlas_generation) {
            const VividColor white = {1, 1, 1, 1};
            vv_instance(ui, (VvInstance){.rect = r, .clip = clip, .top = white, .bottom = white,
                         .shape = {d.radius, 0, 0, 1}, .uv = ui->images[d.image.index - 1].uv});
        }
        if (d.text && d.ink.a > 0 && n->clip.w > 0 && n->clip.h > 0) vv_text_paint(ui, n);
    }
    const VividRect children = d.clip || d.role == VV_SCROLL ? n->clip : clip;
    if (children.w > 0 && children.h > 0)
        for (VividId child = n->first; child; child = ui->nodes[child].next)
            paint(ui, child, children);
}

void vv_paint(Vivid *ui) {
    paint(ui, VV_ROOT, (VividRect){0, 0, ui->width, ui->height});
}
