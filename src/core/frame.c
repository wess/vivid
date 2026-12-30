#include "../internal.h"

float vivid_width(const Vivid *ui) { return ui ? ui->width : 0; }
float vivid_height(const Vivid *ui) { return ui ? ui->height : 0; }
float vivid_scale(const Vivid *ui) { return ui ? ui->scale : 1; }
double vivid_time(const Vivid *ui) { return ui ? ui->time : 0; }
double vv_clock(const Vivid *ui) { return ui->hub->host == &vv_test_host ? ui->time : vv_now(); }
bool vivid_changed(const Vivid *ui) { return ui && (ui->dirty || ui->active); }
bool vivid_reduced_motion(const Vivid *ui) { return ui && ui->hub->reduced_motion; }

void vivid_animate(Vivid *ui) { if (ui) ui->active = true; }
void vivid_animate_at(Vivid *ui, double time) {
    if (ui && isfinite(time)) ui->wake = fmin(ui->wake, time);
}

double vivid_deadline(const Vivid *ui) {
    if (!ui) return INFINITY;
    const double chord = ui->waiting.count ? ui->waiting.since + 1 : INFINITY;
    return fmin(fmin(ui->wake, chord), vv_timers_next(ui));
}

static void relieve(Vivid *ui) {
    enum { MOST = 4 * 1024 * 1024 };
    if (!ui->frame || vv_arena_used(&ui->arena) < ui->arena_built + MOST) return;
    vivid_frame(ui, ui->width, ui->height, ui->scale, ui->time);
    ui->dirty = true;
}

bool vivid_poll(Vivid *ui, double time) {
    if (!ui || vv_busy(ui) || !isfinite(time)) return false;
    if (ui->hub->host == &vv_test_host) ui->time = fmax(ui->time, time);
    vv_messages(ui);
    vv_orphan(ui);
    vv_webs_poll(ui);
    vv_timers(ui, time);
    vv_chord_poll(ui, time);
    if (time >= ui->wake) { ui->wake = INFINITY; ui->dirty = true; }
    relieve(ui);
    return vivid_changed(ui);
}

static void build(Vivid *ui) {
    const unsigned held = ui->editor_count;
    vv_shapes_sweep(ui);
    vv_arena_reset(&ui->arena);
    ui->gifts = NULL;
    ui->theme = NULL;
    ui->late = ui->latest = NULL;
    ui->count = ui->layer_count = ui->scoped = 0;
    ui->listens = ui->captures = 0;
    memset(&ui->nodes[0], 0, sizeof(ui->nodes[0]));
    ui->nodes[0].desc.align = VV_STRETCH;
    ui->nodes[0].narrow = -1;
    ui->building = true;
    ui->app.view(ui, ui->state);
    ui->theme = NULL;
    VvProbe *probe = atomic_load_explicit(&ui->hub->probe, memory_order_relaxed);
    if (probe) probe->view(probe, ui);
    vv_tooltip(ui);
    ui->building = false;
    vv_editors_drop(ui, held);
}

bool vivid_frame(Vivid *ui, float width, float height, float scale, double time) {
    if (!ui) return false;
    if (vv_busy(ui)) { ui->dirty = true; return false; }
    if (!isfinite(width) || !isfinite(height) || !isfinite(scale) ||
        !isfinite(time) || width < 1 || height < 1 || scale <= 0 || scale > 16) return false;
    const double started = vv_now();
    if (!ui->hub->frame) ui->hub->frame = 1;
    vv_images_trim(ui->hub);
    const bool resized = ui->frame && (ui->width != width || ui->height != height);
    ui->width = width;
    ui->height = height;
    ui->scale = scale;
    ui->time = time;
    ui->frame++;
    ui->hub->frame++;
    ui->active = ui->overflow = ui->dirty = ui->outdated = false;
    ui->wake = INFINITY;
    ui->loading = 0;
    if (resized) {
        vv_app_event(ui, (VividEvent){.kind = VV_RESIZE, .x = width, .y = height});
        ui->dirty = false;
    }
    build(ui);
    vv_layout(ui);
    vv_places_build(ui);
    ui->settling = true;
    vv_input_settle(ui);
    vv_paint(ui);
    ui->settling = false;
    vv_state_sweep(ui);
    vv_webs_settle(ui);
    ui->arena_built = vv_arena_used(&ui->arena);
    vv_late(ui);
    ui->build_time = vv_now() - started;
    if (ui->overflow && !ui->warned && ui->hub->host != &vv_test_host) {
        ui->warned = true;
        fputs("Vivid: a window reached a limit and left something out. See vivid_stats.\n", stderr);
    }
    VvProbe *probe = atomic_load_explicit(&ui->hub->probe, memory_order_relaxed);
    if (probe) probe->frame(probe, ui);
    return true;
}

bool vivid_rect(const Vivid *ui, VividKey key, VividRect *rect) {
    const VvPlace *place = ui ? vv_place(&ui->places, key) : NULL;
    if (place && rect) *rect = place->rect;
    return place != NULL;
}

VividStats vivid_stats(const Vivid *ui) {
    if (!ui) return (VividStats){0};
    const VvHub *hub = ui->hub;
    size_t atlas = 0, bytes = sizeof(*ui) + sizeof(*hub);
    for (unsigned i = 0; i < hub->texture_count; ++i) {
        const VvTexture *t = &hub->textures[i];
        const size_t size = t->pixels ? (size_t)t->width * t->height * t->channels : 0;
        if (i < VV_FIRST_IMAGE) atlas += size;
        bytes += size + (t->rows ? t->height * sizeof(*t->rows) : 0);
    }
    bytes += ui->node_capacity * sizeof(*ui->nodes) + ui->instance_capacity * sizeof(*ui->instances) +
             ui->batch_capacity * sizeof(*ui->batches) + ui->layer_capacity * sizeof(*ui->layers) +
             ui->arena.held + ui->places.capacity * sizeof(*ui->places.items) +
             ui->state_capacity * sizeof(*ui->states) + ui->spring_capacity * sizeof(*ui->springs) +
             hub->sprite_capacity * sizeof(*hub->sprites) + hub->shape_bytes +
             hub->shape_capacity * sizeof(*hub->shapes) +
             hub->picture_capacity * sizeof(*hub->pictures);
    for (unsigned i = 0; i < ui->state_capacity; ++i)
        if (ui->states[i].key) bytes += ui->states[i].bytes;
    unsigned images = 0;
    for (unsigned i = 0; i < hub->picture_count; ++i) images += hub->pictures[i].width > 0;
    return (VividStats){
        .nodes = ui->count, .instances = ui->instance_count, .glyphs = hub->sprite_count,
        .atlas_bytes = (unsigned)atlas, .cpu_bytes = bytes, .overflow = ui->overflow,
        .layers = ui->layer_count, .batches = ui->batch_count, .images = images,
        .shapes = hub->shape_count, .states = ui->state_count, .frames = ui->frame,
        .build_time = ui->build_time,
    };
}
