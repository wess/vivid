#include <vivid/layout.h>

#include <string.h>

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); return 1; } } while (0)

enum { UNDER = 1, ABOVE, FIELD, SCROLL, SLIDER };
typedef struct { VividEvent event; unsigned updates; bool animate; } State;

static bool update(void *state, VividEvent event) {
    State *s = state;
    s->event = event;
    s->updates++;
    return true;
}

static void view(Vivid *ui, const void *state) {
    const State *s = state;
    VividId root = VV_NODE(ui, VV_ROOT, .width = VV_FILL, .height = VV_FILL, .flow = VV_OVERLAY);
    VividId layer = VV_NODE(ui, root, .width = VV_FILL, .height = VV_FILL);
    VV_NODE(ui, root, .key = "front", .role = VV_BUTTON, .action = ABOVE, .width = 80, .height = 30,
            .absolute = true, .x = 10, .y = 10);
    VV_NODE(ui, layer, .key = "under", .role = VV_BUTTON, .action = UNDER, .width = 90, .height = 40);
    VV_NODE(ui, layer, .key = "field", .role = VV_TEXTBOX, .action = FIELD, .width = 120, .height = 34,
            .text = "café", .ink = VV_COLOR(0xffffff));
    VividId scroll = VV_NODE(ui, layer, .key = "scroll", .role = VV_SCROLL, .action = SCROLL,
                             .width = 150, .height = 60);
    VV_NODE(ui, scroll, .width = 150, .height = 170, .fill = VV_COLOR(0xffaa55));
    VV_NODE(ui, root, .role = VV_SLIDER, .key = "slider", .action = SLIDER, .width = 100, .height = 30,
            .absolute = true, .x = 100, .y = 0, .value = 0.25f);
    float spring = vivid_spring(ui, vivid_key("testspring"), s->animate ? 1 : 0, 0.2f);
    VV_NODE(ui, root, .width = 10 + spring, .height = 10, .absolute = true, .x = 250,
            .fill = VV_COLOR(0x121d33));
}

static void overfull(Vivid *ui, const void *state) {
    (void)state;
    for (unsigned i = 0; i < 12; ++i)
        VV_NODE(ui, VV_ROOT, .width = 20, .height = 4, .fill = VV_COLOR(0x111111));
}

static void whitespace(Vivid *ui, const void *state) {
    (void)state;
    VV_TEXT(ui, VV_ROOT, "x x", .font_size = 16, .ink = VV_COLOR(0xffffff));
}

static void actions(Vivid *ui, VividId parent) {
    Row(.gap = 5) {
        Button("", .key = "first", .action = UNDER, .width = 40, .height = 20);
        Button("", .key = "second", .action = ABOVE, .width = 40, .height = 20);
    }
}

static void blocks(Vivid *ui, const void *state) {
    const State *s = state;
    Column(.padding = 6, .gap = 4) {
        if (s->animate) Text("Hidden");
        else Text("Blocks", .height = 20);
        actions(ui, parent);
        Row();
        Column(.width = 10, .height = 10);
    }
}

int main(void) {
    State s = {0};
    VividApp app = {.view = view, .update = update};
    Vivid *ui = vivid_create(&app, &s);
    CHECK(ui && vivid_frame(ui, 320, 240, 1, 0));
    CHECK(!vivid_changed(ui));
    CHECK(vivid_pointer(ui, 20, 20, 1));
    CHECK(vivid_pointer(ui, 20, 20, 0));
    CHECK(s.event.action == ABOVE && s.event.kind == VV_PRESS);
    CHECK(vivid_focus(ui, "field"));
    CHECK(vivid_text(ui, "é"));
    CHECK(s.event.action == FIELD && s.event.kind == VV_TEXT_INPUT);
    CHECK(vivid_keyboard(ui, VV_TAB, VV_SHIFT));
    CHECK(vivid_focused(ui, "under"));
    CHECK(vivid_wheel(ui, 20, 90, 1000));
    CHECK(s.event.action == SCROLL && s.event.value == 110);
    CHECK(vivid_pointer(ui, 125, 15, 1));
    CHECK(s.event.action == SLIDER && s.event.value == 0.25f);
    CHECK(vivid_pointer(ui, 220, 15, -1));
    CHECK(s.event.value == 1);
    CHECK(vivid_pointer(ui, 220, 15, 0));
    CHECK(vivid_keyboard(ui, VV_LEFT, 0));
    CHECK(s.event.value > 0.19f && s.event.value < 0.21f);
    s.animate = true;
    CHECK(vivid_frame(ui, 320, 240, 1, 1.0 / 60));
    CHECK(vivid_changed(ui));
    for (unsigned i = 2; i < 100; ++i) CHECK(vivid_frame(ui, 320, 240, 1, i / 60.0));
    CHECK(!vivid_changed(ui));
    CHECK(vivid_stats(ui).nodes == 9 && !vivid_stats(ui).overflow);
    CHECK(vivid_frame(ui, 320, 240, 2, 2));
    CHECK(!vivid_stats(ui).overflow);
    vivid_destroy(ui);
    app = (VividApp){.view = overfull, .nodes = 7, .instances = 3};
    ui = vivid_create(&app, NULL);
    CHECK(ui && vivid_frame(ui, 320, 240, 1, 0));
    CHECK(vivid_stats(ui).nodes == 7 && vivid_stats(ui).instances == 3 && vivid_stats(ui).overflow);
    vivid_destroy(ui);
    app = (VividApp){.view = whitespace};
    ui = vivid_create(&app, NULL);
    CHECK(ui && vivid_frame(ui, 320, 240, 1, 0));
    CHECK(vivid_stats(ui).instances == 2);
    vivid_destroy(ui);
    app = (VividApp){.view = blocks, .update = update};
    ui = vivid_create(&app, &s);
    CHECK(ui && vivid_frame(ui, 320, 240, 1, 0));
    CHECK(vivid_stats(ui).nodes == 7 && !vivid_stats(ui).overflow);
    CHECK(vivid_stats(ui).instances > 0);
    CHECK(vivid_keyboard(ui, VV_TAB, 0) && vivid_focused(ui, "first"));
    CHECK(vivid_pointer(ui, 60, 36, 1) && vivid_pointer(ui, 60, 36, 0));
    CHECK(s.event.action == ABOVE && s.event.kind == VV_PRESS);
    vivid_destroy(ui);
    app.nodes = 4;
    ui = vivid_create(&app, &s);
    CHECK(ui && vivid_frame(ui, 320, 240, 1, 0));
    CHECK(vivid_stats(ui).nodes == 4 && vivid_stats(ui).overflow);
    CHECK(vivid_activate(ui, "first") && !vivid_activate(ui, "second"));
    vivid_destroy(ui);
    puts("Vivid core checks passed");
    return 0;
}
