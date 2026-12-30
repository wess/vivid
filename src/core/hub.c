#include "../internal.h"

static void hub_destroy(VvHub *hub) {
    if (!hub) return;
    vv_pool_free(hub->pool);
    VvProbe *probe = atomic_load(&hub->probe);
    if (probe) probe->close(probe);
    vv_images_free(hub);
    vv_shapes_free(hub);
    vv_bindings_free(hub);
    for (unsigned i = 0; i < hub->texture_count; ++i) {
        free(hub->textures[i].pixels);
        free(hub->textures[i].rows);
    }
    free(hub->textures);
    free(hub->shelves[0]);
    free(hub->shelves[1]);
    free(hub->sprites);
    free(hub->windows);
    free(hub->path_buffer);
    vv_fonts_destroy(hub->fonts);
    free(hub->drawn_fonts);
    free(hub->themes);
    if (hub->host->close) hub->host->close(hub->host_data);
    if (hub->restart) vv_relaunch(hub->restart);
    free(hub->restart);
    free(hub);
}

static VvHub *hub_create(void) {
    VvHub *hub = calloc(1, sizeof(*hub));
    if (!hub) return NULL;
    hub->fonts = vv_fonts_create();
    hub->host = &vv_test_host;
    hub->host_data = vv_test_create();
    hub->keep_pixels = true;
    hub->dark = true;
    hub->image_generation = 1;
    if (!hub->fonts || !hub->host_data || !vv_atlas_open(hub)) {
        hub_destroy(hub);
        return NULL;
    }
    return hub;
}

void vv_adopt(VvHub *hub, const VvHost *host, void *data) {
    if (hub->host->close) hub->host->close(hub->host_data);
    hub->host = host;
    hub->host_data = data;
}

static void wake(void *data) {
    VvHub *hub = data;
    if (hub->host->wake) hub->host->wake(hub->host_data);
}

Vivid *vv_window(VvHub *hub, const VividApp *app, void *state) {
    if (!app || !app->view) return NULL;
    if (app->nodes > VV_MAX_NODES || app->instances > VV_MAX_INSTANCES) return NULL;
    Vivid *ui = calloc(1, sizeof(*ui));
    if (!ui) return NULL;
    ui->app = *app;
    ui->state = state;
    ui->hub = hub;
    ui->serial = ++hub->opened;
    ui->scale = 1;
    ui->wake = INFINITY;
    ui->dirty = true;
    ui->pointer = (VividPoint){-1, -1};
    if (!ui->app.nodes) ui->app.nodes = VV_MAX_NODES;
    if (!ui->app.instances) ui->app.instances = VV_MAX_INSTANCES;
    ui->sender = vv_sender_create(wake, hub);
    if (!ui->sender ||
        !vv_reserve((void **)&ui->nodes, &ui->node_capacity, 1, sizeof(*ui->nodes), VV_MAX_NODES + 1) ||
        !vv_reserve((void **)&hub->windows, &hub->window_capacity, hub->window_count + 1,
                    sizeof(*hub->windows), 256)) {
        vv_sender_close(ui->sender);
        free(ui->nodes);
        free(ui);
        return NULL;
    }
    ui->nodes[0] = (VvNode){.desc = {.align = VV_STRETCH}};
    hub->windows[hub->window_count++] = ui;
    return ui;
}

Vivid *vivid_create(const VividApp *app, void *state) {
    VvHub *hub = hub_create();
    if (!hub) return NULL;
    Vivid *ui = vv_window(hub, app, state);
    if (!ui) hub_destroy(hub);
    return ui;
}

void vivid_destroy(Vivid *ui) {
    if (!ui) return;
    VvHub *hub = ui->hub;
    vv_webs_close(ui);
    vv_sender_close(ui->sender);
    vv_state_free(ui);
    vv_editors_drop(ui, ui->editor_count);
    free(ui->editors);
    for (unsigned i = 0; i < hub->window_count; ++i)
        if (hub->windows[i] == ui) {
            memmove(hub->windows + i, hub->windows + i + 1,
                    (--hub->window_count - i) * sizeof(*hub->windows));
            break;
        }
    vv_arena_free(&ui->arena);
    free(ui->marked.text);
    free(ui->places.items);
    free(ui->scopes.items);
    free(ui->scopes.text);
    free(ui->springs);
    free(ui->timers);
    free(ui->layers);
    free(ui->batches);
    free(ui->instances);
    free(ui->nodes);
    free(ui);
    if (!hub->window_count) hub_destroy(hub);
}

void vv_dirty_all(VvHub *hub) {
    for (unsigned i = 0; i < hub->window_count; ++i) hub->windows[i]->dirty = true;
}

Vivid *vv_window_after(const VvHub *hub, uint64_t *serial, uint64_t last) {
    for (unsigned i = 0; i < hub->window_count; ++i) {
        Vivid *ui = hub->windows[i];
        if (ui->serial <= *serial) continue;
        if (ui->serial > last) return NULL;
        *serial = ui->serial;
        return ui;
    }
    return NULL;
}

static bool answered(Vivid *ui, VividEvent *e) {
    if (e->kind != VV_FILES || e->action < VV_TICKET) return false;
    const VvAsked asked = ui->asked.all[(e->action - VV_TICKET) % VV_ASKED];
    ui->asked.all[(e->action - VV_TICKET) % VV_ASKED] = (VvAsked){0};
    e->action = asked.action;
    const VividId id = asked.target && !ui->building ? vv_lookup(ui, asked.target) : VV_ROOT;
    return id != VV_ROOT && id != VV_NONE && vv_deliver(ui, id, *e);
}

bool vv_app_event(Vivid *ui, VividEvent event) {
    if (answered(ui, &event)) return true;
    if (event.kind == VV_QUIT) event.value = ui->hub->restart != NULL;
    event.ui = ui;
    return vv_update(ui, event);
}

void vv_ready(Vivid *ui) {
    const unsigned action = ui->hub->launch;
    ui->hub->launch = 0;
    vv_app_event(ui, (VividEvent){.kind = VV_READY});
    vivid_invoke(ui, action);
}

bool vivid_emit(Vivid *ui, VividEvent event) { return ui && vv_app_event(ui, event); }

void vivid_keep_open(Vivid *ui) {
    if (!ui) return;
    ui->keep_open = true;
    free(ui->hub->restart);
    ui->hub->restart = NULL;
}

bool vv_close_window(Vivid *ui) {
    if (ui->asking) return false;
    ui->asking = true;
    ui->keep_open = false;
    vv_app_event(ui, (VividEvent){.kind = VV_CLOSE});
    ui->asking = false;
    return !ui->keep_open;
}

static void look(VvHub *hub) {
    uint64_t at = 0;
    const uint64_t last = hub->opened;
    vv_dirty_all(hub);
    for (Vivid *ui; (ui = vv_window_after(hub, &at, last));)
        vv_app_event(ui, (VividEvent){.kind = VV_APPEARANCE, .value = hub->dark});
}

void vv_appearance(VvHub *hub, bool dark) {
    if (hub->dark == dark) return;
    hub->dark = dark;
    look(hub);
}

bool vivid_dark(const Vivid *ui) { return ui && ui->hub->dark; }

void vv_scrollbars(VvHub *hub, bool hide) {
    if (hub->scrollbars_hide == hide) return;
    hub->scrollbars_hide = hide;
    look(hub);
}

bool vivid_scrollbars_hide(const Vivid *ui) { return ui && ui->hub->scrollbars_hide; }
