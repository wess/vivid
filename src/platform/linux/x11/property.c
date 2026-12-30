#if defined(__linux__)
#include "x11.h"

enum { MOST = 256 * 1024 * 1024 };

uint8_t *x11_property(X11 *x, Window window, Atom property, bool take, Atom *type,
                      int *format, size_t *count) {
    uint8_t *out = NULL;
    size_t used = 0, items = 0;
    unsigned long left = 1;
    *type = None;
    *format = 0;
    for (long at = 0; left;) {
        unsigned char *part = NULL;
        unsigned long n = 0;
        Atom kind = None;
        int bits = 0;
        if (XGetWindowProperty(x->display, window, property, at, 65536, False, AnyPropertyType, &kind, &bits,
                &n, &left, &part) != Success || kind == None) {
            if (part) XFree(part);
            break;
        }
        const size_t size = n * (bits == 32 ? sizeof(long) : (size_t)bits / 8);
        uint8_t *grown = used + size < MOST ? realloc(out, used + size + 1) : NULL;
        if (!grown) { XFree(part); free(out); out = NULL; items = 0; break; }
        out = grown;
        memcpy(out + used, part, size);
        XFree(part);
        used += size;
        items += n;
        out[used] = 0;
        *type = kind;
        *format = bits;
        at += (long)(n * (unsigned long)bits / 32);
        if (!n) break;
    }
    if (take && *type != None) XDeleteProperty(x->display, window, property);
    *count = items;
    return out;
}

size_t x11_values(X11 *x, Window window, Atom property, long *out, size_t capacity) {
    Atom type;
    int format;
    size_t count = 0;
    uint8_t *data = x11_property(x, window, property, false, &type, &format, &count);
    if (!data || format != 32) count = 0;
    if (count > capacity) count = capacity;
    if (count) memcpy(out, data, count * sizeof(long));
    free(data);
    return count;
}

void x11_send(X11 *x, Window window, Window to, Atom type, long mask, const long data[5]) {
    XEvent e = {.xclient = {.type = ClientMessage, .window = window, .message_type = type, .format = 32}};
    memcpy(e.xclient.data.l, data, 5 * sizeof(long));
    XSendEvent(x->display, to, False, mask, &e);
}
#else
typedef int vivid_x11_property_unused;
#endif
