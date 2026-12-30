#include "../internal.h"

static bool holds(const VividKey *path, unsigned count, VividKey key) {
    for (unsigned i = 0; i < count; ++i) if (path[i] == key) return true;
    return false;
}

static unsigned path_of(const Vivid *ui, VividId id, VividKey *path) {
    unsigned count = 0;
    for (; id && count < VV_PATH_KEYS; id = ui->nodes[id].parent)
        if (ui->nodes[id].key) path[count++] = ui->nodes[id].key;
    return count;
}

void vv_hover_update(Vivid *ui) {
    VividKey path[VV_PATH_KEYS], before[VV_PATH_KEYS];
    const VividId at = ui->pointer_inside && !ui->drag.live ? vv_hit(ui, ui->pointer.x, ui->pointer.y) : 0;
    unsigned count = path_of(ui, at, path);
    if (ui->capture && ui->primary_down) {
        unsigned kept = 0;
        for (unsigned i = 0; i < count; ++i)
            if (holds(ui->press_path, ui->press_count, path[i])) path[kept++] = path[i];
        count = kept;
    }
    const unsigned old = ui->hover_count;
    if (count == old && !memcmp(path, ui->hover, count * sizeof(*path))) { vv_cursor_update(ui); return; }
    memcpy(before, ui->hover, old * sizeof(*before));
    memcpy(ui->hover, path, count * sizeof(*path));
    ui->hover_count = count;
    ui->dirty = true;
    for (unsigned i = 0; i < old; ++i)
        if (!holds(path, count, before[i]))
            vv_deliver(ui, vv_lookup(ui, before[i]), (VividEvent){.kind = VV_HOVER, .value = 0});
    for (unsigned i = count; i--;)
        if (!holds(before, old, path[i]))
            vv_deliver(ui, vv_lookup(ui, path[i]), (VividEvent){.kind = VV_HOVER, .value = 1,
                       .x = ui->pointer.x, .y = ui->pointer.y});
    vv_cursor_update(ui);
}

void vv_cursor_update(Vivid *ui) {
    VividCursor cursor = VV_CURSOR_ARROW;
    VividId id = ui->capture ? vv_lookup(ui, ui->capture) : ui->pointer_inside ? vv_hit(ui,
        ui->pointer.x, ui->pointer.y) : 0;
    for (; id; id = ui->nodes[id].parent) {
        const VividNode *d = &ui->nodes[id].desc;
        if (d->cursor) { cursor = d->cursor; break; }
        if (d->disabled && d->action) { cursor = VV_CURSOR_ARROW; break; }
        if (d->role == VV_TEXTBOX || d->editor) { cursor = VV_CURSOR_TEXT; break; }
        if (d->role == VV_LINK) { cursor = VV_CURSOR_POINTER; break; }
    }
    if (ui->drag.live)
        cursor = ui->drag.cursor ? ui->drag.cursor : ui->drag.over ? VV_CURSOR_COPY : VV_CURSOR_GRABBING;
    if (cursor == ui->cursor) return;
    ui->cursor = cursor;
    if (ui->hub->host->cursor) ui->hub->host->cursor(ui->hub->host_data, ui, cursor);
}

bool vivid_key_hovered(const Vivid *ui, VividKey key) {
    return ui && key && holds(ui->hover, ui->hover_count, key);
}

bool vivid_hovered(const Vivid *ui, const char *key) { return vivid_key_hovered(ui, vivid_key(key)); }
bool vivid_key_pressed(const Vivid *ui, VividKey key) {
    return ui && key && ui->primary_down && holds(ui->press_path, ui->press_count, key) &&
           holds(ui->hover, ui->hover_count, key);
}

bool vivid_pressed(const Vivid *ui, const char *key) { return vivid_key_pressed(ui, vivid_key(key)); }
