#define _GNU_SOURCE
#if defined(__linux__)
#include "grab.h"
#include "../library.h"

#include <sys/ipc.h>
#include <sys/shm.h>

typedef struct { unsigned long id; int shmid; char *address; Bool readonly; } Segment;
typedef struct {
    short x, y;
    unsigned short w, h, hot_x, hot_y;
    unsigned long serial, *pixels;
} Pointer;

static struct {
    Bool (*present)(Display *);
    XImage *(*image)(Display *, Visual *, unsigned, int, char *, Segment *, unsigned, unsigned);
    Bool (*attach)(Display *, Segment *), (*detach)(Display *, Segment *);
    Bool (*get)(Display *, Drawable, XImage *, int, int, unsigned long);
} shm;
static struct { Bool (*present)(Display *, int *, int *); Pointer *(*pointer)(Display *); } fixes;
static bool shared, pointed;

struct X11Grab {
    Display *display;
    Window root;
    XWindowAttributes window;
    XImage *image;
    Segment segment;
    bool share, lost;
};

void x11_grab_load(void) {
    static bool tried;
    if (tried) return;
    tried = true;
    const LinuxSymbol sharing[] = {{"XShmQueryExtension", &shm.present}, {"XShmCreateImage", &shm.image},
        {"XShmAttach", &shm.attach}, {"XShmDetach", &shm.detach}, {"XShmGetImage", &shm.get}};
    const LinuxSymbol pointing[] = {{"XFixesQueryExtension", &fixes.present},
        {"XFixesGetCursorImage", &fixes.pointer}};
    shared = linux_library("libXext.so.6", sharing, sizeof(sharing) / sizeof(*sharing));
    pointed = linux_library("libXfixes.so.3", pointing, sizeof(pointing) / sizeof(*pointing));
}

static void lose(Display *display, void *data) { (void)display; ((X11Grab *)data)->lost = true; }

X11Grab *x11_grab_open(const char *server) {
    X11Grab *g = calloc(1, sizeof(*g));
    if (!g) return NULL;
    g->display = XOpenDisplay(server);
    if (!g->display) { free(g); return NULL; }
    x11_guard(g->display, lose, g);
    g->root = DefaultRootWindow(g->display);
    g->share = shared && shm.present(g->display);
    if (XGetWindowAttributes(g->display, g->root, &g->window)) return g;
    x11_grab_close(g);
    return NULL;
}

static void drop(X11Grab *g) {
    if (!g->image) return;
    if (!g->lost) { shm.detach(g->display, &g->segment); XSync(g->display, False); }
    g->image->data = NULL;
    XDestroyImage(g->image);
    shmdt(g->segment.address);
    g->image = NULL;
}

void x11_grab_close(X11Grab *g) {
    if (!g) return;
    drop(g);
    XCloseDisplay(g->display);
    free(g);
}

Display *x11_grab_display(const X11Grab *g) { return g->display; }
bool x11_grab_lost(const X11Grab *g) { return g->lost; }

static bool allocate(X11Grab *g, unsigned w, unsigned h) {
    if (g->image && g->image->width == (int)w && g->image->height == (int)h) return true;
    drop(g);
    XImage *image = shm.image(g->display, g->window.visual, (unsigned)g->window.depth, ZPixmap,
        NULL, &g->segment, w, h);
    if (!image) return false;
    g->segment = (Segment){.shmid = shmget(IPC_PRIVATE, (size_t)image->bytes_per_line * h, IPC_CREAT | 0600),
        .address = (char *)-1};
    if (g->segment.shmid >= 0) {
        g->segment.address = shmat(g->segment.shmid, NULL, 0);
        if (g->segment.address != (char *)-1) {
            shm.attach(g->display, &g->segment);
            XSync(g->display, False);
        }
        shmctl(g->segment.shmid, IPC_RMID, NULL);
    }
    if (g->segment.address == (char *)-1) { XDestroyImage(image); return false; }
    image->data = g->segment.address;
    g->image = image;
    return true;
}

static bool read_shared(X11Grab *g, int x, int y, X11Picture *to) {
    if (!g->share) return false;
    if (allocate(g, to->w, to->h) && shm.get(g->display, g->root, g->image, x, y, AllPlanes)) {
        x11_picture_read(to, g->image, g->window.visual);
        return true;
    }
    drop(g);
    return false;
}

static bool read_plain(X11Grab *g, int x, int y, X11Picture *to) {
    XImage *image = XGetImage(g->display, g->root, x, y, to->w, to->h, AllPlanes, ZPixmap);
    if (!image) return false;
    x11_picture_read(to, image, g->window.visual);
    XDestroyImage(image);
    g->share = false; /* A remote server can't share memory. */
    return true;
}

bool x11_grab_read(X11Grab *g, int x, int y, X11Picture *to, bool pointer) {
    if (g->lost || (!read_shared(g, x, y, to) && (g->lost || !read_plain(g, x, y, to)))) return false;
    int events, errors;
    Pointer *p = pointer && pointed &&
        fixes.present(g->display, &events, &errors) ? fixes.pointer(g->display) : NULL;
    if (p) x11_picture_pointer(to, p->pixels, p->w, p->h, p->x - p->hot_x - x, p->y - p->hot_y - y);
    if (p) XFree(p);
    return !g->lost;
}
#else
typedef int vivid_x11_grab_unused;
#endif
