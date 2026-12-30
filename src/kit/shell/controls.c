#include "../kit.h"
#include <vivid/kit/shell.h>

bool vivid_windowcontrols_needed(const Vivid *ui) {
    if (!ui || ui->app.kind == VV_WINDOW_POPUP) return false;
#ifdef __APPLE__
    return ui->app.frame == VV_FRAME_NONE;
#else
    return ui->app.frame != VV_FRAME_SYSTEM;
#endif
}

static bool command(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind != VV_PRESS) return false;
    vivid_window(ui, *(const VividCommand *)context);
    return true;
}

typedef struct { const char *icon, *label; VividCommand command; VividArea area; } Control;

static void button(Vivid *ui, VividId row, VividKey owner, Control c, float width, bool active) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = vivid_indexkey(owner, (uint64_t)c.area);
    const bool closes = c.area == VV_AREA_CLOSE, hot = vivid_key_hovered(ui, key),
        down = vivid_key_pressed(ui, key);
    const VividColor fill = !hot ? (VividColor){0} : closes ? VV_COLOR(down ? 0xb3261e : 0xc42b1c) :
        vivid_alpha(t->text, down ? 0.18f : 0.12f);
    const VividColor ink = hot ? closes ? VV_COLOR(0xffffff) : t->text : vivid_alpha(t->text,
        active ? 0.75f : 0.4f);
    const VividId id = VV_NODE(ui, row, .role = VV_BUTTON, .id = key, .label = c.label, .width = width,
        .height = VV_FILL, .rigid = true, .fill = fill, .align = VV_CENTER, .justify = VV_CENTER,
        .area = c.area, .cursor = VV_CURSOR_ARROW, .focusable = true, .tab_index = VV_KEEP_FOCUS,
        .no_ring = true, .handler = command, .context = vivid_copy(ui, &c.command, sizeof(c.command)));
    vv_icon(ui, id, c.icon, 14, ink);
}

VividId vivid_windowcontrols(Vivid *ui, VividId parent, VividWindowControls p) {
    const VividKey key = VV_KEYED(ui, parent, p, "windowcontrols");
    const VividWindowState window = vivid_window_state(ui);
    const float width = p.button > 0 ? p.button : 46;
    const bool active = window.active || !window.frame.w;
    VividNode n = {.id = key, .flow = VV_ROW, .height = 28, .align = VV_STRETCH, .rigid = true};
    VV_PLACE(n, p);
    const VividId row = vivid_node(ui, parent, n);
    if (!p.no_minimize && !ui->app.no_minimize)
        button(ui, row, key, (Control){"minus", "Minimize", VV_WINDOW_MINIMIZE, VV_AREA_MINIMIZE}, width,
            active);
    if (!p.no_zoom && !ui->app.fixed_size)
        button(ui, row, key, window.fullscreen ? (Control){"minimize-2", "Leave full screen",
            VV_WINDOW_FULLSCREEN, VV_AREA_ZOOM} : window.maximized ? (Control){"copy", "Restore",
            VV_WINDOW_ZOOM, VV_AREA_ZOOM} : (Control){"square", "Maximize", VV_WINDOW_ZOOM, VV_AREA_ZOOM},
            width, active);
    button(ui, row, key, (Control){"x", "Close", VV_WINDOW_CLOSE, VV_AREA_CLOSE}, width, active);
    return row;
}
