#include "../check.h"

#include "../../src/kit/kit.h"

typedef struct { VividEditor *editor; bool late; } State;
static struct { unsigned link, change, late, color, invoke, told, seen; } dark, light;

static void count(Vivid *ui, unsigned *in_dark, unsigned *in_light) {
    ++*(vivid_theme(ui)->dark ? in_dark : in_light);
}

static bool linked(Vivid *ui, const VividEvent *e, void *context) {
    (void)context;
    if (e->kind == VV_PRESS) { count(ui, &dark.link, &light.link); vivid_invoke(ui, 7); }
    return e->kind == VV_PRESS;
}

static bool watched(Vivid *ui, const VividEvent *e, void *context) {
    (void)context;
    if (e->kind == VV_CHANGE) count(ui, &dark.change, &light.change);
    if (e->kind == VV_KEY_BEFORE) count(ui, &dark.seen, &light.seen);
    return false;
}

static bool later(Vivid *ui, const VividEvent *e, void *context) {
    (void)e; (void)context;
    count(ui, &dark.late, &light.late);
    return true;
}

static void colors(const VividEditor *e, size_t start, size_t end, void (*span)(void *, VividSpan),
                   void *sink, void *context) {
    (void)e; (void)start; (void)end; (void)span; (void)sink;
    count(*(Vivid **)context, &dark.color, &light.color);
}

static bool update(void *data, VividEvent e) {
    (void)data;
    if (e.kind == VV_INVOKE) count(e.ui, &dark.invoke, &light.invoke);
    if (e.kind == VV_CHANGE) count(e.ui, &dark.told, &light.told);
    return false;
}

static void view(Vivid *ui, const void *data) {
    static const VividSpan span = {.start = 0, .end = 4, .action = 1};
    const State *s = data;
    const VividTheme theme = vivid_theme_dark();
    const VividId parent = VV_ROOT;
    Themed(&theme) {
        VV_NODE(ui, parent, .key = "text", .text = "link", .spans = &span, .span_count = 1, .handler = linked,
            .absolute = true, .width = 100, .height = 20);
        VV_NODE(ui, parent, .key = "edit", .role = VV_TEXTBOX, .editor = s->editor, .action = 9,
            .handler = watched, .listen = VV_LISTEN(VV_KEY_BEFORE), .absolute = true, .y = 30,
            .width = 100, .height = 20);
        if (s->late) vv_send_after(ui, &(VvWire){.on = later}, (VividEvent){.kind = VV_CHANGE});
    }
}

int main(void) {
    State s = {.editor = vivid_editor((VividEditorOptions){0}), .late = true};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    vivid_theme_scheme(ui, VV_SCHEME_LIGHT);
    vivid_editor_highlight(s.editor, colors, &ui);
    vivid_editor_set(s.editor, "words");
    CHECK(vivid_frame(ui, 200, 100, 1, 1));
    CHECK(dark.late == 1 && !light.late);
    CHECK(dark.color && !light.color);
    vivid_pointer(ui, 5, 8, 1);
    vivid_pointer(ui, 5, 8, 0);
    CHECK(dark.link == 1 && !light.link);
    CHECK(!dark.invoke && light.invoke == 1);
    vivid_focus(ui, "edit");
    vivid_text(ui, "x");
    vv_editor_event(ui, vv_lookup(ui, vivid_key("edit")), &(VividEvent){.kind = VV_TEXT_INPUT,
        .ui = ui, .text = "y"});
    CHECK(dark.change == 2 && !light.change && !dark.told && light.told == 2);
    vivid_keyboard(ui, VV_LEFT, 0);
    CHECK(dark.seen == 1 && !light.seen);
    CHECK(!vivid_theme(ui)->dark);
    vivid_destroy(ui);
    vivid_editor_free(s.editor);
    return REPORT("Callbacks");
}
