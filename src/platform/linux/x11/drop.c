#if defined(__linux__)
#include "x11.h"

static void tell(X11 *x, const X11Window *w, Atom type, bool accepted) {
    const long copy = accepted ? (long)ATOM(x, XdndActionCopy) : None;
    const bool status = type == ATOM(x, XdndStatus);
    const long data[5] = {(long)w->handle, accepted, status ? 0 : copy, 0, status ? copy : 0};
    x11_send(x, x->drop.source, x->drop.source, type, NoEventMask, data);
    XFlush(x->display);
}

static void enter(X11 *x, X11Window *w, const XClientMessageEvent *e) {
    long more[256];
    const long *types = e->data.l + 2;
    size_t count = 3;
    x->drop.source = (Window)e->data.l[0];
    x->drop.over = w;
    x->drop.files = false;
    if (e->data.l[1] & 1) {
        types = more;
        count = x11_values(x, x->drop.source, ATOM(x, XdndTypeList), more, 256);
    }
    for (size_t i = 0; i < count; ++i) x->drop.files |= (Atom)types[i] == x->atoms[ATOM_URIS];
}

static void drop(X11 *x, X11Window *w, Vivid *ui, Time time) {
    size_t bytes = 0;
    uint8_t *uris = ui && x->drop.files ? x11_convert(x, ATOM(x, XdndSelection),
        x->atoms[ATOM_URIS], time, &bytes) : NULL;
    char *paths = uris ? linux_paths((const char *)uris) : NULL;
    tell(x, w, ATOM(x, XdndFinished), paths != NULL);
    if (paths) vivid_drop_files(ui, ui->pointer.x, ui->pointer.y, paths);
    else if (ui) vivid_drag_files(ui, 0, 0, false);
    free(paths);
    free(uris);
}

bool x11_drop(LinuxApp *app, X11Window *w, const XClientMessageEvent *e) {
    X11 *x = x11(app);
    Vivid *ui = linux_live(&w->base);
    const Atom type = e->message_type;
    if (type == ATOM(x, XdndEnter)) { enter(x, w, e); return true; }
    if (type != ATOM(x, XdndPosition) && type != ATOM(x, XdndLeave) && type != ATOM(x, XdndDrop))
        return false;
    if (x->drop.over != w || x->drop.source != (Window)e->data.l[0]) return true;
    if (type == ATOM(x, XdndPosition)) {
        const float s = w->base.scale;
        const int px = (int)(e->data.l[2] >> 16 & 0xffff), py = (int)(e->data.l[2] & 0xffff);
        if (ui && x->drop.files) vivid_drag_files(ui, (float)(px - w->x) / s, (float)(py - w->y) / s, true);
        tell(x, w, ATOM(x, XdndStatus), ui && x->drop.files);
        return true;
    }
    if (type == ATOM(x, XdndDrop)) drop(x, w, ui, (Time)e->data.l[2]);
    else if (ui) vivid_drag_files(ui, 0, 0, false);
    x->drop.over = NULL;
    return true;
}
#else
typedef int vivid_x11_drop_unused;
#endif
