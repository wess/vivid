#include <vivid/kit.h>

typedef struct { float inside, after, painted, plain; bool dark, handled, broken; } Part;

static void remember(Vivid *ui, VividRect rect, void *context) {
    (void)rect;
    *(float *)context = vivid_theme(ui)->text_size[2];
}

static bool pressed(Vivid *ui, const VividEvent *event, void *context) {
    if (event->kind == VV_PRESS) *(bool *)context = vivid_theme(ui)->dark;
    return event->kind == VV_PRESS;
}

static void parted(Vivid *ui, const void *state) {
    Part *p = *(Part *const *)state;
    const VividTheme large = vivid_theme_scaled(vivid_theme(ui), 2), dark = vivid_theme_dark();
    const VividId parent = VV_ROOT;
    Column(.key = "all") {
        Label("Same", .key = "plain");
        Themed(&large) {
            p->inside = vivid_theme(ui)->text_size[2];
            Label("Same", .key = "large");
            VV_NODE(ui, parent, .width = 10, .height = 10, .paint = remember, .paint_context = &p->painted);
            Themed(&dark) {
                VV_NODE(ui, parent, .key = "press", .label = "Press", .role = VV_BUTTON, .action = 1,
                    .width = 40, .height = 20, .handler = pressed, .context = &p->handled);
                p->dark = vivid_theme(ui)->dark;
                if (p->broken) break;
            }
        }
        p->after = vivid_theme(ui)->text_size[2];
        VV_NODE(ui, parent, .width = 10, .height = 10, .paint = remember, .paint_context = &p->plain);
    }
}

static void parts(void) {
    Part part = {0}, *state = &part;
    Vivid *ui = vivid_create(&(VividApp){.title = "Part", .width = 400, .height = 300, .view = parted},
        &state);
    vivid_theme_scheme(ui, VV_SCHEME_LIGHT);
    for (unsigned round = 0; round < 2; ++round) {
        part = (Part){.broken = round};
        CHECK(vivid_frame(ui, 400, 300, 1, 1));
        const float usual = vivid_theme(ui)->text_size[2];
        CHECK(part.inside == usual * 2 && part.after == usual &&
            part.painted == usual * 2 && part.plain == usual);
        CHECK(part.dark && !vivid_theme(ui)->dark);
        VividRect a = {0}, b = {0};
        CHECK(vivid_rect(ui, vivid_key("plain"), &a) && vivid_rect(ui, vivid_key("large"), &b));
        CHECK(b.h > a.h * 1.8f && b.h < a.h * 2.2f);
        CHECK(vivid_activate(ui, "press") && part.handled);
        CHECK(!vivid_theme(ui)->dark);
    }
    CHECK(!vivid_theme_begin(ui, vivid_theme(ui)));
    CHECK(vivid_theme(ui)->text_size[2] == vivid_theme_light().text_size[2]);
    vivid_destroy(ui);
}
