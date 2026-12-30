#include "../kit.h"
#include <vivid/kit/shell.h>

/* Room for the traffic lights, which macOS keeps with a hidden frame. */
static float inset(const Vivid *ui) {
#ifdef __APPLE__
    return ui->app.frame == VV_FRAME_HIDDEN && ui->app.kind != VV_WINDOW_POPUP &&
        !vivid_window_state(ui).fullscreen ? 88 : 0;
#else
    (void)ui;
    return 0;
#endif
}

VividId vivid_titlebar(Vivid *ui, VividId parent, VividTitleBar p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, "titlebar");
    const VividWindowState window = vivid_window_state(ui);
    const float gap = vv_space(t, p.gap, VV_XS), left = inset(ui);
    VividNode n = {.id = key, .flow = VV_ROW, .width = VV_FILL, .height = 36, .align = VV_STRETCH,
        .rigid = true, .area = VV_AREA_DRAG, .fill = vv_or(p.fill, t->surface), .outline = t->border,
        .borders = {0, 0, !p.no_border, 0}};
    VV_PLACE(n, p);
    const VividId bar = vivid_node(ui, parent, n);
    const VividId content = VV_NODE(ui, bar, .flow = VV_ROW, .width = VV_FILL, .align = VV_CENTER, .gap = gap,
        .pad = {0, gap, 0, left > 0 ? left : 12});
    if (p.title) {
        VividNode title = vv_line(t, p.title, t->text_size[1], window.active ||
            !window.frame.w ? t->text : t->dimmed);
        title.role = VV_HEADING;
        title.weight = 600;
        title.ellipsis = true;
        vivid_node(ui, content, title);
    }
    if (!p.no_controls && vivid_windowcontrols_needed(ui))
        vivid_windowcontrols(ui, bar, (VividWindowControls){.id = vivid_subkey(key, "controls"),
            .height = VV_FILL});
    return content;
}
