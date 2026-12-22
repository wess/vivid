#if defined(__linux__)
#define VK_USE_PLATFORM_XLIB_KHR
#include "../gpu/vulkan.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <errno.h>
#include <locale.h>
#include <poll.h>

typedef struct {
    Display *display;
    Window window;
    Atom close, delete;
    XIM im;
    XIC ic;
    unsigned w, h;
    bool mapped, done;
} Host;

static VkResult surface(VkInstance vk, void *window, VkSurfaceKHR *out) {
    const Host *h = window;
    VkXlibSurfaceCreateInfoKHR info = {.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR,
                                      .dpy = h->display, .window = h->window};
    return vkCreateXlibSurfaceKHR(vk, &info, NULL, out);
}

static VividKeyboardKey keyboard(KeySym symbol) {
    switch (symbol) {
        case XK_Tab: case XK_ISO_Left_Tab: return VV_TAB;
        case XK_Return: case XK_KP_Enter: return VV_ENTER;
        case XK_space: return VV_SPACE;
        case XK_Escape: return VV_ESCAPE;
        case XK_BackSpace: return VV_BACKSPACE;
        case XK_Delete: return VV_DELETE;
        case XK_Left: case XK_KP_Left: return VV_LEFT;
        case XK_Right: case XK_KP_Right: return VV_RIGHT;
        case XK_Up: case XK_KP_Up: return VV_UP;
        case XK_Down: case XK_KP_Down: return VV_DOWN;
        case XK_Home: return VV_HOME;
        case XK_End: return VV_END;
        default: return 0;
    }
}

static void key_event(Host *h, Vivid *ui, XKeyEvent *e) {
    KeySym symbol = NoSymbol;
    char text[128];
    Status status = XLookupBoth;
    const int n = h->ic ? Xutf8LookupString(h->ic, e, text, sizeof(text) - 1, &symbol, &status) :
                         XLookupString(e, text, sizeof(text) - 1, &symbol, NULL);
    const unsigned mods = (e->state & ShiftMask ? VV_SHIFT : 0) |
                          (e->state & ControlMask ? VV_CONTROL : 0) |
                          (e->state & Mod1Mask ? VV_ALT : 0) | (e->state & Mod4Mask ? VV_SUPER : 0);
    VividKeyboardKey k = keyboard(symbol);
    if (k && vivid_keyboard(ui, k, mods)) return;
    if (!(mods & (VV_CONTROL | VV_SUPER)) && n > 0 && n < (int)sizeof(text) &&
        (status == XLookupChars || status == XLookupBoth) && (unsigned char)text[0] >= 32 &&
        (unsigned char)text[0] != 127) {
        text[n] = 0;
        vivid_text(ui, text);
    }
}

static void event(Host *h, Vivid *ui, XEvent *e) {
    switch (e->type) {
        case KeyPress: key_event(h, ui, &e->xkey); break;
        case ButtonPress:
            if (e->xbutton.button == Button1)
                vivid_pointer(ui, (float)e->xbutton.x, (float)e->xbutton.y, 1);
            else if (e->xbutton.button == Button4 || e->xbutton.button == Button5)
                vivid_wheel(ui, (float)e->xbutton.x, (float)e->xbutton.y,
                            e->xbutton.button == Button4 ? -40 : 40);
            break;
        case ButtonRelease:
            if (e->xbutton.button == Button1)
                vivid_pointer(ui, (float)e->xbutton.x, (float)e->xbutton.y, 0);
            break;
        case LeaveNotify: vivid_pointer(ui, -1, -1, -1); break;
        case MotionNotify:
            vivid_pointer(ui, (float)e->xmotion.x, (float)e->xmotion.y, -1);
            break;
        case FocusIn: if (h->ic) XSetICFocus(h->ic); break;
        case FocusOut: if (h->ic) XUnsetICFocus(h->ic); ui->capture = 0; break;
        case ConfigureNotify:
            h->w = (unsigned)e->xconfigure.width;
            h->h = (unsigned)e->xconfigure.height;
            ui->dirty = true;
            break;
        case Expose: ui->dirty = true; break;
        case MapNotify: h->mapped = true; ui->dirty = true; break;
        case UnmapNotify: h->mapped = false; break;
        case ClientMessage:
            if (e->xclient.message_type == h->close && (Atom)e->xclient.data.l[0] == h->delete)
                h->done = true;
            break;
        case DestroyNotify: h->window = 0; h->done = true; break;
        default: break;
    }
}

const char *vivid_backend(void) { return "Vulkan"; }

static int x11(Vivid *ui, unsigned limit) {
    Host h = {.w = ui->app.width ? ui->app.width : 1024, .h = ui->app.height ? ui->app.height : 720};
    setlocale(LC_CTYPE, "");
    XSetLocaleModifiers("");
    h.display = XOpenDisplay(NULL);
    if (!h.display) { fputs("Cannot open X11 display\n", stderr); return 1; }
    const int screen = DefaultScreen(h.display);
    h.window = XCreateSimpleWindow(h.display, RootWindow(h.display, screen), 0, 0, h.w, h.h,
                                   0, BlackPixel(h.display, screen), BlackPixel(h.display, screen));
    XSizeHints hints = {.flags = PMinSize, .min_width = 480, .min_height = 360};
    XSetWMNormalHints(h.display, h.window, &hints);
    const char *title = ui->app.title ? ui->app.title : "Vivid";
    XStoreName(h.display, h.window, title);
    Atom name = XInternAtom(h.display, "_NET_WM_NAME", False);
    Atom utf8 = XInternAtom(h.display, "UTF8_STRING", False);
    XChangeProperty(h.display, h.window, name, utf8, 8, PropModeReplace,
                    (const unsigned char *)title, (int)strlen(title));
    h.close = XInternAtom(h.display, "WM_PROTOCOLS", False);
    h.delete = XInternAtom(h.display, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(h.display, h.window, &h.delete, 1);
    h.im = XOpenIM(h.display, NULL, NULL, NULL);
    if (h.im)
        h.ic = XCreateIC(h.im, XNInputStyle, XIMPreeditNothing | XIMStatusNothing,
                         XNClientWindow, h.window, XNFocusWindow, h.window, NULL);
    long mask = 0;
    if (h.ic) XGetICValues(h.ic, XNFilterEvents, &mask, NULL);
    XSelectInput(h.display, h.window, mask | ExposureMask | StructureNotifyMask | KeyPressMask |
        PointerMotionMask | ButtonPressMask | ButtonReleaseMask | FocusChangeMask | LeaveWindowMask);
    XMapWindow(h.display, h.window);
    XFlush(h.display);
    VvVk *vk = vv_vk_open(VK_KHR_XLIB_SURFACE_EXTENSION_NAME, surface, &h, ui->app.instances);
    int result = vk ? 0 : 1;
    unsigned submitted = 0;
    while (!h.done && !result && (!limit || submitted < limit)) {
        for (unsigned i = 0; i < 128 && XPending(h.display); ++i) {
            XEvent e;
            XNextEvent(h.display, &e);
            if (!XFilterEvent(&e, None)) event(&h, ui, &e);
        }
        if (h.done) break;
        bool render = h.mapped && h.w && h.h && (limit || vivid_changed(ui));
        if (render) {
            vivid_frame(ui, (float)h.w, (float)h.h, 1, vv_now());
            const int draw = vv_vk_draw(vk, ui, h.w, h.h);
            if (draw > 0) submitted++;
            else if (draw < 0) result = 1;
            else ui->dirty = true;
        }
        if (result || (limit && submitted >= limit)) break;
        if (XPending(h.display)) continue;
        const bool busy = h.mapped && (limit || vivid_changed(ui));
        struct pollfd fd = {.fd = ConnectionNumber(h.display), .events = POLLIN};
        const int ready = poll(&fd, 1, busy ? 1 : -1);
        if ((ready < 0 && errno != EINTR) || (fd.revents & (POLLERR | POLLHUP | POLLNVAL))) result = 1;
    }
    if (h.ic) XDestroyIC(h.ic);
    if (h.im) XCloseIM(h.im);
    vv_vk_close(vk);
    if (h.window) XDestroyWindow(h.display, h.window);
    XCloseDisplay(h.display);
    if (result) fputs("Vulkan presentation failed\n", stderr);
    else if (limit && (submitted != limit || vivid_stats(ui).overflow)) result = 1;
    else if (limit) fprintf(stderr, "%s submitted %u frames\n", vivid_backend(), submitted);
    return result;
}
int vv_native(Vivid *ui, unsigned limit) {
#ifdef VV_WAYLAND
    int vv_wayland(Vivid *, unsigned);
    if (getenv("WAYLAND_DISPLAY") || getenv("WAYLAND_SOCKET")) {
        int result = vv_wayland(ui, limit);
        if (result != 2) return result;
    }
#endif
    return x11(ui, limit);
}
#else
typedef int vivid_x11_unused;
#endif
