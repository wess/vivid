#if defined(_WIN32)
#include "../src/platform/win/host.h"
#elif defined(__linux__)
#include <X11/keysym.h>
#include <poll.h>
#include <unistd.h>
#include "../src/platform/linux/x11/x11.h"
#endif

#include "check.h"

#include "../src/internal.h"

/* Without a native host, as in the headless library, there is nothing to check. */

enum { SAVE = 1, OPEN, REFUSED, PLACE };
typedef struct {
    VividEditor *editor;
    char text[64], marked[64];
    VividEvent key, wheel, down;
    unsigned invoked[8], keys, layouts;
} State;
static State s;
static Vivid *window;
static bool ran;

static bool field(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui; (void)context;
    if (e->kind == VV_COMPOSE) snprintf(s.marked, sizeof(s.marked), "%s", e->text);
    if (e->kind == VV_TEXT_INPUT) { snprintf(s.text, sizeof(s.text), "%s", e->text); s.marked[0] = 0; }
    return e->kind == VV_COMPOSE || e->kind == VV_TEXT_INPUT;
}

static void view(Vivid *ui, const void *data) {
    (void)data;
    const VividInput in = {.text = "ab😀cd", .start = 6, .end = 7, .caret = {5, 0, 1, 10}};
    VV_NODE(ui, VV_ROOT, .key = "editor", .role = VV_TEXTBOX, .editor = s.editor, .scope = "editor",
        .width = 200, .height = 30);
    VV_NODE(ui, VV_ROOT, .key = "field", .focusable = true, .input = &in, .handler = field,
        .width = 200, .height = 30);
    VV_NODE(ui, VV_ROOT, .key = "list", .focusable = true, .width = 200, .height = 30,
        .listen = VV_LISTEN(VV_WHEEL) | VV_LISTEN(VV_POINTER_DOWN));
}

static void started(Vivid *ui);
static bool update(void *data, VividEvent e) {
    (void)data;
    if (e.kind == VV_TIMER) started(e.ui);
    e.text = NULL;
    if (e.kind == VV_KEY_DOWN) { s.key = e; s.keys++; }
    if (e.kind == VV_WHEEL) s.wheel = e;
    if (e.kind == VV_POINTER_DOWN) s.down = e;
    if (e.kind == VV_KEYBOARD) s.layouts++;
    if (e.kind != VV_INVOKE) return false;
    s.invoked[e.action % 8]++;
    return e.action != REFUSED;
}

static bool holds(const char *want) {
    const char *text = vivid_editor_text(s.editor);
    if (strcmp(text, want)) fprintf(stderr, "holds \"%s\", not \"%s\"\n", text, want);
    const bool same = !strcmp(text, want);
    vivid_editor_set(s.editor, "");
    return same;
}

static void run(void);
#if defined(__APPLE__)
#include "native/mac.h"
#elif defined(_WIN32)
#include "native/win.h"
#elif defined(__linux__)
#include "native/x11.h"
#endif
#if !defined(__linux__)
static void started(Vivid *ui) { (void)ui; }
#endif

static void run(void) {
    if (!window || ran) return;
    ran = true;
    vivid_frame(window, 400, 300, 1, vv_now());
    play(window);
    vivid_window(window, VV_APP_QUIT);
}

int main(void) {
    s.editor = vivid_editor((VividEditorOptions){0});
    window = vivid_create(&(VividApp){.view = view, .update = update, .hidden = true, .unfocused = true}, &s);
    soon();
    const int result = vv_native(window, 0);
    if (!ran) fputs("Native: no window\n", stderr);
    CHECK(ran ? result == 0 : result != 0);
    vivid_destroy(window);
    vivid_editor_free(s.editor);
    return REPORT("Native");
}
