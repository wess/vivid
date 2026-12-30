#define _GNU_SOURCE
#if defined(__linux__) && defined(VV_WAYLAND)
#include "wayland.h"

#include <sys/mman.h>
#include <unistd.h>

enum { MINIMIZE = 1, ZOOM, CLOSE, BUTTON = 40 };

bool way_bar_shown(const WayWindow *w) { return w->bar.surface && !w->now.fullscreen; }

static VividColor ink(const Vivid *ui, bool active) {
    return vivid_alpha(vivid_dark(ui) ? VV_COLOR(0xf0f0f2) : VV_COLOR(0x242428), active ? 1 : 0.5f);
}

static void icon(Vivid *ui, VividRect r, void *context) {
    const intptr_t kind = (intptr_t)context;
    const WayWindow *w = ui->state;
    const VividColor c = ink(ui, w->base.ui->shown.active);
    const float x = r.x + r.w / 2, y = r.y + r.h / 2, s = 4.5f;
    if (kind == MINIMIZE) vivid_draw_line(ui, (VividPoint){x - s, y}, (VividPoint){x + s, y}, 1.2f, c);
    else if (kind == ZOOM) {
        const float side = w->now.maximized ? s - 1 : s;
        vivid_draw_quad(ui, (VividQuad){.rect = {x - side, y - side, side * 2, side * 2},
            .outline = c, .border = 1.2f});
    } else {
        vivid_draw_line(ui, (VividPoint){x - s, y - s}, (VividPoint){x + s, y + s}, 1.2f, c);
        vivid_draw_line(ui, (VividPoint){x - s, y + s}, (VividPoint){x + s, y - s}, 1.2f, c);
    }
}

static void button(Vivid *ui, VividId row, const char *key, const char *label, unsigned action) {
    const bool hot = vivid_hovered(ui, key);
    VV_NODE(ui, row, .role = VV_BUTTON, .key = key, .label = label, .action = action, .width = BUTTON,
        .height = WAY_BAR, .fill = hot ? vivid_alpha(ink(ui, true), 0.15f) : (VividColor){0}, .paint = icon,
        .paint_context = (void *)(intptr_t)action, .tab_index = -1, .no_ring = true);
}

static void view(Vivid *ui, const void *state) {
    const WayWindow *w = state;
    const VividApp *a = &w->base.ui->app;
    const bool minimize = !a->no_minimize && !(w->base.lacks & LINUX_MINIMIZE), zoom = !a->fixed_size &&
        !(w->base.lacks & LINUX_MAXIMIZE);
    const unsigned count = 1u + minimize + zoom;
    const VividId row = VV_NODE(ui, VV_ROOT, .flow = VV_ROW, .width = VV_FILL, .height = VV_FILL,
        .align = VV_CENTER, .area = VV_AREA_DRAG, .fill = ui->app.clear);
    VV_NODE(ui, row, .width = (float)(count * BUTTON), .rigid = true);
    VV_TEXT(ui, row, w->title, .width = VV_FILL, .text_align = VV_TEXT_CENTER, .ellipsis = true,
        .max_lines = 1, .font_size = 13, .bold = true, .ink = ink(ui, w->base.ui->shown.active));
    if (minimize) button(ui, row, "minimize", "Minimize", MINIMIZE);
    if (zoom) button(ui, row, "zoom", "Maximize", ZOOM);
    button(ui, row, "close", "Close", CLOSE);
}

static bool update(void *state, VividEvent e) {
    WayWindow *w = state;
    if (e.kind == VV_PRESS) w->bar.action = e.action;
    return e.kind == VV_PRESS;
}

/* Hiding the window frees the title bar, so a button acts after its event is over. */
static void act(WayWindow *w) {
    const unsigned action = w->bar.action;
    w->bar.action = 0;
    if (!action || w->base.closed) return;
    if (action == CLOSE) linux_ask(&w->base);
    else way_window_command(&w->base, action == ZOOM ? VV_WINDOW_ZOOM : VV_WINDOW_MINIMIZE);
}

bool way_bar_open(WayWindow *w) {
    Way *x = way_of(w);
    WayBar *b = &w->bar;
    if (!x->subcompositor || !x->shm || b->surface) return b->surface != NULL;
    const VividApp desc = {.view = view, .update = update};
    b->ui = vv_window(w->base.app->hub, &desc, w);
    b->surface = b->ui ? wl_compositor_create_surface(x->compositor) : NULL;
    b->sub = b->surface ? wl_subcompositor_get_subsurface(x->subcompositor, b->surface, w->surface) : NULL;
    if (!b->sub) { way_bar_close(w); return false; }
    wl_subsurface_set_position(b->sub, 0, -WAY_BAR);
    if (x->viewporter) b->viewport = wp_viewporter_get_viewport(x->viewporter, b->surface);
    return true;
}

void way_bar_close(WayWindow *w) {
    WayBar *b = &w->bar;
    if (way_of(w)->pointer.over == w && way_of(w)->pointer.bar) way_of(w)->pointer.over = NULL;
    if (b->viewport) wp_viewport_destroy(b->viewport);
    if (b->sub) wl_subsurface_destroy(b->sub);
    if (b->surface) wl_surface_destroy(b->surface);
    for (unsigned i = 0; i < 4; ++i) if (b->buffers[i]) wl_buffer_destroy(b->buffers[i]);
    vivid_destroy(b->ui);
    *b = (WayBar){0};
}

static void released(void *data, struct wl_buffer *buffer) {
    WayBar *b = data;
    for (unsigned i = 0; i < 4; ++i) if (b->buffers[i] == buffer) b->buffers[i] = NULL;
    wl_buffer_destroy(buffer);
}

static const struct wl_buffer_listener buffer_listener = {.release = released};

static struct wl_buffer *paint(WayWindow *w, unsigned width, unsigned height) {
    const size_t stride = (size_t)width * 4, bytes = stride * height;
    const int fd = memfd_create("vividbar", MFD_CLOEXEC);
    uint8_t *pixels = fd >= 0 && !ftruncate(fd, (off_t)bytes) ? mmap(NULL, bytes, PROT_READ | PROT_WRITE,
        MAP_SHARED, fd, 0) : MAP_FAILED;
    struct wl_buffer *buffer = NULL;
    if (pixels != MAP_FAILED) {
        vv_raster(w->bar.ui, pixels, width, height);
        for (size_t i = 0; i < bytes; i += 4) {
            const uint32_t argb = 0xff000000u | (uint32_t)pixels[i] << 16 |
                (uint32_t)pixels[i + 1] << 8 | pixels[i + 2];
            memcpy(pixels + i, &argb, 4);
        }
        struct wl_shm_pool *pool = wl_shm_create_pool(way_of(w)->shm, fd, (int32_t)bytes);
        if (pool) {
            buffer = wl_shm_pool_create_buffer(pool, 0, (int32_t)width, (int32_t)height, (int32_t)stride,
                WL_SHM_FORMAT_ARGB8888);
            wl_shm_pool_destroy(pool);
        }
        munmap(pixels, bytes);
    }
    if (fd >= 0) close(fd);
    return buffer;
}

void way_bar_draw(WayWindow *w) {
    WayBar *b = &w->bar;
    const float scale = w->base.scale;
    const bool active = w->base.ui->shown.active;
    if (!b->surface || !w->configured) return;
    if (!way_bar_shown(w)) {
        if (b->w > 0) { wl_surface_attach(b->surface, NULL, 0, 0); wl_surface_commit(b->surface); }
        b->w = 0;
        return;
    }
    const bool same = b->w == w->w && b->scale == scale && b->active == active &&
        b->maximized == w->now.maximized;
    if (same && !vivid_changed(b->ui)) return;
    unsigned slot = 0;
    while (slot < 4 && b->buffers[slot]) slot++;
    if (slot == 4) return;
    b->ui->app.clear = vivid_dark(b->ui) ? VV_COLOR(0x2b2b2f) : VV_COLOR(0xe4e4e7);
    if (!vivid_frame(b->ui, w->w, WAY_BAR, scale, vv_now())) return;
    const unsigned width = (unsigned)roundf(w->w * scale), height = (unsigned)roundf(WAY_BAR * scale);
    struct wl_buffer *buffer = paint(w, width, height);
    if (!buffer) return;
    b->buffers[slot] = buffer;
    wl_buffer_add_listener(buffer, &buffer_listener, b);
    if (b->viewport) wp_viewport_set_destination(b->viewport, (int)w->w, WAY_BAR);
    else wl_surface_set_buffer_scale(b->surface, (int)scale);
    wl_surface_attach(b->surface, buffer, 0, 0);
    wl_surface_damage(b->surface, 0, 0, (int)w->w, WAY_BAR);
    wl_surface_commit(b->surface);
    b->w = w->w;
    b->scale = scale;
    b->active = active;
    b->maximized = w->now.maximized;
    if (!vivid_changed(w->base.ui)) wl_surface_commit(w->surface);
}

void way_bar_left(WayWindow *w) {
    w->base.held = false;
    w->base.edges = 0;
    if (w->bar.ui) vivid_leave(w->bar.ui);
}

static unsigned edges(const WayWindow *w, float x, float y) {
    if (!linux_resizable(&w->base)) return 0;
    return (y < 4 ? (unsigned)VV_EDGE_TOP : 0) | (x < 4 ? (unsigned)VV_EDGE_LEFT : 0) |
        (x > w->w - 4 ? (unsigned)VV_EDGE_RIGHT : 0);
}

void way_bar_pointer(WayWindow *w, VividPointer p) {
    const bool press = p.kind == VV_POINTER_DOWN;
    const unsigned at = edges(w, p.x, p.y);
    if (w->base.taken) linux_release(&w->base);
    if (w->base.prompt) { if (press) way_window_command(w->base.prompt, VV_WINDOW_RAISE); return; }
    if (at != w->base.edges) {
        w->base.edges = at;
        way_cursor_set(w->base.app, linux_edge_cursor(at, VV_CURSOR_ARROW), w->base.scale);
    }
    if (press && at && p.button == VV_PRIMARY) {
        way_window_grip(&w->base, at);
        w->base.taken = false;
        return;
    }
    if (press && p.button == VV_SECONDARY) {
        way_window_menu(&w->base, (VividPoint){p.x, p.y - WAY_BAR});
        w->base.taken = false;
        return;
    }
    linux_route(&w->base, w->bar.ui, p);
    if (w->base.taken) { w->base.taken = false; way_bar_left(w); }
    act(w);
}
#else
typedef int vivid_wayland_bar_unused;
#endif
