#if defined(__linux__)
#include "x11.h"
#include "../library.h"

#include <X11/cursorfont.h>

static unsigned plain(VividCursor cursor) {
    switch (cursor) {
        case VV_CURSOR_TEXT: case VV_CURSOR_VERTICAL_TEXT: return XC_xterm;
        case VV_CURSOR_CROSSHAIR: return XC_crosshair;
        case VV_CURSOR_GRABBING: return XC_fleur;
        case VV_CURSOR_GRAB: return XC_hand1;
        case VV_CURSOR_POINTER: case VV_CURSOR_ALIAS: return XC_hand2;
        case VV_CURSOR_WEST: return XC_left_side;
        case VV_CURSOR_EAST: return XC_right_side;
        case VV_CURSOR_EASTWEST: case VV_CURSOR_COLUMN: return XC_sb_h_double_arrow;
        case VV_CURSOR_NORTH: return XC_top_side;
        case VV_CURSOR_SOUTH: return XC_bottom_side;
        case VV_CURSOR_NORTHSOUTH: case VV_CURSOR_ROW: return XC_sb_v_double_arrow;
        case VV_CURSOR_NESW: return XC_top_right_corner;
        case VV_CURSOR_NWSE: return XC_bottom_right_corner;
        case VV_CURSOR_FORBIDDEN: return XC_X_cursor;
        default: return XC_left_ptr;
    }
}

static Cursor themed(X11 *x, VividCursor cursor) {
    static bool tried, found;
    static Cursor (*load)(Display *, const char *);
    const LinuxSymbol symbol = {"XcursorLibraryLoadCursor", &load};
    if (!tried) found = linux_library("libXcursor.so.1", &symbol, 1);
    tried = true;
    if (!found) return None;
    const Cursor c = load(x->display, linux_cursor_name(cursor));
    return c ? c : load(x->display, linux_cursor_old(cursor));
}

static Cursor empty(X11 *x) {
    static char nothing[1];
    XColor black = {0};
    const Pixmap mask = XCreateBitmapFromData(x->display, x->root, nothing, 1, 1);
    const Cursor c = XCreatePixmapCursor(x->display, mask, mask, &black, &black, 0, 0);
    XFreePixmap(x->display, mask);
    return c;
}

void x11_cursor(LinuxWindow *window, VividCursor cursor) {
    X11Window *w = (X11Window *)window;
    X11 *x = x11_of(w);
    if ((unsigned)cursor > VV_CURSOR_NONE) cursor = VV_CURSOR_ARROW;
    Cursor *slot = &x->cursors[cursor];
    if (*slot && w->cursor == cursor) return;
    if (!*slot) *slot = cursor == VV_CURSOR_NONE ? empty(x) : themed(x, cursor);
    if (!*slot) *slot = XCreateFontCursor(x->display, plain(cursor));
    w->cursor = cursor;
    XDefineCursor(x->display, w->handle, *slot);
}

void x11_cursors_free(X11 *x) {
    for (unsigned i = 0; i <= VV_CURSOR_NONE; ++i) if (x->cursors[i]) XFreeCursor(x->display, x->cursors[i]);
    memset(x->cursors, 0, sizeof(x->cursors));
}
#else
typedef int vivid_x11_cursor_unused;
#endif
