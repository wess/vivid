#include "../internal.h"

static const float slack = 4;

static bool accepts(const char *kinds, const char *kind) {
    const size_t size = strlen(kind);
    while (kinds && *kinds) {
        while (*kinds == ' ') kinds++;
        const size_t n = strcspn(kinds, " ");
        if (n == size && !memcmp(kinds, kind, n)) return true;
        kinds += n;
    }
    return false;
}

static VividId target(const Vivid *ui, float x, float y) {
    for (VividId id = vv_hit(ui, x, y); id; id = ui->nodes[id].parent)
        if (!ui->nodes[id].desc.disabled && accepts(ui->nodes[id].desc.accept, ui->drag.name)) return id;
    return 0;
}

static VividEvent event(const Vivid *ui, VividEventKind kind, float x, float y) {
    return (VividEvent){.kind = kind, .x = x, .y = y, .text = ui->drag.name, .data = ui->drag.data,
                        .source = ui->drag.source, .modifiers = ui->modifiers};
}

static void over(Vivid *ui, float x, float y) {
    const VividId id = target(ui, x, y);
    const VividKey key = id ? ui->nodes[id].key : 0, before = ui->drag.over;
    VividEvent e = event(ui, VV_DRAG_OVER, x, y);
    ui->drag.over = key;
    ui->dirty = true;
    if (before && before != key) vv_deliver(ui, vv_lookup(ui, before), e);
    e.value = 1;
    if (id) vv_deliver(ui, vv_lookup(ui, key), e);
    vv_cursor_update(ui);
}

static VividId source(const Vivid *ui) {
    for (unsigned i = 0; i < ui->press_count; ++i) {
        const VividId id = vv_lookup(ui, ui->press_path[i]);
        if (!id) continue;
        const VividNode *d = &ui->nodes[id].desc;
        if (d->editor || (d->role == VV_SLIDER && (d->action || d->handler)) ||
            (d->listen & VV_LISTEN(VV_DRAG))) return 0;
        if (d->drag && !d->disabled) return id;
    }
    return 0;
}

bool vv_drag_move(Vivid *ui, float x, float y) {
    if (!ui->drag.live) {
        if (!ui->primary_down || hypotf(x - ui->press_at.x, y - ui->press_at.y) < slack) return false;
        const VividId id = source(ui);
        if (!id) return false;
        const VividNode *d = &ui->nodes[id].desc;
        snprintf(ui->drag.name, sizeof(ui->drag.name), "%s", d->drag);
        ui->drag.kind = ui->drag.name;
        ui->drag.source = ui->nodes[id].key;
        ui->drag.over = 0;
        ui->drag.data = d->drag_data;
        ui->drag.cursor = d->drag_cursor;
        ui->drag.live = true;
        ui->armed = 0;
    }
    over(ui, x, y);
    return true;
}

bool vv_drag_end(Vivid *ui, float x, float y) {
    if (!ui->drag.live) return false;
    over(ui, x, y);
    const VividId id = vv_lookup(ui, ui->drag.over);
    const VividEvent e = event(ui, VV_DROP, x, y);
    ui->drag.live = false;
    ui->drag.over = 0;
    if (id) vv_deliver(ui, id, e);
    ui->drag.data = NULL;
    ui->dirty = true;
    vv_cursor_update(ui);
    return true;
}

const char *vivid_dragging(const Vivid *ui, VividKey *source, void **data, VividPoint *at) {
    if (!ui || !ui->drag.live) return NULL;
    if (source) *source = ui->drag.source;
    if (data) *data = ui->drag.data;
    if (at) *at = ui->pointer;
    return ui->drag.name;
}

bool vivid_drag_cursor(Vivid *ui, VividCursor cursor) {
    if (!ui || !ui->drag.live || cursor < VV_CURSOR_AUTO || cursor > VV_CURSOR_NONE) return false;
    ui->drag.cursor = cursor;
    vv_cursor_update(ui);
    return true;
}

void vivid_drag_cancel(Vivid *ui) {
    if (!ui || !ui->drag.live) return;
    const VividId id = vv_lookup(ui, ui->drag.over);
    const VividEvent e = event(ui, VV_DRAG_OVER, ui->pointer.x, ui->pointer.y);
    ui->drag.live = false;
    ui->drag.over = 0;
    ui->drag.data = NULL;
    ui->capture = 0;
    ui->dirty = true;
    if (id) vv_deliver(ui, id, e);
    vv_cursor_update(ui);
}

bool vivid_drag_files(Vivid *ui, float x, float y, bool inside) {
    if (!ui || !ui->frame) return false;
    if (!inside) {
        vivid_drag_cancel(ui);
        vivid_leave(ui);
        return false;
    }
    if (!isfinite(x) || !isfinite(y)) return false;
    ui->pointer = (VividPoint){x, y};
    ui->pointer_inside = true;
    if (!ui->drag.live) {
        snprintf(ui->drag.name, sizeof(ui->drag.name), "files");
        ui->drag.kind = ui->drag.name;
        ui->drag.source = ui->drag.over = 0;
        ui->drag.data = NULL;
        ui->drag.cursor = VV_CURSOR_AUTO;
        ui->drag.live = true;
    }
    over(ui, x, y);
    return ui->drag.over != 0;
}

bool vivid_drop_files(Vivid *ui, float x, float y, const char *paths) {
    if (!ui || !ui->frame || !paths || !*paths) return false;
    vivid_drag_files(ui, x, y, true);
    const VividId id = vv_lookup(ui, ui->drag.over);
    ui->drag.live = false;
    ui->drag.over = 0;
    ui->dirty = true;
    vv_cursor_update(ui);
    const VividEvent e = {.kind = VV_FILES, .text = paths, .x = x, .y = y};
    return id ? vv_deliver(ui, id, e) : vv_app_event(ui, e);
}
