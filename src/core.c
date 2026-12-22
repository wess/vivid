#include "internal.h"

VividColor vivid_color(uint32_t rgb, float alpha) {
    return (VividColor){(float)((rgb >> 16) & 255) / 255, (float)((rgb >> 8) & 255) / 255,
                        (float)(rgb & 255) / 255, vv_clamp(alpha, 0, 1)};
}

VividKey vivid_key(const char *name) {
    if (!name || !*name) return 0;
    uint64_t key = UINT64_C(14695981039346656037);
    for (; *name; ++name) key = (key ^ (unsigned char)*name) * UINT64_C(1099511628211);
    return key ? key : 1;
}

Vivid *vivid_create(const VividApp *app, void *state) {
    if (!app || !app->view) return NULL;
    Vivid *ui = calloc(1, sizeof(*ui));
    if (!ui) return NULL;
    ui->app = *app;
    ui->state = state;
    if (!ui->app.nodes) ui->app.nodes = 2048;
    if (!ui->app.instances) ui->app.instances = 8192;
    if (ui->app.nodes > 65536 || ui->app.instances > 262144) {
        free(ui);
        return NULL;
    }
    ui->nodes = calloc(ui->app.nodes + 1, sizeof(*ui->nodes));
    ui->instances = calloc(ui->app.instances, sizeof(*ui->instances));
    ui->atlas = calloc(1, VV_ATLAS_BYTES);
    ui->font = vv_font_create();
    if (!ui->nodes || !ui->instances || !ui->atlas || !ui->font) {
        vivid_destroy(ui);
        return NULL;
    }
    ui->atlas_generation = 1;
    ui->atlas_revision = 1;
    ui->dirty = true;
    return ui;
}

void vivid_destroy(Vivid *ui) {
    if (!ui) return;
    vv_font_destroy(ui->font);
    free(ui->atlas);
    free(ui->instances);
    free(ui->nodes);
    free(ui);
}

static const char *save_string(Vivid *ui, const char *s) {
    if (!s) return NULL;
    size_t bytes = strlen(s) + 1;
    if (bytes > VV_STRINGS - ui->strings_used) {
        ui->overflow = true;
        return NULL;
    }
    char *dst = ui->strings + ui->strings_used;
    memcpy(dst, s, bytes);
    ui->strings_used += (unsigned)bytes;
    return dst;
}

VividId vivid_node(Vivid *ui, VividId parent, VividNode desc) {
    if (!ui || !ui->building || parent > ui->count) return UINT32_MAX;
    if (ui->count == ui->app.nodes || ui->nodes[parent].depth >= VV_DEPTH) {
        ui->overflow = true;
        return UINT32_MAX;
    }
    if (desc.action && (!desc.key || !*desc.key)) {
        ui->overflow = true;
        return UINT32_MAX;
    }
    const unsigned saved = ui->strings_used;
    VividKey key = vivid_key(desc.key);
    if ((desc.text && !(desc.text = save_string(ui, desc.text))) ||
        (desc.label && !(desc.label = save_string(ui, desc.label))) ||
        (desc.key && !(desc.key = save_string(ui, desc.key)))) {
        ui->strings_used = saved;
        return UINT32_MAX;
    }
    VividId id = ++ui->count;
    VvNode *p = &ui->nodes[parent];
    ui->nodes[id] = (VvNode){.desc = desc, .key = key, .parent = parent, .depth = p->depth + 1};
    if (p->last) ui->nodes[p->last].next = id;
    else p->first = id;
    p->last = id;
    return id;
}

VividRect vv_intersect(VividRect a, VividRect b) {
    const float x = fmaxf(a.x, b.x), y = fmaxf(a.y, b.y);
    return (VividRect){x, y, fmaxf(0, fminf(a.x + a.w, b.x + b.w) - x),
                      fmaxf(0, fminf(a.y + a.h, b.y + b.h) - y)};
}

bool vivid_focused(const Vivid *ui, const char *key) {
    return ui && ui->focus && ui->focus == vivid_key(key);
}
bool vivid_hovered(const Vivid *ui, const char *key) {
    return ui && ui->hover && ui->hover == vivid_key(key);
}
float vivid_width(const Vivid *ui) { return ui ? ui->width : 0; }
float vivid_height(const Vivid *ui) { return ui ? ui->height : 0; }
bool vivid_changed(const Vivid *ui) { return ui && (ui->dirty || ui->active); }

bool vivid_frame(Vivid *ui, float width, float height, float scale, double time) {
    if (!ui || ui->building || !isfinite(width) || !isfinite(height) || !isfinite(scale) ||
        !isfinite(time) || width < 1 || height < 1 || scale <= 0) return false;
    if (ui->frame && ui->scale != scale) vv_atlas_reset(ui);
    ui->width = width;
    ui->height = height;
    ui->scale = scale;
    ui->time = time;
    ui->frame++;
    ui->active = ui->overflow = ui->dirty = false;
    const bool cached = ui->glyph_count || ui->image_count;
    for (unsigned pass = 0; pass < 2; ++pass) {
        ui->count = ui->instance_count = ui->strings_used = 0;
        ui->nodes[0] = (VvNode){.desc = {.align = VV_STRETCH}};
        ui->building = true;
        ui->app.view(ui, ui->state);
        ui->building = false;
        vv_layout(ui);
        vv_paint(ui);
        if (pass || !cached || !ui->atlas_full) break;
        vv_atlas_reset(ui);
        ui->overflow = false;
    }
    return true;
}

float vivid_spring(Vivid *ui, VividKey key, float target, float response) {
    if (!ui || !ui->building || !key || !isfinite(target)) return target;
    VvSpring *slot = NULL;
    for (unsigned probe = 0; probe < VV_SPRINGS; ++probe) {
        VvSpring *s = &ui->springs[(key + probe) % VV_SPRINGS];
        if (s->key == key) {
            slot = s;
            break;
        }
        if (!slot && (!s->key || ui->frame - s->seen > 120)) slot = s;
        if (!s->key) break;
    }
    if (!slot) {
        ui->overflow = true;
        return target;
    }
    if (slot->key != key || ui->frame - slot->seen > 1 || response <= 0) {
        *slot = (VvSpring){key, target, 0, target, response, ui->time, ui->frame};
        return target;
    }
    if (slot->seen == ui->frame) return slot->value;
    float dt = (float)fmin(60, fmax(0, ui->time - slot->time));
    float rate = 6 / vv_clamp(slot->response, 0.01f, 10);
    float distance = slot->value - slot->target;
    float slope = slot->velocity + rate * distance;
    float decay = expf(-rate * dt);
    slot->value = slot->target + (distance + slope * dt) * decay;
    slot->velocity = (slot->velocity - rate * slope * dt) * decay;
    slot->target = target;
    slot->response = response;
    slot->time = ui->time;
    slot->seen = ui->frame;
    if (fabsf(slot->value - target) > 0.001f || fabsf(slot->velocity) > 0.01f)
        ui->active = true;
    else {
        slot->value = target;
        slot->velocity = 0;
    }
    return slot->value;
}

VividStats vivid_stats(const Vivid *ui) {
    if (!ui) return (VividStats){0};
    return (VividStats){
        .nodes = ui->count,
        .instances = ui->instance_count,
        .glyphs = ui->glyph_count,
        .atlas_bytes = VV_ATLAS_BYTES,
        .cpu_bytes = sizeof(*ui) + (ui->app.nodes + 1) * sizeof(*ui->nodes) +
                     ui->app.instances * sizeof(*ui->instances) + VV_ATLAS_BYTES,
        .overflow = ui->overflow,
    };
}
