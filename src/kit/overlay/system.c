#include "items.h"

#include <vivid/window.h>

typedef struct { const char *label; VividKeyboardKey key; unsigned modifiers; VividCommand command;
    const char *shortcut; } Known;

#if defined(__APPLE__)
#define SHORT(mac, other) mac
#else
#define SHORT(mac, other) other
#endif

static const Known items[] = {
    [VV_MENU_UNDO] = {"Undo", 'z', VV_COMMAND, 0, SHORT("\u2318Z", "Ctrl+Z")},
    [VV_MENU_REDO] = {"Redo", 'z', VV_COMMAND | VV_SHIFT, 0, SHORT("\u21e7\u2318Z", "Ctrl+Shift+Z")},
    [VV_MENU_CUT] = {"Cut", 'x', VV_COMMAND, 0, SHORT("\u2318X", "Ctrl+X")},
    [VV_MENU_COPY] = {"Copy", 'c', VV_COMMAND, 0, SHORT("\u2318C", "Ctrl+C")},
    [VV_MENU_PASTE] = {"Paste", 'v', VV_COMMAND, 0, SHORT("\u2318V", "Ctrl+V")},
    [VV_MENU_SELECT_ALL] = {"Select All", 'a', VV_COMMAND, 0, SHORT("\u2318A", "Ctrl+A")},
    [VV_MENU_HIDE] = {"Hide", 0, 0, VV_APP_HIDE, NULL},
    [VV_MENU_HIDE_OTHERS] = {"Hide Others", 0, 0, VV_APP_HIDE_OTHERS, NULL},
    [VV_MENU_SHOW_ALL] = {"Show All", 0, 0, VV_APP_SHOW_ALL, NULL},
    [VV_MENU_MINIMIZE] = {"Minimize", 0, 0, VV_WINDOW_MINIMIZE, NULL},
    [VV_MENU_ZOOM] = {"Zoom", 0, 0, VV_WINDOW_ZOOM, NULL},
    [VV_MENU_FULLSCREEN] = {"Full Screen", 0, 0, VV_WINDOW_FULLSCREEN, NULL},
    [VV_MENU_CLOSE] = {"Close Window", 0, 0, VV_WINDOW_CLOSE, NULL},
    [VV_MENU_QUIT] = {"Quit", 0, 0, VV_APP_QUIT, NULL},
};

static const Known *known(VividSystemItem item) {
    const size_t count = sizeof(items) / sizeof(*items);
    return (size_t)item < count && items[item].label ? &items[item] : NULL;
}

const char *vv_menu_label(const VividMenuItem *item) {
    const Known *k = known(item->system);
    return item->label ? item->label : k ? k->label : NULL;
}

bool vv_menu_heading(const VividMenuItem *i) {
    return i->label && !i->action && !i->count && !i->system && !i->shortcut && !i->icon && !i->disabled &&
        !i->checked && !i->danger;
}

const char *vv_menu_shortcut(Vivid *ui, const VividMenuItem *item) {
    const Known *k = known(item->system);
    return item->shortcut ? vv_strokes(ui, item->shortcut) : item->action ? vivid_shortcut(ui, item->action) :
        k ? k->shortcut : NULL;
}

void vv_menu_system(Vivid *ui, VividSystemItem item) {
    const Known *k = known(item);
    if (!k) return;
    if (k->key) vv_menu_key(ui, k->key, k->modifiers);
    else vivid_window(ui, k->command);
}
