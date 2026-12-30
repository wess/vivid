#if defined(__APPLE__)
#include "host.h"

void mac_tab_group(MacWindow *w, const char *name) {
    M1(void, w->window, "setTabbingMode:", long, name ? 1 : 2);
    if (name) M1(void, w->window, "setTabbingIdentifier:", id, vv_objc_string(name));
}

bool mac_window_tab_group(void *data, Vivid *ui, const char *name) {
    MacWindow *w = mac_find(data, ui);
    if (!w || w->closed) return false;
    id pool = vv_objc_pool(), tabs = M0(id, w->window, "tabbedWindows");
    if (tabs && M0(Ulong, tabs, "count") > 1) M1(void, w->window, "moveTabToNewWindow:", id, nil);
    mac_tab_group(w, name);
    vv_objc_drain(pool);
    return true;
}

bool mac_tab_select(MacWindow *w, VividCommand command) {
    id tabs = M0(id, w->window, "tabbedWindows"), group = tabs ? M0(id, w->window, "tabGroup") : nil;
    const Ulong count = tabs ? M0(Ulong, tabs, "count") : 0;
    if (!group || !count || !M1(BOOL, tabs, "containsObject:", id, w->window)) return false;
    id shown = M0(id, group, "selectedWindow"), next = w->window;
    if (command != VV_WINDOW_SELECT_TAB) {
        const Ulong at = M1(Ulong, tabs, "indexOfObject:", id, shown);
        if (at >= count) return false;
        next = M1(id, tabs, "objectAtIndex:", Ulong,
            (at + (command == VV_WINDOW_NEXT_TAB ? 1 : count - 1)) % count);
    }
    const bool key = shown && M0(BOOL, shown, "isKeyWindow");
    M1(void, group, "setSelectedWindow:", id, next);
    if (key && !M0(BOOL, next, "isKeyWindow")) M1(void, next, "makeKeyAndOrderFront:", id, nil);
    return true;
}

size_t mac_window_tabs(void *data, Vivid *ui, VividWindowTab *out, size_t capacity) {
    const MacWindow *w = mac_find(data, ui);
    if (!w || w->closed) return 0;
    id pool = vv_objc_pool(), tabs = M0(id, w->window, "tabbedWindows");
    id shown = tabs ? M0(id, M0(id, w->window, "tabGroup"), "selectedWindow") : nil;
    size_t count = 0;
    for (Ulong i = 0; tabs && i < M0(Ulong, tabs, "count"); ++i) {
        id window = M1(id, tabs, "objectAtIndex:", Ulong, i);
        const MacWindow *tab = mac_window_owner(window);
        if (!tab || tab->closed) continue;
        const char *title = vv_objc_text(M0(id, window, "title"));
        if (count < capacity)
            out[count] = (VividWindowTab){.ui = tab->ui, .title = vv_string(&ui->arena, title ? title : "",
                title ? strlen(title) : 0), .selected = window == shown};
        count++;
    }
    vv_objc_drain(pool);
    return count;
}

static void add(Vivid **out, size_t capacity, size_t *count, Vivid *ui) {
    for (size_t i = 0; i < *count && i < capacity; ++i) if (out[i] == ui) return;
    if (*count < capacity) out[*count] = ui;
    ++*count;
}

size_t mac_windows(void *data, Vivid **out, size_t capacity) {
    const MacApp *app = data;
    id pool = vv_objc_pool(), all = M0(id, M0(id, CLASS("NSApplication"), "sharedApplication"),
        "orderedWindows");
    size_t count = 0;
    for (Ulong i = 0; all && i < M0(Ulong, all, "count"); ++i) {
        const MacWindow *w = mac_window_owner(M1(id, all, "objectAtIndex:", Ulong, i));
        if (w && !w->closed) add(out, capacity, &count, w->ui);
    }
    for (unsigned i = 0; i < app->count; ++i) {
        const MacWindow *w = app->windows[i];
        if (w->closed || M1(BOOL, all, "containsObject:", id, w->window)) continue;
        add(out, capacity, &count, w->ui);
    }
    vv_objc_drain(pool);
    return count;
}
#else
typedef int vivid_tab_mac_unused;
#endif
