#ifndef VIVID_LINUX_X11_H
#define VIVID_LINUX_X11_H

/* Vulkan includes Xlib, which has to know about these types first. */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#define VK_USE_PLATFORM_XLIB_KHR
#include "../host.h"
#include "../../../task/thread.h"

#define X11_ATOMS(X) \
    X(WM_PROTOCOLS) X(WM_DELETE_WINDOW) X(WM_STATE) X(_NET_SUPPORTED) \
    X(_NET_WM_PING) X(_NET_WM_PID) X(_NET_WM_NAME) X(_NET_WM_USER_TIME) X(_NET_ACTIVE_WINDOW) \
    X(_NET_FRAME_EXTENTS) X(_NET_WORKAREA) X(_NET_CURRENT_DESKTOP) X(_NET_WM_MOVERESIZE) \
    X(_NET_WM_STATE) X(_NET_WM_STATE_HIDDEN) X(_NET_WM_STATE_ABOVE) X(_NET_WM_STATE_MODAL) \
    X(_NET_WM_STATE_FULLSCREEN) X(_NET_WM_STATE_MAXIMIZED_HORZ) X(_NET_WM_STATE_MAXIMIZED_VERT) \
    X(_NET_WM_STATE_SKIP_TASKBAR) X(_NET_WM_STATE_SKIP_PAGER) \
    X(_NET_WM_WINDOW_TYPE) X(_NET_WM_WINDOW_TYPE_NORMAL) X(_NET_WM_WINDOW_TYPE_UTILITY) \
    X(_NET_WM_WINDOW_TYPE_DIALOG) X(_MOTIF_WM_HINTS) X(_KDE_NET_WM_BLUR_BEHIND_REGION) \
    X(_NET_CLIENT_LIST_STACKING) X(_GTK_SHOW_WINDOW_MENU) X(_GTK_EDGE_CONSTRAINTS) X(_GTK_FRAME_EXTENTS) \
    X(CLIPBOARD) X(TARGETS) X(MULTIPLE) X(TIMESTAMP) X(ATOM_PAIR) X(INCR) X(UTF8_STRING) X(TEXT) X(VIVID_SELECTION) \
    X(XdndAware) X(XdndEnter) X(XdndPosition) X(XdndStatus) X(XdndLeave) X(XdndDrop) X(XdndFinished) \
    X(XdndSelection) X(XdndTypeList) X(XdndActionCopy)

#define X11_ENUM(name) ATOM_##name,
enum { X11_ATOMS(X11_ENUM) ATOM_TEXT_PLAIN, ATOM_TEXT_UTF8, ATOM_URIS, ATOM_HINT, ATOM_COUNT };

typedef struct {
    LinuxWindow base;
    Window handle;
    Colormap colormap;
    Visual *visual;
    bool deep;
    bool shadowed, blurred;
    unsigned constraints;
    XIC ic;
    VividRect caret, placed;
    uint32_t *preedit;
    unsigned preedit_count, preedit_capacity;
    int x, y;
    int left, right, top, bottom;
    VividCursor cursor;
    bool mapped, shown, opened, obscured, iconic, tall, wide, fullscreen, editing, moving;
    bool composing;
    bool pending;
    bool pressed;
    bool focused;
} X11Window;

typedef struct { Window to; Atom property, target; LinuxClip *clip; size_t at; double until; } X11Send;

typedef struct {
    Display *display;
    int screen;
    Window root, helper;
    Atom atoms[ATOM_COUNT];
    float scale;
    double interval;
    VividRect primary;
    XIM im;
    XIMStyle style;
    double quiet;
    Time time;
    int root_x, root_y;
    unsigned button;
    int keys;
    unsigned down, group;
    uint64_t layout;
    LinuxClip *clips[2];
    Time owned[2];
    unsigned lacks;
    X11Send *sends;
    unsigned send_count, send_capacity;
    Cursor cursors[VV_CURSOR_NONE + 1];
    struct { Window source; X11Window *over; bool files; } drop;
    struct { VvLock lock; VvSignal empty; struct X11Film *first; } films;
} X11;

#define ATOM(x, name) ((x)->atoms[ATOM_##name])

static inline X11 *x11(const LinuxApp *app) { return app->link; }
static inline X11 *x11_of(const X11Window *w) { return w->base.app->link; }
X11Window *x11_find(const LinuxApp *app, Window handle);
/* Without this, Xlib ends the program when a connection is lost. */
void x11_guard(Display *display, void (*lost)(Display *, void *), void *data);

/* The caller frees it. */
uint8_t *x11_property(X11 *x, Window window, Atom property, bool take, Atom *type,
                      int *format, size_t *count);
size_t x11_values(X11 *x, Window window, Atom property, long *out, size_t capacity);
void x11_send(X11 *x, Window window, Window to, Atom type, long mask, const long data[5]);

float x11_scale(X11 *x);
void x11_screen(X11 *x);
bool x11_on_screen(X11 *x, VividRect pixels);
size_t x11_displays(LinuxApp *app, VividDisplay *out, size_t capacity);
bool x11_window_display(const LinuxWindow *window, VividDisplay *out);
bool x11_find_display(X11 *x, const char *id, VividRect *pixels);
bool x11_monitor(Display *display, unsigned index, Atom *name, VividRect *pixels); /* Any thread. */

LinuxWindow *x11_window_open(LinuxApp *app, Vivid *ui, LinuxWindow *parent);
void x11_window_show(LinuxWindow *window);
void x11_window_close(LinuxWindow *window);
bool x11_window_visible(const LinuxWindow *window);
bool x11_window_away(const LinuxWindow *window);
bool x11_window_command(LinuxWindow *window, VividCommand command);
bool x11_window_grip(LinuxWindow *window, unsigned edges);
void x11_window_settle(X11Window *window);
bool x11_window_frame(LinuxWindow *window, const VividRect *frame, bool move, bool resize);
void x11_window_title(LinuxWindow *window, const char *title);
void x11_window_rescale(X11Window *window);
void x11_window_event(X11Window *window, const XEvent *event);
void x11_set(X11Window *window, Atom property, Atom type, int format, const void *data, int count);
bool x11_ask(X11Window *window, Atom type, const long data[5]);

void x11_window_decorate(LinuxWindow *window);
void x11_window_refit(LinuxWindow *window);
bool x11_window_menu(LinuxWindow *window, VividPoint at);
bool x11_window_backdrop(LinuxWindow *window);
void x11_window_named(LinuxWindow *window);
void x11_window_native(const LinuxWindow *window, VividNative *out);
void x11_window_tiles(X11Window *window);
void x11_window_constraints(X11Window *window);
void x11_able(LinuxApp *app);
unsigned long x11_background(const X11Window *window);
size_t x11_windows(LinuxApp *app, Vivid **out, size_t capacity);

void x11_input(X11Window *window, XEvent *event);
void x11_modifiers(LinuxApp *app, unsigned state);
bool x11_keyboard(LinuxApp *app, VividKeyboardLayout *out);
void x11_keyboard_changed(LinuxApp *app);
uint32_t x11_key_at(LinuxApp *app, uint32_t code);

void x11_method_open(LinuxApp *app);
void x11_method_close(X11 *x);
void x11_method_window(X11Window *window);
void x11_method_drop(X11Window *window);
void x11_method_busy(X11 *x);
double x11_method_tick(LinuxApp *app);
bool x11_method_commit(X11Window *window);
void x11_method_settle(X11Window *window, bool pressed);
void x11_method_caret(LinuxWindow *window, bool active, VividRect caret);

void x11_cursor(LinuxWindow *window, VividCursor cursor);
void x11_cursors_free(X11 *x);

bool x11_offer(LinuxApp *app, LinuxClip *clip, bool primary);
LinuxClip *x11_offered(LinuxApp *app, bool primary);
uint8_t *x11_receive(LinuxApp *app, const char *const *types, bool primary, size_t *bytes, unsigned *which);
uint8_t *x11_convert(X11 *x, Atom selection, Atom target, Time time, size_t *bytes);

void x11_serve(X11 *x, const XEvent *event);
double x11_serve_tick(X11 *x, double now);
void x11_serve_close(X11 *x);

const VvCaptureHost *x11_capture(LinuxApp *app);
bool x11_films_close(X11 *x);

bool x11_drop(LinuxApp *app, X11Window *window, const XClientMessageEvent *event);

#endif
