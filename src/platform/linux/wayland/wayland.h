#ifndef VIVID_LINUX_WAYLAND_H
#define VIVID_LINUX_WAYLAND_H

#define VK_USE_PLATFORM_WAYLAND_KHR
#include "../host.h"

#include <wayland-client.h>
#include <wayland-cursor.h>
#include <xkbcommon/xkbcommon.h>
#include <xkbcommon/xkbcommon-compose.h>

/* tools/platform writes these from the system's protocol files. */
#include "activation.h"
#include "decoration.h"
#include "foreign.h"
#include "output.h"
#include "primary.h"
#include "textinput.h"
#include "viewport.h"
#include "xdg.h"
#if defined(VV_FRACTION)
#include "fraction.h"
#endif
#if defined(VV_SHAPE)
#include "tablet.h"
#include "shape.h"
#endif

enum { WAY_BAR = 32, WAY_OUTPUTS = 32 };

typedef struct {
    struct wl_output *object;
    struct zxdg_output_v1 *logical;
    uint32_t name;
    int x, y, w, h, scale;
    int wide, high;
    char label[64];
} WayOutput;

typedef struct {
    struct wl_surface *surface;
    struct wl_subsurface *sub;
    struct wp_viewport *viewport;
    struct wl_buffer *buffers[4]; /* Until the compositor releases them. */
    Vivid *ui;
    unsigned action;
    float w, scale;
    bool active, maximized;
} WayBar;

typedef struct {
    LinuxWindow base;
    struct wl_surface *surface;
    struct wp_viewport *viewport;
    struct wp_fractional_scale_v1 *fraction;
    struct xdg_surface *shell;
    struct xdg_toplevel *top;
    struct zxdg_toplevel_decoration_v1 *decoration;
    struct xdg_activation_token_v1 *token;
    struct wl_proxy *blur;
    struct wl_callback *callback;
    double asked;
    struct wl_event_queue *queue;
    struct zxdg_exported_v2 *exported;
    char *handle;
    WayBar bar;
    float w, h, back_w, back_h;
    struct { int w, h; bool maximized, fullscreen, active, suspended; unsigned tiled; } next, now;
    uint32_t entered;
    char *title;
    bool configured;
    bool narrowed;
} WayWindow;

typedef struct {
    struct wl_data_offer *data;
    struct zwp_primary_selection_offer_v1 *primary;
    char *types[64];
    unsigned count;
} WayOffer;

typedef struct {
    struct wl_display *display;
    struct wl_registry *registry;
    struct wl_compositor *compositor;
    struct wl_subcompositor *subcompositor;
    struct wl_shm *shm;
    struct xdg_wm_base *shell;
    struct wp_viewporter *viewporter;
    struct wp_fractional_scale_manager_v1 *fractions;
    struct zxdg_decoration_manager_v1 *decorations;
    struct zxdg_output_manager_v1 *outputs_manager;
    struct zxdg_exporter_v2 *exporter;
    struct xdg_activation_v1 *activation;
    struct zwp_text_input_manager_v3 *methods;
    struct wl_data_device_manager *copies;
    struct zwp_primary_selection_device_manager_v1 *primaries;
    struct wp_cursor_shape_manager_v1 *shapes;
    struct wl_proxy *blurs;
    WayOutput outputs[WAY_OUTPUTS];

    struct wl_seat *seat;
    uint32_t seat_name, seat_version, serial;
    unsigned modifiers;

    struct {
        struct wl_pointer *object;
        struct wp_cursor_shape_device_v1 *shape;
        struct wl_surface *image;
        struct wl_cursor_theme *theme;
        int theme_size;
        WayWindow *over;
        bool bar;
        uint32_t entered;
        uint32_t button;
        float x, y, dx, dy;
        int notch_x, notch_y;
        bool precise, scrolling, stopped;
        double pressed;
    } pointer;

    struct {
        struct wl_keyboard *object;
        struct xkb_context *context;
        struct xkb_keymap *map;
        struct xkb_state *state;
        struct xkb_compose_state *compose;
        WayWindow *focus;
        int rate, delay;
        uint32_t repeating;
        double next, since;
        bool fresh;
        uint64_t layout;
    } keys;

    struct {
        struct zwp_text_input_v3 *object;
        WayWindow *focus;
        bool enabled, secret;
        VividRect caret;
        uint64_t revision;
        VividRange selection;
        char *commit, *preedit;
        int32_t start, end;
        uint32_t before, after;
        bool composing, applied;
        uint32_t commits, since;
    } text;

    struct {
        struct wl_data_device *device;
        struct zwp_primary_selection_device_v1 *primary;
        WayOffer *offers[2], *fresh[2], *drag;
        struct wl_data_source *source;
        struct zwp_primary_selection_source_v1 *primary_source;
        LinuxClip *clips[2];
        char mark[64]; /* A type in every offer, by which Vivid knows its own. */
        struct wl_callback *asked[2];
        bool other[2];
        WayWindow *over;
        VividPoint at;
    } data;
} Way;

static inline Way *way(const LinuxApp *app) { return app->link; }
static inline Way *way_of(const WayWindow *w) { return w->base.app->link; }

WayWindow *way_find(const LinuxApp *app, const struct wl_surface *surface, bool *bar);
void way_forget(WayWindow *window);

void way_output_add(Way *x, uint32_t name, uint32_t version);
void way_output_logical(Way *x);
bool way_output_remove(LinuxApp *app, uint32_t name);
size_t way_displays(LinuxApp *app, VividDisplay *out, size_t capacity);
bool way_window_display(const LinuxWindow *window, VividDisplay *out);
int way_output_scale(const Way *x, uint32_t entered);

LinuxWindow *way_window_open(LinuxApp *app, Vivid *ui, LinuxWindow *parent);
void way_window_show(LinuxWindow *window);
void way_window_close(LinuxWindow *window);
bool way_window_visible(const LinuxWindow *window);
bool way_window_away(const LinuxWindow *window);
void way_window_drawing(LinuxWindow *window);
void way_window_drew(LinuxWindow *window, bool submitted);
bool way_window_command(LinuxWindow *window, VividCommand command);
bool way_window_grip(LinuxWindow *window, unsigned edges);
bool way_window_frame(LinuxWindow *window, const VividRect *frame, bool move, bool resize);
void way_window_title(LinuxWindow *window, const char *title);
char *way_window_handle(LinuxWindow *window);
VividRect way_window_inner(const WayWindow *window);
void way_window_decorate(LinuxWindow *window);
void way_window_refit(LinuxWindow *window);
bool way_window_menu(LinuxWindow *window, VividPoint at);
bool way_window_backdrop(LinuxWindow *window);
void way_window_named(LinuxWindow *window);
void way_window_native(const LinuxWindow *window, VividNative *out);

extern const struct wl_interface way_blur_interface;
void way_blur(WayWindow *window);
void way_blur_drop(WayWindow *window);

bool way_bar_open(WayWindow *window);
void way_bar_close(WayWindow *window);
bool way_bar_shown(const WayWindow *window);
void way_bar_draw(WayWindow *window);
void way_bar_pointer(WayWindow *window, VividPointer event);
void way_bar_left(WayWindow *window);

void way_seat_add(LinuxApp *app, uint32_t name, uint32_t version);
void way_seat_remove(LinuxApp *app);
void way_seat_devices(LinuxApp *app);
void way_pointer_open(LinuxApp *app);
void way_pointer_close(Way *x);
void way_cursor(LinuxWindow *window, VividCursor cursor);
void way_cursor_set(LinuxApp *app, VividCursor cursor, float scale);
void way_keyboard_open(LinuxApp *app);
void way_keyboard_close(LinuxApp *app);
double way_keyboard_tick(LinuxApp *app, double now);
bool way_keyboard(LinuxApp *app, VividKeyboardLayout *out);
uint32_t way_key_at(LinuxApp *app, uint32_t code);
void way_text_open(LinuxApp *app);
void way_text_close(Way *x);
void way_text_caret(LinuxWindow *window, bool active, VividRect caret);

void way_data_open(LinuxApp *app);
void way_data_close(LinuxApp *app);
bool way_offer(LinuxApp *app, LinuxClip *clip, bool primary);
LinuxClip *way_offered(LinuxApp *app, bool primary);
uint8_t *way_receive(LinuxApp *app, const char *const *types, bool primary, size_t *bytes, unsigned *which);
WayOffer *way_offer_new(struct wl_data_offer *data, struct zwp_primary_selection_offer_v1 *primary);
void way_offer_free(WayOffer *offer);
const char *way_offer_type(const WayOffer *offer, const char *type);
uint8_t *way_offer_read(Way *x, WayOffer *offer, const char *type, size_t *bytes);
WayOffer *way_offer_claim(Way *x, const void *object, bool primary);
void way_drag_enter(void *app, struct wl_data_device *device, uint32_t serial, struct wl_surface *surface,
                    wl_fixed_t x, wl_fixed_t y, struct wl_data_offer *offer);
void way_drag_leave(void *app, struct wl_data_device *device);
void way_drag_motion(void *app, struct wl_data_device *device, uint32_t time, wl_fixed_t x, wl_fixed_t y);
void way_drag_drop(void *app, struct wl_data_device *device);

#endif
