#include "../internal.h"

Vivid *vivid_open(Vivid *ui, const VividApp *app, void *state) {
    if (!ui || !app || !app->view || !ui->hub->host->window_open) return NULL;
    return ui->hub->host->window_open(ui->hub->host_data, ui, app, state);
}

bool vivid_window(Vivid *ui, VividCommand command) {
    if (ui && ui->app.no_move && command == VV_WINDOW_DRAG) return false;
    return ui && ui->hub->host->window && ui->hub->host->window(ui->hub->host_data, ui, command);
}

VividWindowState vivid_window_state(const Vivid *ui) { return ui ? ui->shown : (VividWindowState){0}; }

static bool frame(Vivid *ui, VividRect to, bool move, bool resize) {
    if (!ui || !ui->hub->host->window_frame || !isfinite(to.x) || !isfinite(to.y) || !isfinite(to.w) ||
        !isfinite(to.h) || (resize && (to.w < 1 || to.h < 1 || to.w > 16384 || to.h > 16384))) return false;
    return ui->hub->host->window_frame(ui->hub->host_data, ui, &to, move, resize);
}

bool vivid_window_resize(Vivid *ui, float w, float h) {
    return frame(ui, (VividRect){0, 0, w, h}, false, true);
}

bool vivid_window_move(Vivid *ui, float x, float y) {
    return frame(ui, (VividRect){x, y, 0, 0}, true, false);
}

bool vivid_window_grip(Vivid *ui, unsigned edges) {
    return ui && edges && ui->hub->host->window_grip &&
        ui->hub->host->window_grip(ui->hub->host_data, ui, edges);
}

bool vivid_window_title(Vivid *ui, const char *title) {
    return ui && title && ui->hub->host->title && ui->hub->host->title(ui->hub->host_data, ui, title);
}

bool vivid_edited(Vivid *ui, bool edited) {
    if (!ui) return false;
    ui->shown.edited = edited;
    return ui->hub->host->edited && ui->hub->host->edited(ui->hub->host_data, ui, edited);
}

size_t vivid_displays(const Vivid *ui, VividDisplay *displays, size_t capacity) {
    return ui && ui->hub->host->displays ? ui->hub->host->displays(ui->hub->host_data, displays, capacity) :
        0;
}

bool vivid_window_display(const Vivid *ui, VividDisplay *display) {
    return ui && display && ui->hub->host->window_display && ui->hub->host->window_display(ui->hub->host_data,
        ui, display);
}

void vv_display_id(char out[40], const char *name) {
    const size_t bytes = strlen(name);
    const uint64_t a = vv_hash(1, name, bytes), b = vv_hash(2, name, bytes);
    if (!bytes) { *out = 0; return; }
    snprintf(out, 40, "%08X-%04X-8%03X-%04X-%012llX", (unsigned)(a >> 32), (unsigned)(a >> 16 & 0xffff),
        (unsigned)(a & 0xfff), (unsigned)(b >> 48 & 0x3fff) | 0x8000,
        (unsigned long long)(b & 0xffffffffffff));
}

size_t vivid_windows(const Vivid *ui, Vivid **windows, size_t capacity) {
    if (!ui || !ui->hub->host->windows) return 0;
    return ui->hub->host->windows(ui->hub->host_data, windows, windows ? capacity : 0);
}

Vivid *vivid_window_active(const Vivid *ui) {
    if (!ui) return NULL;
    const VvHub *hub = ui->hub;
    if (hub->host->window_active) return hub->host->window_active(hub->host_data);
    for (unsigned i = 0; i < hub->window_count; ++i)
        if (hub->windows[i]->shown.active && !hub->windows[i]->shown.hidden) return hub->windows[i];
    return NULL;
}

/* A longer or broken name could end the connection to a Wayland compositor. */
static bool named(const char *id) {
    const char *p = id;
    while (*p && p - id < 256) {
        const char *from = p;
        const uint32_t c = vv_utf8(&p);
        if (c < ' ' || c == 127 || (c == 0xfffd && strncmp(from, "\xef\xbf\xbd", 3))) return false;
    }
    return p > id && p - id < 256;
}

bool vivid_window_app_id(Vivid *ui, const char *id) {
    return ui && id && ui->hub->host->window_app_id && named(id) &&
        ui->hub->host->window_app_id(ui->hub->host_data, ui, id);
}

VividDecorations vivid_window_decorations(const Vivid *ui) {
    VividDecorations d = {.minimize = true, .maximize = true, .fullscreen = true};
    if (!ui) return d;
    d.menu = ui->hub->host->window_menu != NULL;
#if defined(__APPLE__)
    d.own = ui->app.frame == VV_FRAME_NONE;
#else
    d.own = ui->app.frame != VV_FRAME_SYSTEM;
#endif
    if (ui->hub->host->window_decorations) ui->hub->host->window_decorations(ui->hub->host_data, ui, &d);
    return d;
}

static bool apply(Vivid *ui, bool (*change)(void *host, Vivid *ui), VividApp old) {
    if (change && change(ui->hub->host_data, ui)) return ui->dirty = true;
    ui->app = old;
    return false;
}

bool vivid_window_decorate(Vivid *ui, VividFrame frame) {
    if (!ui || (unsigned)frame > VV_FRAME_NONE) return false;
    const VividApp old = ui->app;
    ui->app.frame = frame;
    return apply(ui, ui->hub->host->window_decorate, old);
}

bool vivid_window_inset(Vivid *ui, float points) {
    return ui && points >= 0 && points <= 256 && ui->hub->host->window_inset &&
           ui->hub->host->window_inset(ui->hub->host_data, ui, roundf(points));
}

bool vivid_window_menu(Vivid *ui, float x, float y) {
    return ui && isfinite(x) && isfinite(y) && ui->hub->host->window_menu &&
           ui->hub->host->window_menu(ui->hub->host_data, ui, (VividPoint){x, y});
}

bool vivid_window_backdrop(Vivid *ui, VividBackdrop backdrop, VividColor clear) {
    if (!ui || (unsigned)backdrop > VV_BACKDROP_BLURRED) return false;
    const VividApp old = ui->app;
    ui->app.backdrop = backdrop;
    ui->app.clear = clear;
    return apply(ui, ui->hub->host->window_backdrop, old);
}

VividNative vivid_window_native(const Vivid *ui) {
    VividNative native = {0};
    if (!ui || !ui->hub->host->window_native || !ui->hub->host->window_native(ui->hub->host_data, ui,
        &native))
        native = (VividNative){0};
    native.compositor = native.kind == VV_NATIVE_WAYLAND ? "Wayland" :
        native.kind == VV_NATIVE_X11 ? "X11" : "";
    return native;
}

size_t vivid_window_tabs(Vivid *ui, VividWindowTab *tabs, size_t capacity) {
    return ui && ui->hub->host->window_tabs ? ui->hub->host->window_tabs(ui->hub->host_data, ui, tabs,
        tabs ? capacity : 0) : 0;
}

bool vivid_window_tab_group(Vivid *ui, const char *name) {
    return ui && ui->hub->host->window_tab_group && ui->hub->host->window_tab_group(ui->hub->host_data, ui,
        name);
}
