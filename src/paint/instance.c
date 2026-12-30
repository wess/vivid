#include "../internal.h"

static uint32_t byte(float v) { return (uint32_t)(vv_clamp(v, 0, 1) * 255 + 0.5f); }

uint32_t vv_pack(VividColor c, float fade) {
    return byte(c.r) | byte(c.g) << 8 | byte(c.b) << 16 | byte(c.a * (1 - fade)) << 24;
}

VvInstance *vv_instance_add(Vivid *ui, uint32_t texture) {
    if (ui->instance_count >= ui->app.instances ||
        (ui->instance_count == ui->instance_capacity &&
         !vv_reserve((void **)&ui->instances, &ui->instance_capacity, (size_t)ui->instance_count + 1,
                     sizeof(*ui->instances), VV_MAX_INSTANCES))) { ui->overflow = true; return NULL; }
    VvBatch *batch = ui->batch_count ? &ui->batches[ui->batch_count - 1] : NULL;
    if (!batch || (texture && batch->texture && batch->texture != texture)) {
        if (!vv_reserve((void **)&ui->batches, &ui->batch_capacity, (size_t)ui->batch_count + 1,
                        sizeof(*ui->batches), VV_MAX_INSTANCES)) { ui->overflow = true; return NULL; }
        batch = &ui->batches[ui->batch_count++];
        *batch = (VvBatch){ui->instance_count, 0, texture};
    }
    if (texture) batch->texture = texture;
    batch->count++;
    return &ui->instances[ui->instance_count++];
}

void vv_instance(Vivid *ui, VvInstance in, uint32_t texture) {
    const float blur = in.params[0], reach = in.params[2] != 0 ? (in.rect.w + in.rect.h) / 2 : 0;
    const VividRect bounds = {in.rect.x - blur - reach, in.rect.y - blur - reach,
                              in.rect.w + 2 * (blur + reach), in.rect.h + 2 * (blur + reach)};
    const VividRect seen = vv_intersect(bounds, in.clip);
    if (!(seen.w > 0) || !(seen.h > 0)) return;
    VvInstance *out = vv_instance_add(ui, texture);
    if (out) *out = in;
}
