#include "../kit.h"
#include <vivid/kit/shell.h>

typedef struct { unsigned edges; VividCursor cursor; } Zone;

static bool grip(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind != VV_POINTER_DOWN || e->button != VV_PRIMARY) return false;
    return vivid_window_grip(ui, *(const unsigned *)context);
}

VividId vivid_resizehandles(Vivid *ui, VividId parent, VividResizeHandles p) {
    static const Zone zones[] = {
        {VV_EDGE_TOP, VV_CURSOR_NORTHSOUTH}, {VV_EDGE_BOTTOM, VV_CURSOR_NORTHSOUTH},
        {VV_EDGE_LEFT, VV_CURSOR_EASTWEST}, {VV_EDGE_RIGHT, VV_CURSOR_EASTWEST},
        {VV_EDGE_TOP | VV_EDGE_LEFT, VV_CURSOR_NWSE}, {VV_EDGE_TOP | VV_EDGE_RIGHT, VV_CURSOR_NESW},
        {VV_EDGE_BOTTOM | VV_EDGE_LEFT, VV_CURSOR_NESW}, {VV_EDGE_BOTTOM | VV_EDGE_RIGHT, VV_CURSOR_NWSE},
    };
    const VividWindowState window = vivid_window_state(ui);
    if (ui->app.frame != VV_FRAME_NONE || ui->app.fixed_size || !ui->hub->host->window_grip ||
        window.maximized || window.fullscreen)
        return VV_NONE;
    const VividKey key = VV_KEYED(ui, parent, p, "resizehandles");
    const float edge = p.edge > 0 ? p.edge : 6, corner = p.corner > 0 ? p.corner : 12;
    for (unsigned i = 0; i < sizeof(zones) / sizeof(*zones); ++i) {
        const unsigned at = zones[i].edges;
        const bool across = at & (VV_EDGE_LEFT | VV_EDGE_RIGHT), down = at & (VV_EDGE_TOP | VV_EDGE_BOTTOM),
            both = across && down;
        VividNode n = {.id = vivid_indexkey(key, at), .absolute = true, .rigid = true,
            .cursor = zones[i].cursor, .hit = VV_HIT_BLOCK, .x_fraction = at & VV_EDGE_RIGHT ? 1 : 0,
            .y_fraction = at & VV_EDGE_BOTTOM ? 1 : 0, .handler = grip,
            .context = vivid_copy(ui, &at, sizeof(at))};
        if (across) n.width = both ? corner : edge; else n.width_fraction = 1;
        if (down) n.height = both ? corner : edge; else n.height_fraction = 1;
        vivid_node(ui, parent, n);
    }
    return VV_NONE;
}
