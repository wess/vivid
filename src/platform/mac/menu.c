#if defined(__APPLE__)
#include "host.h"

static unsigned short function_key(int key) {
    if (key >= VV_F1 && key <= VV_F24) return (unsigned short)(0xf704 + key - VV_F1);
    switch (key) {
        case VV_TAB: return '\t';
        case VV_ENTER: return '\r';
        case VV_SPACE: return ' ';
        case VV_ESCAPE: return 27;
        case VV_BACKSPACE: return 8;
        case VV_DELETE: return 0x7f;
        case VV_LEFT: return 0xf702;
        case VV_RIGHT: return 0xf703;
        case VV_UP: return 0xf700;
        case VV_DOWN: return 0xf701;
        case VV_HOME: return 0xf729;
        case VV_END: return 0xf72b;
        case VV_PAGE_UP: return 0xf72c;
        case VV_PAGE_DOWN: return 0xf72d;
        default: break;
    }
    if (key > VV_CHARACTER && key <= VV_CHARACTER + 0xffff) return (unsigned short)(key - VV_CHARACTER);
    return key > ' ' && key < 127 ? (unsigned short)key : 0;
}

static void equivalent(id item, VvStroke stroke) {
    const unsigned short c = function_key(stroke.key);
    if (!c) return;
    const Ulong mask = (stroke.modifiers & VV_SHIFT ? 1ul << 17 : 0) |
        (stroke.modifiers & VV_CONTROL ? 1ul << 18 : 0) | (stroke.modifiers & VV_ALT ? 1ul << 19 : 0) |
        (stroke.modifiers & VV_SUPER ? 1ul << 20 : 0) | (stroke.modifiers & VV_FUNCTION ? 1ul << 23 : 0);
    M1(void, item, "setKeyEquivalent:", id, M2(id, CLASS("NSString"), "stringWithCharacters:length:",
                                                const unsigned short *, Ulong, &c, 1));
    M1(void, item, "setKeyEquivalentModifierMask:", Ulong, mask);
}

typedef struct { const char *label, *selector, *shortcut; } Known;
static const Known known[] = {
    [VV_MENU_UNDO] = {"Undo", "undo:", "cmd-z"}, [VV_MENU_REDO] = {"Redo", "redo:", "cmd-shift-z"},
    [VV_MENU_CUT] = {"Cut", "cut:", "cmd-x"}, [VV_MENU_COPY] = {"Copy", "copy:", "cmd-c"},
    [VV_MENU_PASTE] = {"Paste", "paste:", "cmd-v"}, [VV_MENU_SELECT_ALL] = {"Select All", "selectAll:",
    "cmd-a"}, [VV_MENU_SERVICES] = {"Services", NULL, NULL}, [VV_MENU_WINDOW] = {"Window", NULL, NULL},
    [VV_MENU_HIDE] = {"Hide", "hide:", "cmd-h"}, [VV_MENU_HIDE_OTHERS] = {"Hide Others",
    "hideOtherApplications:", "cmd-alt-h"}, [VV_MENU_SHOW_ALL] = {"Show All", "unhideAllApplications:", NULL},
    [VV_MENU_MINIMIZE] = {"Minimize", "performMiniaturize:", "cmd-m"}, [VV_MENU_ZOOM] = {"Zoom",
    "performZoom:", NULL}, [VV_MENU_FULLSCREEN] = {"Enter Full Screen", "toggleFullScreen:", "cmd-ctrl-f"},
    [VV_MENU_CLOSE] = {"Close Window", "performClose:", "cmd-w"}, [VV_MENU_QUIT] = {"Quit", "vividquit:",
    "cmd-q"}, [VV_MENU_ABOUT] = {"About", "orderFrontStandardAboutPanel:", NULL},
};

static id build(MacApp *app, const char *title, const VividMenuItem *items, size_t count, unsigned depth);

static id item(MacApp *app, const VividMenuItem *from, unsigned depth) {
    if (!from->label && !from->system) return M0(id, M0(id, CLASS("NSMenuItem"), "separatorItem"), "retain");
    const bool system = from->system > VV_MENU_NONE && (size_t)from->system < sizeof(known) / sizeof(*known);
    const Known k = system ? known[from->system] : (Known){0};
    const char *label = from->label ? from->label : k.label;
    const char *selector = system ? k.selector : from->items ? NULL : "vividinvoke:";
    id out = M3(id, M0(id, CLASS("NSMenuItem"), "alloc"), "initWithTitle:action:keyEquivalent:", id, SEL, id,
                vv_objc_string(label), selector ? SEL(selector) : NULL, vv_objc_string(""));
    if (!system || from->system == VV_MENU_QUIT) M1(void, out, "setTarget:", id, app->delegate);
    M1(void, out, "setTag:", long, (long)from->action);
    M1(void, out, "setEnabled:", BOOL, !from->disabled);
    if (from->disabled) M1(void, out, "setRepresentedObject:", id, vv_objc_string("disabled"));
    M1(void, out, "setState:", long, from->checked ? 1 : 0);
    const VvBinding *binding = from->action ? vv_binding(app->hub, from->action) : NULL;
    const char *shortcut = from->shortcut ? from->shortcut : k.shortcut;
    VvStroke stroke;
    if (shortcut && vv_parse_stroke(&shortcut, &stroke)) equivalent(out, stroke);
    else if (binding && binding->count == 1) {
        equivalent(out, vv_stroke_shown(app->hub, binding, 0));
        if (binding->position) M1(void, out, "setIdentifier:", id, vv_objc_string("position"));
    }
    if (from->items || from->system == VV_MENU_SERVICES || from->system == VV_MENU_WINDOW) {
        id menu = build(app, label, from->items, from->count, depth + 1);
        M1(void, out, "setSubmenu:", id, menu);
        id shared = M0(id, CLASS("NSApplication"), "sharedApplication");
        if (from->system == VV_MENU_SERVICES) M1(void, shared, "setServicesMenu:", id, menu);
        if (from->system == VV_MENU_WINDOW) M1(void, shared, "setWindowsMenu:", id, menu);
        vv_objc_release(menu);
    }
    return out;
}

static id build(MacApp *app, const char *title, const VividMenuItem *items, size_t count, unsigned depth) {
    id menu = M1(id, M0(id, CLASS("NSMenu"), "alloc"), "initWithTitle:", id, vv_objc_string(title));
    M1(void, menu, "setAutoenablesItems:", BOOL, NO);
    M1(void, menu, "setDelegate:", id, app->delegate);
    for (size_t i = 0; items && i < count && depth < 8; ++i) {
        id one = item(app, &items[i], depth);
        M1(void, menu, "addItem:", id, one);
        vv_objc_release(one);
    }
    return menu;
}

void mac_menu_update(MacApp *app, id menu) {
    const MacWindow *w = mac_front(app);
    const Ulong count = menu && w && !w->closed ? M0(Ulong, menu, "numberOfItems") : 0;
    for (Ulong i = 0; i < count && i < M0(Ulong, menu, "numberOfItems"); ++i) {
        id one = M1(id, menu, "itemAtIndex:", long, (long)i);
        if (M0(void *, one, "action") != (void *)SEL("vividinvoke:")) continue;
        const bool disabled = M0(id, one, "representedObject") != nil;
        const VvBinding *b = M0(id, one, "identifier") ? vv_binding(app->hub,
            (unsigned)M0(long, one, "tag")) : NULL;
        if (b) equivalent(one, vv_stroke_shown(app->hub, b, 0));
        M1(void, one, "setEnabled:", BOOL, vv_menu_enabled(w->ui, (unsigned)M0(long, one, "tag"), disabled));
    }
}

bool mac_menus(void *data, Vivid *ui, const VividMenuItem *items, size_t count) {
    (void)ui;
    MacApp *app = data;
    id menu = build(app, "", items, count, 0);
    M1(void, M0(id, CLASS("NSApplication"), "sharedApplication"), "setMainMenu:", id, menu);
    app->menu = menu;
    vv_objc_release(menu);
    return true;
}

/* Text fields in system panels need an Edit menu. */
void mac_menu_default(MacApp *app, const char *name) {
    const VividMenuItem main[] = {{.system = VV_MENU_ABOUT}, {0}, {.system = VV_MENU_SERVICES}, {0},
        {.system = VV_MENU_HIDE}, {.system = VV_MENU_HIDE_OTHERS}, {.system = VV_MENU_SHOW_ALL}, {0},
        {.system = VV_MENU_QUIT}};
    const VividMenuItem edit[] = {{.system = VV_MENU_UNDO}, {.system = VV_MENU_REDO}, {0},
        {.system = VV_MENU_CUT}, {.system = VV_MENU_COPY}, {.system = VV_MENU_PASTE},
        {.system = VV_MENU_SELECT_ALL}};
    const VividMenuItem window[] = {{.system = VV_MENU_MINIMIZE}, {.system = VV_MENU_ZOOM},
        {.system = VV_MENU_FULLSCREEN}, {0}, {.system = VV_MENU_CLOSE}};
    const VividMenuItem bar[] = {{.label = name ? name : "Vivid", .items = main, .count = 9},
        {.label = "Edit", .items = edit, .count = 7},
        {.label = "Window", .system = VV_MENU_WINDOW, .items = window, .count = 5}};
    mac_menus(app, NULL, bar, 3);
}

bool mac_dock_menu(void *data, Vivid *ui, const VividMenuItem *items, size_t count) {
    (void)ui;
    MacApp *app = data;
    vv_objc_release(app->dock_menu);
    app->dock_menu = count ? build(app, "", items, count, 0) : nil;
    return true;
}

void mac_tray_close(MacApp *app) {
    if (!app->tray) return;
    M1(void, M0(id, CLASS("NSStatusBar"), "systemStatusBar"), "removeStatusItem:", id, app->tray);
    vv_objc_release(app->tray);
    app->tray = nil;
}

bool mac_tray(void *data, Vivid *ui, const VividTray *tray) {
    (void)ui;
    MacApp *app = data;
    if (!tray) { mac_tray_close(app); return true; }
    if (!app->tray) {
        id bar = M0(id, CLASS("NSStatusBar"), "systemStatusBar");
        app->tray = M0(id, M1(id, bar, "statusItemWithLength:", CGFloat, -1), "retain");
    }
    id button = app->tray ? M0(id, app->tray, "button") : nil;
    if (!button) return false;
    M1(void, button, "setTitle:", id, vv_objc_string(tray->title));
    M1(void, button, "setToolTip:", id, vv_objc_string(tray->tooltip));
    id image = tray->rgba ? mac_image(tray->width, tray->height, tray->rgba) : nil;
    if (image) {
        const CGFloat side = 18;
        M1(void, image, "setSize:", CGSize, CGSizeMake(side * tray->width / tray->height, side));
        M1(void, image, "setTemplate:", BOOL, tray->template_icon);
    }
    M1(void, button, "setImage:", id, image);
    vv_objc_release(image);
    app->tray_action = tray->action;
    M1(void, button, "setTarget:", id, app->delegate);
    M1(void, button, "setAction:", SEL, SEL("vividtray:"));
    id menu = tray->count ? build(app, "", tray->items, tray->count, 0) : nil;
    M1(void, app->tray, "setMenu:", id, menu);
    vv_objc_release(menu);
    return true;
}
#else
typedef int vivid_menu_mac_unused;
#endif
