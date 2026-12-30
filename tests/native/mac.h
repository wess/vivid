#include "../../src/platform/mac/objc.h"

enum { SHIFT = 1 << 17, CONTROL = 1 << 18, OPTION = 1 << 19, COMMAND = 1 << 20, FN = 1 << 23 };
enum { A = 0, S = 1, X = 7, C = 8, Z = 6, K = 40, J = 38, SLASH = 44, LEFT = 123,
    RETURN = 36, SPACE_BAR = 49 };

static id view_of(Vivid *ui) { return vivid_window_native(ui).view; }

static id key_event(Ulong type, unsigned short code, Ulong flags, bool repeat) {
    static double time = 100;
    const CGEventRef made = CGEventCreateKeyboardEvent(NULL, code, type == 10);
    CGEventSetFlags(made, flags);
    const char *text = vv_objc_text(M0(id, M1(id, CLASS("NSEvent"), "eventWithCGEvent:", CGEventRef, made),
        "characters"));
    CFRelease(made);
    return ((id (*)(id, SEL, Ulong, CGPoint, Ulong, double, long, id, id, id, BOOL,
        unsigned short))objc_msgSend)(CLASS("NSEvent"),
        SEL("keyEventWithType:location:modifierFlags:timestamp:windowNumber:context:characters:charactersIgnoringModifiers:isARepeat:keyCode:"),
        type, CGPointZero, flags, time += 1, 0, nil, vv_objc_string(text),
        vv_objc_string(text), repeat, code);
}

static bool strike(Vivid *ui, unsigned short code, Ulong flags, bool repeat) {
    id app = M0(id, CLASS("NSApplication"), "sharedApplication");
    M2(void, app, "postEvent:atStart:", id, BOOL, key_event(10, code, flags, repeat), YES);
    id e = M4(id, app, "nextEventMatchingMask:untilDate:inMode:dequeue:", Ulong, id, id, BOOL, 1ul << 10, nil,
              vv_objc_string("kCFRunLoopDefaultMode"), YES);
    if (!e) return false;
    if (M1(BOOL, view_of(ui), "performKeyEquivalent:", id, e)) return true;
    if (flags & COMMAND && M1(BOOL, M0(id, app, "mainMenu"), "performKeyEquivalent:", id, e)) return true;
    M1(void, view_of(ui), "keyDown:", id, e);
    return false;
}

static CGPoint inside(Vivid *ui, const char *key) {
    const VividRect r = rect_of(ui, key);
    return CGPointMake(r.x + 5, vv_objc_rect(view_of(ui), "frame").size.height - r.y - 5);
}

static id mouse_event(Ulong type, CGPoint at) {
    static double time = 1000;
    return ((id (*)(id, SEL, Ulong, CGPoint, Ulong, double, long, id, long, long,
        float))objc_msgSend)(CLASS("NSEvent"),
        SEL("mouseEventWithType:location:modifierFlags:timestamp:windowNumber:context:eventNumber:clickCount:pressure:"),
        type, at, 0, time += 1, 0, nil, 0, 1, 1);
}

static id wheel_event(CGPoint at, bool precise, int lines, long phase, long coasting) {
    const CGEventRef made = CGEventCreateScrollWheelEvent2(NULL,
        precise ? kCGScrollEventUnitPixel : kCGScrollEventUnitLine, 1, lines, 0, 0);
    CGEventSetLocation(made, CGPointMake(at.x, CGDisplayBounds(CGMainDisplayID()).size.height - at.y));
    CGEventSetIntegerValueField(made, 99, phase);
    CGEventSetIntegerValueField(made, 123, coasting);
    id e = M1(id, CLASS("NSEvent"), "eventWithCGEvent:", CGEventRef, made);
    CFRelease(made);
    return e;
}

static void keys(Vivid *ui) {
    vivid_bind(ui, "j k", SAVE, "editor");
    vivid_bind(ui, "cmd-j", REFUSED, NULL);
    vivid_menus(ui, (VividMenuItem[]){{.label = "File", .items = (VividMenuItem[]){{.label = "Refused",
        .action = REFUSED}, {.label = "Open", .action = OPEN, .shortcut = "cmd-k"},
        {.system = VV_MENU_COPY}}, .count = 3}}, 1);
    vivid_focus(ui, "editor");
    strike(ui, J, 0, false);
    CHECK(vivid_waiting(ui) && !vivid_editor_length(s.editor));
    strike(ui, X, 0, false);
    strike(ui, J, SHIFT, false);
    CHECK(holds("jxJ") && !s.invoked[SAVE]);
    strike(ui, J, 0, false);
    strike(ui, K, 0, false);
    CHECK(holds("") && s.invoked[SAVE] == 1);
    strike(ui, J, 0, false);
    for (int i = 0; i < 3; ++i) strike(ui, J, 0, true);
    strike(ui, SPACE_BAR, 0, false);
    CHECK(holds("jjjj "));
    strike(ui, J, COMMAND, false);
    CHECK(s.invoked[REFUSED] == 1 && s.keys == 1 && s.key.keyboard == 'j' &&
        s.key.modifiers == VV_SUPER && !s.key.repeat);
    strike(ui, K, COMMAND, true);
    CHECK(s.invoked[OPEN] == 1 && s.key.repeat);
    vivid_focus(ui, "list");
    s.keys = 0;
    strike(ui, C, COMMAND, false);
    CHECK(s.keys == 1 && s.key.keyboard == 'c');
    strike(ui, LEFT, FN, false);
    CHECK(s.key.keyboard == VV_LEFT && !s.key.modifiers);
    M1(void, view_of(ui), "keyUp:", id, key_event(11, J, 0, false));
}

static void layouts(Vivid *ui) {
    VividKeyboardLayout now;
    CHECK(vivid_keyboard_layout(ui, &now) && now.id[0] && now.name[0]);
    vivid_bind_with(ui, (VividBinding){.keys = "cmd-/", .action = PLACE, .position = true});
    CHECK(vivid_shortcut(ui, PLACE) != NULL);
    strike(ui, SLASH, COMMAND, false);
    CHECK(s.invoked[PLACE] == 1);
    if (strcmp(now.id, "com.apple.keylayout.US")) return;
    CHECK(!strcmp(vivid_shortcut(ui, PLACE), "⌘/"));
    for (const char *c = "asdfghjkl;'zxcvbnm,./qwertyuiop[]\\1234567890-=`"; *c; ++c)
        CHECK(ui->hub->host->key_at(ui->hub->host_data, (VividKeyboardKey)*c) == (uint32_t)*c);
}

static Range range(id view, const char *name) { return M0(Range, view, name); }

static void composing(Vivid *ui) {
    id view = view_of(ui);
    const Range nowhere = {(Ulong)0x7fffffffffffffff, 0};
    Range actual = {0};
    vivid_focus(ui, "field");
    CHECK(range(view, "selectedRange").location == 4 && range(view, "selectedRange").length == 1);
    CHECK(!M0(BOOL, view, "hasMarkedText"));
    M3(void, view, "setMarkedText:selectedRange:replacementRange:", id, Range, Range, vv_objc_string("にほ"),
        ((Range){1, 1}), nowhere);
    CHECK(!strcmp(s.marked, "にほ") && M0(BOOL, view, "hasMarkedText") &&
        range(view, "markedRange").location == 4 && range(view, "markedRange").length == 2);
    id part = M2(id, view, "attributedSubstringForProposedRange:actualRange:", Range, Range *,
        ((Range){2, 3}), &actual);
    CHECK(part && !strcmp(vv_objc_text(M0(id, part, "string")), "😀c") &&
        actual.location == 2 && actual.length == 3);
    M1(id, view, "attributedSubstringForProposedRange:actualRange:", Range, ((Range){1000, 1000}));
    M0(void, view, "unmarkText");
    CHECK(!strcmp(s.text, "にほ") && !*s.marked && !M0(BOOL, view, "hasMarkedText"));
    M2(void, view, "insertText:replacementRange:", id, Range, vv_objc_string("é"), nowhere);
    CHECK(!strcmp(s.text, "é"));
}

static void pointers(Vivid *ui) {
    const CGPoint at = inside(ui, "list");
    id view = view_of(ui), click = mouse_event(1, at);
    M1(BOOL, view, "acceptsFirstMouse:", id, click);
    M1(void, view, "mouseDown:", id, click);
    CHECK(s.down.kind == VV_POINTER_DOWN && s.down.first);
    M1(void, view, "mouseUp:", id, mouse_event(2, at));
    M1(void, view, "mouseDown:", id, mouse_event(1, at));
    CHECK(!s.down.first);
    M1(void, view, "mouseUp:", id, mouse_event(2, at));
    static const struct { bool precise; int lines; long phase, coasting; VividPhase want; } all[] = {
        {false, 1, 0, 0, VV_PHASE_NONE}, {true, 3, 1, 0, VV_PHASE_BEGAN}, {true, 3, 2, 0, VV_PHASE_MOVED},
            {true, 3, 4, 0, VV_PHASE_ENDED}, {true, 3, 0, 1, VV_PHASE_COASTING}, {true, 3, 0, 2,
            VV_PHASE_COASTING}, {true, 0, 0, 3, VV_PHASE_ENDED}};
    for (size_t i = 0; i < sizeof(all) / sizeof(*all); ++i) {
        s.wheel = (VividEvent){0};
        M1(void, view, "scrollWheel:", id, wheel_event(at, all[i].precise, all[i].lines,
            all[i].phase, all[i].coasting));
        if (s.wheel.phase != all[i].want) fprintf(stderr, "%zu: phase %d\n", i, (int)s.wheel.phase);
        CHECK(s.wheel.kind == VV_WHEEL && s.wheel.precise == all[i].precise && s.wheel.phase == all[i].want);
    }
}

static void play(Vivid *ui) {
    keys(ui);
    layouts(ui);
    composing(ui);
    pointers(ui);
}

static void tick(CFRunLoopTimerRef timer, void *data) { (void)timer; (void)data; run(); }

static void soon(void) {
    const CFRunLoopTimerRef timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 0.1,
        0.1, 0, 0, tick, NULL);
    CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
    CFRelease(timer);
}
