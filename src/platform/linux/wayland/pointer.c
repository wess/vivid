#if defined(__linux__) && defined(VV_WAYLAND)
#include "wayland.h"

static void send(Way *x, VividPointer p) {
    WayWindow *w = x->pointer.over;
    if (!w || w->base.closed) return;
    p.x = x->pointer.x;
    p.y = x->pointer.y;
    p.modifiers = x->modifiers;
    if (x->pointer.bar) way_bar_pointer(w, p);
    else linux_pointer(&w->base, p);
}

static void place(Way *x, wl_fixed_t px, wl_fixed_t py) {
    x->pointer.x = (float)wl_fixed_to_double(px);
    x->pointer.y = (float)wl_fixed_to_double(py);
}

static void enter(void *data, struct wl_pointer *p, uint32_t serial, struct wl_surface *surface,
                  wl_fixed_t px, wl_fixed_t py) {
    LinuxApp *app = data;
    Way *x = way(app);
    (void)p;
    x->pointer.entered = serial;
    x->pointer.bar = false;
    x->pointer.over = way_find(app, surface, &x->pointer.bar);
    place(x, px, py);
    WayWindow *w = x->pointer.over;
    if (!w) return;
    /* The cursor is undefined until the client sets one. */
    way_cursor_set(app, x->pointer.bar ? VV_CURSOR_ARROW : w->base.ui->cursor, w->base.scale);
    send(x, (VividPointer){.kind = VV_POINTER_MOVE});
}

static void leave(void *data, struct wl_pointer *p, uint32_t serial, struct wl_surface *surface) {
    Way *x = way(data);
    WayWindow *w = x->pointer.over;
    (void)p; (void)serial; (void)surface;
    x->pointer.over = NULL;
    x->pointer.dx = x->pointer.dy = 0;
    x->pointer.notch_x = x->pointer.notch_y = 0;
    x->pointer.precise = x->pointer.scrolling = x->pointer.stopped = false;
    if (!w || w->base.closed) return;
    if (x->pointer.bar) way_bar_left(w);
    else if (w->base.ui->primary_down) linux_release(&w->base);
    else linux_left(&w->base);
}

static void motion(void *data, struct wl_pointer *p, uint32_t time, wl_fixed_t px, wl_fixed_t py) {
    Way *x = way(data);
    (void)p; (void)time;
    place(x, px, py);
    send(x, (VividPointer){.kind = VV_POINTER_MOVE});
}

static VividButton named(uint32_t code) {
    static const VividButton buttons[] = {VV_PRIMARY, VV_SECONDARY, VV_MIDDLE, VV_BACK,
        VV_FORWARD, VV_FORWARD, VV_BACK};
    enum { FIRST = 0x110 };
    return code >= FIRST && code < FIRST + sizeof(buttons) / sizeof(*buttons) ? buttons[code - FIRST] :
        (VividButton)0;
}

static void button(void *data, struct wl_pointer *p, uint32_t serial, uint32_t time,
                   uint32_t code, uint32_t state) {
    Way *x = way(data);
    const VividButton b = named(code);
    const bool down = state == WL_POINTER_BUTTON_STATE_PRESSED;
    (void)p; (void)time;
    x->serial = serial;
    if (down) x->pointer.button = serial;
    if (down && x->keys.compose) xkb_compose_state_reset(x->keys.compose);
    /* The compositor hands over the keyboard right before the click that activates a window. */
    const bool first = down && x->pointer.over && x->keys.focus == x->pointer.over &&
        vv_now() - x->keys.since < 0.1;
    x->keys.since = 0;
    if (b)
        send(x, (VividPointer){.kind = down ? VV_POINTER_DOWN : VV_POINTER_UP, .button = b, .first = first});
}

static void frame(void *data, struct wl_pointer *p) {
    Way *x = way(data);
    WayWindow *w = x->pointer.over;
    const float notch = 40.0f / 120;
    (void)p;
    const float dx = x->pointer.notch_x ? (float)x->pointer.notch_x * notch : x->pointer.dx;
    const float dy = x->pointer.notch_y ? (float)x->pointer.notch_y * notch : x->pointer.dy;
    const bool precise = x->pointer.precise, stopped = x->pointer.stopped, moved = dx || dy,
        before = x->pointer.scrolling;
    x->pointer.dx = x->pointer.dy = 0;
    x->pointer.notch_x = x->pointer.notch_y = 0;
    x->pointer.precise = x->pointer.stopped = false;
    if (!moved && !(stopped && before)) return;
    x->pointer.scrolling = moved && precise;
    if (w && !w->base.closed && !x->pointer.bar)
        linux_wheel(&w->base, (VividWheel){.x = x->pointer.x, .y = x->pointer.y, .dx = dx, .dy = dy,
            .modifiers = x->modifiers, .precise = precise,
            .phase = !moved ? VV_PHASE_ENDED : !precise ? VV_PHASE_NONE :
            before ? VV_PHASE_MOVED : VV_PHASE_BEGAN});
}

static void axis(void *data, struct wl_pointer *p, uint32_t time, uint32_t which, wl_fixed_t value) {
    Way *x = way(data);
    (void)time;
    *(which == WL_POINTER_AXIS_HORIZONTAL_SCROLL ? &x->pointer.dx :
        &x->pointer.dy) += (float)wl_fixed_to_double(value);
    if (x->seat_version < WL_POINTER_FRAME_SINCE_VERSION) frame(data, p);
}

static void source(void *data, struct wl_pointer *p, uint32_t kind) {
    (void)p;
    way(data)->pointer.precise = kind == WL_POINTER_AXIS_SOURCE_FINGER ||
        kind == WL_POINTER_AXIS_SOURCE_CONTINUOUS;
}

static void stop(void *data, struct wl_pointer *p, uint32_t time, uint32_t which) {
    (void)p; (void)time; (void)which;
    way(data)->pointer.stopped = true;
}

static void notches(void *data, uint32_t which, int32_t value) {
    Way *x = way(data);
    if (value > -120000 && value < 120000)
        *(which == WL_POINTER_AXIS_HORIZONTAL_SCROLL ? &x->pointer.notch_x : &x->pointer.notch_y) = value;
}

static void discrete(void *data, struct wl_pointer *p, uint32_t which, int32_t value) {
    (void)p;
    notches(data, which, value > -1000 && value < 1000 ? value * 120 : 0);
}
#if defined(WL_POINTER_AXIS_VALUE120_SINCE_VERSION)
static void fine(void *data, struct wl_pointer *p, uint32_t which, int32_t value) {
    (void)p;
    notches(data, which, value);
}
#endif

static const struct wl_pointer_listener listener = {
    .enter = enter, .leave = leave, .motion = motion, .button = button, .axis = axis, .frame = frame,
    .axis_source = source, .axis_stop = stop, .axis_discrete = discrete,
#if defined(WL_POINTER_AXIS_VALUE120_SINCE_VERSION)
    .axis_value120 = fine,
#endif
};

void way_pointer_open(LinuxApp *app) {
    Way *x = way(app);
    if (x->pointer.object) return;
    x->pointer.object = wl_seat_get_pointer(x->seat);
    if (x->pointer.object) wl_pointer_add_listener(x->pointer.object, &listener, app);
}

void way_pointer_close(Way *x) {
    if (!x->pointer.object) return;
#if defined(VV_SHAPE)
    if (x->pointer.shape) wp_cursor_shape_device_v1_destroy(x->pointer.shape);
#endif
    if (x->seat_version >= WL_POINTER_RELEASE_SINCE_VERSION) wl_pointer_release(x->pointer.object);
    else wl_pointer_destroy(x->pointer.object);
    if (x->pointer.over && !x->pointer.over->base.closed) {
        if (x->pointer.bar) way_bar_left(x->pointer.over);
        else linux_release(&x->pointer.over->base);
    }
    x->pointer.object = NULL;
    x->pointer.shape = NULL;
    x->pointer.over = NULL;
}
#else
typedef int vivid_wayland_pointer_unused;
#endif
