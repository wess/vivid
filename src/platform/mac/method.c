#if defined(__APPLE__)
#include "host.h"

#define NOTHING ((Ulong)0x7fffffffffffffff)

static id plain(id text) {
    return M1(BOOL, text, "isKindOfClass:", id, CLASS("NSAttributedString")) ? M0(id, text, "string") : text;
}

static Ulong units(const char *text, size_t bytes) {
    Ulong n = 0;
    for (const char *p = text, *end = text + bytes; p < end;) n += vv_utf8(&p) > 0xffff ? 2 : 1;
    return n;
}

static size_t offset(const char *text, size_t from, Ulong count) {
    const char *p = text + from;
    for (Ulong n = 0; *p && n < count;) n += vv_utf8(&p) > 0xffff ? 2 : 1;
    return (size_t)(p - text);
}

/* Counting units would walk from the start of the text, so large documents use the caret's line. */
static size_t origin(const VvTextTarget *t) {
    size_t at = t->selection.head;
    if (t->bytes < 65536) return 0;
    while (at && t->text[at - 1] != '\n') at--;
    return at;
}

static bool target(id self, VvTextTarget *t) {
    Vivid *ui = mac_view_ui(self);
    *t = (VvTextTarget){0};
    if (ui) vv_text_fresh(ui);
    return ui && vv_text_target(ui, t) && !t->secret;
}

static void insert(id self, SEL command, id text, Range range) {
    (void)command;
    Vivid *ui = mac_view_ui(self);
    const char *utf8 = ui ? vv_objc_text(plain(text)) : NULL;
    VvTextTarget t;
    if (!utf8) return;
    mac_view_window(self)->marked = false;
    if (target(self, &t) && range.location != NOTHING && !t.marking) {
        const size_t from = offset(t.text, origin(&t), range.location);
        vv_text_replace(ui, utf8, from, offset(t.text, from, range.length));
    } else vivid_text(ui, utf8);
}

static void insert_plain(id self, SEL command, id text) { insert(self, command, text, (Range){NOTHING, 0}); }

static void mark(id self, SEL command, id text, Range selected, Range range) {
    (void)command; (void)range;
    Vivid *ui = mac_view_ui(self);
    const char *utf8 = ui ? vv_objc_text(plain(text)) : NULL;
    if (!utf8) return;
    const size_t start = offset(utf8, 0, selected.location == NOTHING ? 0 : selected.location);
    mac_view_window(self)->marked = vivid_compose(ui, utf8, start, offset(utf8, start, selected.length)) &&
        *utf8;
}

static void unmark(id self, SEL command) {
    (void)command;
    Vivid *ui = mac_view_ui(self);
    char *kept = ui ? vv_marked(ui) : NULL;
    if (ui) mac_view_window(self)->marked = false;
    if (kept) vivid_text(ui, kept);
}

static Range range_of(const VvTextTarget *t, VividRange r) {
    const size_t from = origin(t), low = r.anchor < r.head ? r.anchor : r.head;
    const size_t high = r.anchor < r.head ? r.head : r.anchor, start = low > from ? low : from;
    return (Range){units(t->text + from, start - from),
        high > start ? units(t->text + start, high - start) : 0};
}

static Range selected_range(id self, SEL command) {
    (void)command;
    VvTextTarget t;
    return target(self, &t) ? range_of(&t, t.selection) : (Range){0, 0};
}

static Range marked_range(id self, SEL command) {
    (void)command;
    VvTextTarget t;
    if (!target(self, &t) || !t.marking) return (Range){NOTHING, 0};
    if (t.marked.anchor != t.marked.head) return range_of(&t, t.marked);
    const char *text = vv_marked(mac_view_ui(self));
    return (Range){range_of(&t, t.selection).location, text ? units(text, strlen(text)) : 1};
}

static BOOL has_marked(id self, SEL command) { return marked_range(self, command).length > 0; }

static id substring(id self, SEL command, Range range, Range *actual) {
    (void)command;
    VvTextTarget t;
    if (!target(self, &t) || range.location == NOTHING) return nil;
    const size_t start = offset(t.text, origin(&t), range.location),
        end = offset(t.text, start, range.length);
    char *part = vv_string(&mac_view_ui(self)->arena, t.text + start, end - start);
    if (!part) return nil;
    if (actual) *actual = (Range){range.location, units(t.text + start, end - start)};
    id string = M1(id, M0(id, CLASS("NSAttributedString"), "alloc"), "initWithString:",
        id, vv_objc_string(part));
    return M0(id, string, "autorelease");
}

static id attributes(id self, SEL command) {
    (void)self; (void)command;
    return M0(id, CLASS("NSArray"), "array");
}

static CGRect first_rect(id self, SEL command, Range range, Range *actual) {
    (void)command;
    if (actual) *actual = range;
    MacWindow *w = mac_view_window(self);
    Vivid *ui = mac_view_ui(self);
    if (!ui || !ui->caret_live) return CGRectZero;
    const CGRect frame = vv_objc_rect(self, "frame");
    CGRect r = CGRectMake(ui->caret.x, frame.size.height - ui->caret.y - ui->caret.h,
        ui->caret.w, ui->caret.h);
    return vv_objc_rect1(w->window, "convertRectToScreen:", r);
}

static Ulong index_at(id self, SEL command, CGPoint point) {
    (void)command;
    Vivid *ui = mac_view_ui(self);
    VvTextTarget t;
    if (!ui) return NOTHING;
    const CGRect in = vv_objc_rect1(mac_view_window(self)->window, "convertRectFromScreen:",
        CGRectMake(point.x, point.y, 0, 0));
    const CGPoint p = M2(CGPoint, self, "convertPoint:fromView:", CGPoint, id, in.origin, nil);
    const size_t at = vv_editor_under(ui, (VividPoint){(float)p.x, (float)p.y});
    if (at == SIZE_MAX || !vv_text_target(ui, &t)) return NOTHING;
    const size_t from = origin(&t);
    return at < from ? NOTHING : units(t.text + from, at - from);
}

static void passed(id self, SEL command, SEL action) {
    (void)command; (void)action;
    MacWindow *w = mac_view_window(self);
    if (w) w->command = true;
}

void mac_settle(MacWindow *w) {
    if (!w->marked) return;
    w->marked = false;
    M0(void, M0(id, w->view, "inputContext"), "discardMarkedText");
}

#define ADD(name, function, types) ok &= class_addMethod(c, SEL(name), (IMP)(void (*)(void))(function), types)

bool mac_method_register(Class c) {
    bool ok = true;
    Protocol *text = objc_getProtocol("NSTextInputClient");
    if (text) class_addProtocol(c, text);
    ADD("insertText:", insert_plain, "v@:@");
    ADD("insertText:replacementRange:", insert, "v@:@{_NSRange=QQ}");
    ADD("setMarkedText:selectedRange:replacementRange:", mark, "v@:@{_NSRange=QQ}{_NSRange=QQ}");
    ADD("unmarkText", unmark, "v@:");
    ADD("selectedRange", selected_range, "{_NSRange=QQ}@:");
    ADD("markedRange", marked_range, "{_NSRange=QQ}@:");
    ADD("hasMarkedText", has_marked, "c@:");
    ADD("attributedSubstringForProposedRange:actualRange:", substring, "@@:{_NSRange=QQ}^{_NSRange=QQ}");
    ADD("validAttributesForMarkedText", attributes, "@@:");
    ADD("firstRectForCharacterRange:actualRange:", first_rect,
        "{CGRect={CGPoint=dd}{CGSize=dd}}@:{_NSRange=QQ}^{_NSRange=QQ}");
    ADD("characterIndexForPoint:", index_at, "Q@:{CGPoint=dd}");
    ADD("doCommandBySelector:", passed, "v@::");
    return ok;
}
#else
typedef int vivid_method_mac_unused;
#endif
