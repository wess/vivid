#if defined(__linux__)
#include "host.h"

static const struct { const char *name, *old; } names[] = {
    [VV_CURSOR_AUTO] = {"default", "left_ptr"}, [VV_CURSOR_ARROW] = {"default", "left_ptr"},
    [VV_CURSOR_TEXT] = {"text", "xterm"}, [VV_CURSOR_CROSSHAIR] = {"crosshair", "cross"},
    [VV_CURSOR_GRABBING] = {"grabbing", "fleur"}, [VV_CURSOR_GRAB] = {"grab", "hand1"},
    [VV_CURSOR_POINTER] = {"pointer", "hand2"}, [VV_CURSOR_WEST] = {"w-resize", "left_side"},
    [VV_CURSOR_EAST] = {"e-resize", "right_side"}, [VV_CURSOR_EASTWEST] = {"ew-resize", "sb_h_double_arrow"},
    [VV_CURSOR_NORTH] = {"n-resize", "top_side"}, [VV_CURSOR_SOUTH] = {"s-resize", "bottom_side"},
    [VV_CURSOR_NORTHSOUTH] = {"ns-resize", "sb_v_double_arrow"}, [VV_CURSOR_NESW] = {"nesw-resize",
    "top_right_corner"}, [VV_CURSOR_NWSE] = {"nwse-resize", "bottom_right_corner"},
    [VV_CURSOR_COLUMN] = {"col-resize", "sb_h_double_arrow"}, [VV_CURSOR_ROW] = {"row-resize",
    "sb_v_double_arrow"}, [VV_CURSOR_VERTICAL_TEXT] = {"vertical-text", "xterm"},
    [VV_CURSOR_FORBIDDEN] = {"not-allowed", "X_cursor"}, [VV_CURSOR_ALIAS] = {"alias", "hand2"},
    [VV_CURSOR_COPY] = {"copy", "left_ptr"}, [VV_CURSOR_MENU] = {"context-menu", "left_ptr"},
    [VV_CURSOR_NONE] = {NULL, NULL},
};

static unsigned slot(VividCursor cursor) {
    return (unsigned)cursor < sizeof(names) / sizeof(*names) ? (unsigned)cursor : (unsigned)VV_CURSOR_ARROW;
}

const char *linux_cursor_name(VividCursor cursor) { return names[slot(cursor)].name; }
const char *linux_cursor_old(VividCursor cursor) { return names[slot(cursor)].old; }
#else
typedef int vivid_cursor_linux_unused;
#endif
