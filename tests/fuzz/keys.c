#include "../../src/internal.h"

#define NEED(condition) \
    do { if (!(condition)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); abort(); } } while (0)

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

typedef struct { const uint8_t *at, *end; } Bytes;
static struct {
    Bytes in;
    VividEditor *editor;
    char field[64];
    unsigned shape, depth;
    double now;
} s;

static unsigned take(void) { return s.in.at < s.in.end ? *s.in.at++ : 0; }
static void step(Vivid *ui);

static bool reply(Vivid *ui) {
    const unsigned what = take();
    if (what > 200 && s.depth < 3) { s.depth++; step(ui); s.depth--; }
    return what & 1;
}

static bool handler(Vivid *ui, const VividEvent *e, void *context) {
    (void)context;
    NEED(e->kind != VV_TEXT_INPUT || e->text);
    NEED(e->kind != VV_COMPOSE || (e->text && e->start <= e->end && e->end <= strlen(e->text)));
    NEED(!e->replace || (e->start <= e->end && e->end <= strlen(s.field)));
    return reply(ui);
}

static bool update(void *state, VividEvent e) { (void)state; return reply(e.ui); }

static void view(Vivid *ui, const void *state) {
    (void)state;
    const unsigned m = s.shape;
    const VividInput in = {.text = s.field, .start = m % 7, .end = m % 11, .mark_start = m % 5,
        .mark_end = m % 13, .secret = (m & 48) == 48};
    const uint64_t all = VV_LISTEN(VV_KEY_BEFORE) | VV_LISTEN(VV_KEY_AFTER) | VV_LISTEN(VV_FOCUS_LOST) |
        VV_LISTEN(VV_OUTSIDE) | VV_LISTEN(VV_OUTSIDE_UP);
    const uint64_t capture = VV_LISTEN(VV_KEY_DOWN) | VV_LISTEN(VV_INVOKE) | VV_LISTEN(VV_POINTER_DOWN) |
        VV_LISTEN(VV_TEXT_INPUT) | VV_LISTEN(VV_WHEEL);
    VividBinding found[2];
    vivid_bindings(ui, (VividBindingQuery){.active = true, .focus = vivid_key(m & 1 ? "field" : "ok")}, found,
        2);
    const VividId page = VV_NODE(ui, VV_ROOT, .key = "page", .scope = "page", .handler = handler,
        .capture = m & 1 ? capture : 0, .listen = m & 2 ? all : 0);
    if (m & 4)
        VV_NODE(ui, page, .key = "editor", .scope = "editor", .role = VV_TEXTBOX, .editor = s.editor,
            .width = 100, .height = 20, .disabled = (m & 192) == 192);
    if (m & 8)
        VV_NODE(ui, page, .key = "field", .scope = "field a", .focusable = true, .input = &in,
            .handler = handler, .width = 100, .height = 20);
    VV_NODE(ui, page, .key = "button", .role = VV_BUTTON, .action = 3, .width = 50, .height = 20, .drag = "x",
        .drag_cursor = VV_CURSOR_ALIAS);
    if (m & 64) {
        const VividId box = VV_NODE(ui, page, .key = "dialog", .layer = 1, .trap = true, .action = 4,
            .scope = "dialog", .tab_group = true, .width = 80, .height = 40);
        VV_NODE(ui, box, .key = "ok", .role = VV_BUTTON, .action = 5, .tab_index = (int)(m % 3) - 1,
            .width = 30, .height = 20);
    }
}

static const char *word(char out[24]) {
    const unsigned n = take() % 24;
    for (unsigned i = 0; i < n; ++i) if (!(out[i] = (char)take())) out[i] = 'j';
    out[n] = 0;
    return out;
}

static void step(Vivid *ui) {
    static const char *const keys[] = {"j k", "j", "k j k", "shift shift", "ctrl-k a", "escape j",
        "ctrl-ö", "é", "enter", "alt"};
    static const char *const scopes[] = {NULL, "editor", "page > field", "!dialog",
        "a && !editor", "dialog || page"};
    static const char *const names[] = {"editor", "field", "button", "ok"};
    static const uint8_t pressed[] = {'j', 'k', 'a', VV_ESCAPE, VV_ENTER, VV_TAB, VV_BACKSPACE, VV_SPACE};
    const unsigned what = take(), more = take();
    char text[24];
    switch (what % 20) {
        case 0: case 1: case 2: {
            const VividKeystroke k = {.key = (VividKeyboardKey)pressed[more % 8],
                .modifiers = more >> 3 & 15 ? 0 : take() & 31, .repeat = more & 128,
                .text = more % 3 ? NULL : word(text)};
            if (!vivid_keystroke(ui, k) && k.text) vivid_text(ui, k.text);
            break;
        }
        case 3:
            vivid_keystroke(ui, (VividKeystroke){.key = (VividKeyboardKey)take(), .base = more * 7,
                .typed = take() * 5, .position = (VividKeyboardKey)take(), .modifiers = take()});
        break;
        case 4: vivid_modifiers(ui, more & 63); break;
        case 5: vivid_modifiers(ui, 0); break;
        case 6:
            vivid_bind_with(ui, (VividBinding){.keys = keys[more % 10],
                .action = more & 128 ? VV_NO_ACTION : 1 + more % 5, .scope = scopes[take() % 6],
                .argument = take(), .position = more & 64});
        break;
        case 7:
            { char where[24]; const char *a = word(text), *b = word(where);
                vivid_bind(ui, a, 1 + more % 5, b); break; }
        case 8: if (more & 1) vivid_unbind_all(ui); else vivid_unbind(ui, more % 8); break;
        case 9: vivid_poll(ui, s.now += more / 100.0); break;
        case 10: s.shape = more; if (!vv_busy(ui)) vivid_frame(ui, 200, 150, 1, s.now += 0.01); break;
        case 11: vivid_focus(ui, names[more % 4]); break;
        case 12:
            { const size_t from = take(), to = take();
                vivid_compose(ui, word(text), more & 1 ? SIZE_MAX - from : from, to); break; }
        case 13: vivid_text(ui, word(text)); break;
        case 14:
            { const size_t from = take(), to = take();
                vv_text_replace(ui, word(text), more & 1 ? SIZE_MAX - from : from, to); break; }
        case 15: vv_text_erase(ui, more & 1 ? SIZE_MAX : take(), more & 2 ? SIZE_MAX : take()); break;
        case 16:
            vivid_mouse(ui, (VividPointer){.kind = more & 1 ? VV_POINTER_DOWN : more & 2 ? VV_POINTER_UP :
                VV_POINTER_MOVE, .x = (float)take(), .y = (float)take(), .button = VV_PRIMARY});
        break;
        case 17:
            vivid_scroll_with(ui, (VividWheel){.x = (float)take(), .y = (float)take(),
                .dy = (float)more - 128, .precise = more & 1, .phase = (VividPhase)(more % 5)});
        break;
        case 18: vv_activate(ui, more & 1); break;
        default: {
            VividBinding found[4];
            const size_t n = vivid_bindings(ui, (VividBindingQuery){.keys = more & 1 ? word(text) : NULL,
                .waiting = more & 2, .active = more & 4, .action = more >> 5}, found, 4);
            for (size_t i = 0; i < n && i < 4; ++i) {
                VvStroke back[VV_CHORD];
                NEED(found[i].keys && vv_parse_strokes(found[i].keys, back));
            }
            const char *left = vivid_waiting(ui);
            NEED(!left == !ui->waiting.count);
            char *marked = vv_busy(ui) ? NULL : vv_marked(ui);
            NEED(!marked || *marked);
        }
    }
    NEED(ui->waiting.count < VV_CHORD);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&s, 0, sizeof(s));
    s.in = (Bytes){data, data + size};
    s.editor = vivid_editor((VividEditorOptions){0});
    s.shape = 12;
    snprintf(s.field, sizeof(s.field), "a\xc3\xa9\xf0\x9f\x98\x80 text");
    Vivid *ui = s.editor ? vivid_create(&(VividApp){.view = view, .update = update}, NULL) : NULL;
    if (ui) vivid_frame(ui, 200, 150, 1, s.now += 0.01);
    while (ui && s.in.at < s.in.end) step(ui);
    vivid_destroy(ui);
    vivid_editor_free(s.editor);
    return 0;
}
