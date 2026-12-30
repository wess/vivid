#if defined(__APPLE__)
#include "host.h"

enum { SHIFT = 1 << 17, CONTROL = 1 << 18, OPTION = 1 << 19, COMMAND = 1 << 20,
    CAPS = 1 << 16, FN = 1 << 23 };

unsigned mac_modifiers(Ulong flags) {
    return (flags & SHIFT ? VV_SHIFT : 0u) | (flags & CONTROL ? VV_CONTROL : 0u) |
        (flags & OPTION ? VV_ALT : 0u) | (flags & COMMAND ? VV_SUPER : 0u) | (flags & CAPS ? VV_CAPS : 0u) |
        (flags & FN ? VV_FUNCTION : 0u);
}

static uint32_t character(id event, Ulong flags) {
    const char *text = vv_objc_text(M1(id, event, "charactersByApplyingModifiers:", Ulong, flags));
    return text && *text ? vv_utf8(&text) : 0;
}

static bool ascii(uint32_t c) { return c > ' ' && c < 127; }

static VividKeyboardKey special(unsigned code) {
    static const unsigned short keys[128] = {
        [36] = VV_ENTER, [48] = VV_TAB, [49] = VV_SPACE, [51] = VV_BACKSPACE, [53] = VV_ESCAPE,
        [76] = VV_ENTER, [110] = VV_MENU_KEY, [114] = VV_INSERT, [115] = VV_HOME, [116] = VV_PAGE_UP,
        [117] = VV_DELETE, [119] = VV_END, [121] = VV_PAGE_DOWN, [123] = VV_LEFT, [124] = VV_RIGHT,
        [125] = VV_DOWN, [126] = VV_UP, [122] = VV_F1, [120] = VV_F2, [99] = VV_F3, [118] = VV_F4,
        [96] = VV_F5, [97] = VV_F6, [98] = VV_F7, [100] = VV_F8, [101] = VV_F9, [109] = VV_F10,
        [103] = VV_F11, [111] = VV_F12, [105] = VV_F13, [107] = VV_F14, [113] = VV_F15, [106] = VV_F16,
        [64] = VV_F17, [79] = VV_F18, [80] = VV_F19, [90] = VV_F20,
    };
    return (VividKeyboardKey)(code < 128 ? keys[code] : 0);
}

static const char places[] = "asdfhgzxcv\0bqweryt123465=97-80]ou[ip\0lj'k;\\,/nm.\0\0`";

VividKeystroke mac_stroke(const MacApp *app, id event) {
    enum { LEVELS = SHIFT | OPTION };
    const unsigned code = M0(unsigned short, event, "keyCode");
    const Ulong flags = M0(Ulong, event, "modifierFlags");
    /* The system also sets Fn for arrows, function keys and others that share a key on small keyboards. */
    const unsigned mods = mac_modifiers(flags) & ~(unsigned)VV_CAPS, bare = mods & ~(unsigned)VV_FUNCTION;
    const VividKeyboardKey named = special(code);
    VividKeystroke k = {.key = named, .modifiers = bare, .repeat = M0(BOOL, event, "isARepeat")};
    if (named && named != VV_SPACE) return k;
    if (!app->method && !(mods & (VV_SUPER | VV_CONTROL))) k.text = vv_objc_text(M0(id, event, "characters"));
    if (!k.text || (unsigned char)*k.text < ' ' || *k.text == 127) k.text = "";
    if (named) return k;
    /* Layouts without Latin letters give them while Command is down, and some move them. */
    const uint32_t plain = character(event, 0), latin = character(event, COMMAND);
    const bool command = ascii(latin) && (flags & COMMAND || !ascii(plain));
    k.modifiers = mods;
    k.key = vv_character(command ? latin : plain);
    k.base = command && ascii(plain) ? 0 : plain;
    k.typed = character(event, (flags & LEVELS) | (command ? COMMAND : 0));
    k.position = (VividKeyboardKey)(code < sizeof(places) - 1 ? places[code] : 0);
    return k;
}

uint32_t mac_key_at(void *data, VividKeyboardKey us) {
    (void)data;
    for (unsigned short code = 0; code < sizeof(places) - 1; ++code) {
        if (!places[code] || places[code] != (char)us || us >= 127) continue;
        id none = vv_objc_string("");
        id event =
            ((id (*)(id, SEL, Ulong, CGPoint, Ulong, double, long, id, id, id, BOOL,
            unsigned short))objc_msgSend)(CLASS("NSEvent"),
            SEL("keyEventWithType:location:modifierFlags:timestamp:windowNumber:context:characters:"
                                  "charactersIgnoringModifiers:isARepeat:keyCode:"),
            10, CGPointZero, 0, 0, 0, nil, none, none, NO, code);
        return event ? character(event, 0) : 0;
    }
    return 0;
}

static id source(const MacApp *app) {
    id context = app->count ? M0(id, app->windows[0]->view, "inputContext") : nil;
    return context ? M0(id, context, "selectedKeyboardInputSource") : nil;
}

bool mac_keyboard(void *data, VividKeyboardLayout *out) {
    id from = source(data);
    const char *known = vv_objc_text(from);
    if (!known) return false;
    const char *name = vv_objc_text(M1(id, CLASS("NSTextInputContext"),
        "localizedNameForInputSource:", id, from));
    vv_layout_set(out, known, name);
    return true;
}

/* The system also sends this when only the window changed. */
void mac_keyboard_changed(MacApp *app) {
    VividKeyboardLayout now = {0};
    if (!mac_keyboard(app, &now)) return;
    const uint64_t hash = vv_hash(1, now.id, strlen(now.id)), before = app->source_id;
    if (hash == before) return;
    app->source_id = hash;
    app->method = strstr(now.id, "inputmethod") != NULL;
    if (before) vv_keyboard_changed(app->hub);
}

static id released(id event) {
    id window = M0(id, M0(id, CLASS("NSApplication"), "sharedApplication"), "keyWindow");
    if (!(M0(Ulong, event, "modifierFlags") & COMMAND) || !mac_window_owner(window)) return event;
    M1(void, window, "sendEvent:", id, event);
    return nil;
}

void mac_releases(MacApp *app, bool watch) {
    enum { KEY_UP = 1 << 11 };
    if (app->releases) M1(void, CLASS("NSEvent"), "removeMonitor:", id, app->releases);
    app->releases = !watch ? nil : M2(id, CLASS("NSEvent"), "addLocalMonitorForEventsMatchingMask:handler:",
        Ulong, id, KEY_UP, (id)^(id event) { return released(event); });
}

static bool hidden;

void mac_show_cursor(void) { if (hidden) mac_set_cursor(VV_CURSOR_ARROW); }

void mac_set_cursor(VividCursor cursor) {
    static const char *const names[] = {
        [VV_CURSOR_AUTO] = "arrowCursor", [VV_CURSOR_ARROW] = "arrowCursor", [VV_CURSOR_TEXT] = "IBeamCursor",
        [VV_CURSOR_CROSSHAIR] = "crosshairCursor", [VV_CURSOR_GRABBING] = "closedHandCursor",
        [VV_CURSOR_GRAB] = "openHandCursor", [VV_CURSOR_POINTER] = "pointingHandCursor",
        [VV_CURSOR_WEST] = "resizeLeftCursor", [VV_CURSOR_EAST] = "resizeRightCursor",
        [VV_CURSOR_EASTWEST] = "resizeLeftRightCursor", [VV_CURSOR_NORTH] = "resizeUpCursor",
        [VV_CURSOR_SOUTH] = "resizeDownCursor", [VV_CURSOR_NORTHSOUTH] = "resizeUpDownCursor",
        [VV_CURSOR_NESW] = "_windowResizeNorthEastSouthWestCursor",
        [VV_CURSOR_NWSE] = "_windowResizeNorthWestSouthEastCursor",
        [VV_CURSOR_COLUMN] = "resizeLeftRightCursor", [VV_CURSOR_ROW] = "resizeUpDownCursor",
        [VV_CURSOR_VERTICAL_TEXT] = "IBeamCursorForVerticalLayout",
        [VV_CURSOR_FORBIDDEN] = "operationNotAllowedCursor", [VV_CURSOR_ALIAS] = "dragLinkCursor",
        [VV_CURSOR_COPY] = "dragCopyCursor", [VV_CURSOR_MENU] = "contextualMenuCursor",
        [VV_CURSOR_NONE] = NULL,
    };
    const bool hide = cursor == VV_CURSOR_NONE;
    if (hide != hidden) { M0(void, CLASS("NSCursor"), hide ? "hide" : "unhide"); hidden = hide; }
    if (hide || (unsigned)cursor >= sizeof(names) / sizeof(*names)) return;
    const char *name = names[cursor];
    if (!M1(BOOL, CLASS("NSCursor"), "respondsToSelector:", SEL, SEL(name))) name = "arrowCursor";
    M0(void, M0(id, CLASS("NSCursor"), name), "set");
}
#else
typedef int vivid_key_mac_unused;
#endif
