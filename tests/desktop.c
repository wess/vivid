#include "check.h"

#include "../src/internal.h"
#include "../src/editor/view.h"

typedef struct {
    bool refuses;
    unsigned decorated, painted, scheme;
    float inset;
    VividPoint menu;
    char name[256];
    Vivid *active;
} Desk;

static bool decorate(void *data, Vivid *ui) {
    (void)ui;
    ((Desk *)data)->decorated++;
    return !((Desk *)data)->refuses;
}

static bool backdrop(void *data, Vivid *ui) {
    (void)ui;
    ((Desk *)data)->painted++;
    return !((Desk *)data)->refuses;
}

static bool inset(void *data, Vivid *ui, float points) {
    (void)ui;
    ((Desk *)data)->inset = points;
    return true;
}

static bool menu(void *data, Vivid *ui, VividPoint at) { (void)ui; ((Desk *)data)->menu = at; return true; }
static bool command(void *data, Vivid *ui, VividCommand c) { (void)data; (void)ui; (void)c; return true; }
static bool native(void *data, const Vivid *ui, VividNative *out) {
    (void)ui;
    *out = (VividNative){.kind = VV_NATIVE_X11, .id = 42};
    return !((const Desk *)data)->refuses;
}

static bool scheme(void *data, Vivid *ui, const char *name, unsigned action) {
    Desk *d = data;
    (void)ui;
    snprintf(d->name, sizeof(d->name), "%s", name);
    d->scheme = action;
    return true;
}

static char *helper(void *data, const char *name) {
    char *out = malloc(64);
    (void)data;
    if (out) snprintf(out, 64, "/app/%s", name);
    return out;
}

static size_t windows(void *data, Vivid **out, size_t capacity) {
    (void)data;
    if (capacity) out[0] = NULL;
    return 3;
}

static bool app_id(void *data, Vivid *ui, const char *id) {
    Desk *d = data;
    (void)ui;
    snprintf(d->name, sizeof(d->name), "%s", id);
    return true;
}

static Vivid *active(void *data) { return ((const Desk *)data)->active; }
static const VvHost focused = {.window_active = active, .window_app_id = app_id};
static const VvHost host = {
    .window_decorate = decorate, .window_backdrop = backdrop, .window_inset = inset, .window_menu = menu,
    .window = command, .window_native = native, .url_scheme = scheme, .helper = helper, .windows = windows,
};
static const VvHost bare = {0};

static void view(Vivid *ui, const void *data) { (void)ui; (void)data; }

static void frames(void) {
    Desk d = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    CHECK(vivid_window(ui, VV_WINDOW_ZOOM) &&
        vivid_window_decorations(ui).tiled == (VV_EDGE_LEFT | VV_EDGE_RIGHT | VV_EDGE_TOP | VV_EDGE_BOTTOM));
    CHECK(vivid_window_inset(ui, 12.4f) && vivid_window_decorations(ui).inset == 12);
    vv_adopt(ui->hub, &host, &d);
    CHECK(!vivid_window_decorations(ui).own && vivid_window_decorations(ui).menu &&
        vivid_window_decorations(ui).minimize);
    vivid_frame(ui, 300, 200, 1, 1);
    CHECK(vivid_window_decorate(ui, VV_FRAME_NONE) && ui->app.frame == VV_FRAME_NONE &&
        vivid_window_decorations(ui).own && vivid_changed(ui));
    CHECK(!vivid_window_decorate(ui, (VividFrame)3) && !vivid_window_decorate(ui, (VividFrame)-1) &&
        d.decorated == 1);

    const VividColor clear = {0, 0, 0, 0.5f};
    CHECK(vivid_window_backdrop(ui, VV_BACKDROP_BLURRED, clear) && ui->app.backdrop == VV_BACKDROP_BLURRED &&
        ui->app.clear.a == 0.5f);
    d.refuses = true;
    CHECK(!vivid_window_backdrop(ui, VV_BACKDROP_OPAQUE, (VividColor){1, 1, 1, 1}) && d.painted == 2);
    CHECK(ui->app.backdrop == VV_BACKDROP_BLURRED && ui->app.clear.a == 0.5f && ui->app.clear.r == 0);
    CHECK(!vivid_window_decorate(ui, VV_FRAME_SYSTEM) && ui->app.frame == VV_FRAME_NONE);
    CHECK(!vivid_window_backdrop(ui, (VividBackdrop)3, clear) && d.painted == 2);

    CHECK(vivid_window_inset(ui, 20.4f) && d.inset == 20 && !vivid_window_inset(ui, -1) &&
        !vivid_window_inset(ui, 257) && !vivid_window_inset(ui, NAN));
    CHECK(vivid_window_menu(ui, 3, 4) && d.menu.x == 3 && d.menu.y == 4 &&
        !vivid_window_menu(ui, INFINITY, 0) && !vivid_window_menu(ui, 0, NAN));

    CHECK(vivid_window_native(ui).kind == VV_NATIVE_NONE && !vivid_window_native(ui).id);
    d.refuses = false;
    CHECK(vivid_window_native(ui).kind == VV_NATIVE_X11 && vivid_window_native(ui).id == 42 &&
        vivid_window_native(NULL).kind == VV_NATIVE_NONE);
    Vivid *all[1] = {ui};
    CHECK(vivid_windows(ui, all, 1) == 3 && !all[0] && vivid_windows(ui, NULL, 5) == 3);

    CHECK(vivid_window(ui, VV_WINDOW_DRAG));
    ui->app.no_move = true;
    CHECK(!vivid_window(ui, VV_WINDOW_DRAG) && vivid_window(ui, VV_WINDOW_ZOOM));
    vv_adopt(ui->hub, &bare, NULL);
    CHECK(!vivid_window_decorate(ui, VV_FRAME_SYSTEM) && ui->app.frame == VV_FRAME_NONE &&
        !vivid_window_inset(ui, 1) && !vivid_window_menu(ui, 1, 1));
    CHECK(!vivid_window_decorations(ui).menu && !vivid_windows(ui, all, 1) &&
        !vivid_window_tabs(ui, NULL, 0) && !vivid_window_tab_group(ui, "a"));
    vivid_destroy(ui);
}

static void keyboard(void) {
    Desk d = {0};
    Vivid *a = vivid_create(&(VividApp){.view = view}, NULL),
        *b = vivid_open(a, &(VividApp){.view = view}, NULL);
    CHECK(!vivid_window_active(a) && !vivid_window_active(NULL));
    b->shown.active = true;
    CHECK(vivid_window_active(a) == b && vivid_window_active(b) == b);
    b->shown.hidden = true;
    CHECK(!vivid_window_active(a));
    b->shown = (VividWindowState){0};
    a->shown.active = true;
    CHECK(vivid_window_active(b) == a);
    vivid_destroy(b);
    CHECK(vivid_window_active(a) == a);
    vv_adopt(a->hub, &focused, &d);
    CHECK(!vivid_window_active(a));
    d.active = a;
    CHECK(vivid_window_active(a) == a);
    vivid_destroy(a);
}

static void names(void) {
    static const char *const bad[] = {"", "a\nb", "\x7f", "a\xff", "\xc3", "\xed\xa0\x80"};
    Desk d = {0};
    char large[257];
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    CHECK(!vivid_window_app_id(ui, "io.example.notes") && !strcmp(vivid_window_native(ui).compositor, ""));
    vv_adopt(ui->hub, &focused, &d);
    CHECK(vivid_window_app_id(ui, "io.example.notes") && !strcmp(d.name, "io.example.notes"));
    CHECK(vivid_window_app_id(ui, "Caf\xc3\xa9 1") && !strcmp(d.name, "Caf\xc3\xa9 1"));
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); ++i) CHECK(!vivid_window_app_id(ui, bad[i]));
    memset(large, 'x', 256);
    large[256] = 0;
    CHECK(!vivid_window_app_id(ui, large) && !vivid_window_app_id(ui, NULL) &&
        !vivid_window_app_id(NULL, "a") && !strcmp(d.name, "Caf\xc3\xa9 1"));
    large[255] = 0;
    CHECK(vivid_window_app_id(ui, large) && strlen(d.name) == 255);
    vv_adopt(ui->hub, &host, &d);
    CHECK(!strcmp(vivid_window_native(ui).compositor, "X11") &&
        !strcmp(vivid_window_native(NULL).compositor, ""));
    vv_adopt(ui->hub, &bare, NULL);
    vivid_destroy(ui);
}

static void displays(void) {
    VividDisplay a = {0}, b = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    CHECK(vivid_displays(ui, &a, 1) == 1 && vivid_window_display(ui, &b) &&
        strlen(a.id) == 36 && !strcmp(a.id, b.id));
    CHECK(!vivid_window_display(NULL, &b) && !vivid_window_display(ui, NULL));
    vivid_destroy(ui);
    char one[40], again[40], two[40], none[40] = "x";
    vv_display_id(one, "Dell U2720Q 1234");
    vv_display_id(again, "Dell U2720Q 1234");
    vv_display_id(two, "Dell U2720Q 1235");
    vv_display_id(none, "");
    CHECK(!strcmp(one, again) && strcmp(one, two) && !*none);
    CHECK(one[8] == '-' && one[13] == '-' && one[14] == '8' && one[18] == '-' &&
        strchr("89AB", one[19]) && one[23] == '-');
    CHECK(strspn(one, "0123456789ABCDEF-") == 36);
}

static unsigned changes;
static bool heard(void *data, VividEvent e) { (void)data; changes += e.kind == VV_APPEARANCE; return false; }
static void scrollbars(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = heard}, NULL);
    Vivid *other = vivid_open(ui, &(VividApp){.view = view, .update = heard}, NULL);
    CHECK(!vivid_scrollbars_hide(ui) && !vivid_scrollbars_hide(NULL));
    vv_scrollbars(ui->hub, true);
    CHECK(vivid_scrollbars_hide(ui) && vivid_scrollbars_hide(other) && changes == 2 && vivid_changed(ui));
    vv_scrollbars(ui->hub, true);
    CHECK(changes == 2);
    vivid_destroy(other);
    vivid_destroy(ui);
}

static bool allow(Vivid *ui, const void *state, unsigned action) {
    (void)ui;
    return action == *(const unsigned *)state;
}

static void menus(void) {
    unsigned state = 5;
    Vivid *ui = vivid_create(&(VividApp){.view = view}, &state);
    CHECK(vv_menu_enabled(ui, 5, false) && !vv_menu_enabled(ui, 5, true));
    vivid_menu_check(ui, allow);
    CHECK(vv_menu_enabled(ui, 5, true) && !vv_menu_enabled(ui, 6, false));
    state = 6;
    CHECK(!vv_menu_enabled(ui, 5, false) && vv_menu_enabled(ui, 6, false));
    CHECK(vv_menu_enabled(ui, 0, false) && !vv_menu_enabled(ui, 0, true));
    vivid_menu_check(ui, NULL);
    CHECK(vv_menu_enabled(ui, 5, false) && !vv_menu_enabled(ui, 5, true));
    vivid_destroy(ui);
}

static void programs(void) {
    static const char *const bad[] = {"", "1a", "a b", "a:", "a/b", "\xc3\xa9", "-a",
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"};
    static const char *const paths[] = {"", ".", "..", "../x", "a/b", "a\\b", "C:x", ".hidden"};
    Desk d = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    VividGpu gpu = {.software = true};
    CHECK(!vivid_url_scheme(ui, "example", 1) && !vivid_helper_path(ui, "tool") && !vivid_gpu(ui, &gpu) &&
        !gpu.software && !vivid_gpu(ui, NULL));
    vv_adopt(ui->hub, &host, &d);
    CHECK(vivid_url_scheme(ui, "ex-am.pl+e1", 9) && !strcmp(d.name, "ex-am.pl+e1") && d.scheme == 9);
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); ++i) CHECK(!vivid_url_scheme(ui, bad[i], 1));
    CHECK(!vivid_url_scheme(ui, NULL, 1) && d.scheme == 9);
    const char *path = vivid_helper_path(ui, "tool.exe");
    CHECK(path && !strcmp(path, "/app/tool.exe") && !vivid_helper_path(ui, NULL));
    for (size_t i = 0; i < sizeof(paths) / sizeof(*paths); ++i) CHECK(!vivid_helper_path(ui, paths[i]));
    vv_adopt(ui->hub, &bare, NULL);
    vivid_destroy(ui);
}

static void field(Vivid *ui, const void *data) {
    VV_NODE(ui, VV_ROOT, .key = "edit", .role = VV_TEXTBOX, .editor = (VividEditor *)(uintptr_t)data,
        .width = 280, .height = 40);
}

static void lookup(void) {
    VividEditor *e = vivid_editor((VividEditorOptions){0});
    vivid_editor_set(e, "wide MMMM words");
    Vivid *ui = vivid_create(&(VividApp){.view = field}, e);
    vivid_frame(ui, 300, 200, 1, 1);
    vivid_focus(ui, "edit");
    vivid_frame(ui, 300, 200, 1, 2);
    const VividId id = vv_lookup(ui, ui->focus);
    const VividRect from = vv_view_caret(ui, id, 6), to = vv_view_caret(ui, id, 7);
    const float y = from.y + from.h / 2, wide = to.x - from.x;
    CHECK(id && wide > 4 && vv_editor_under(ui, (VividPoint){from.x + wide * 0.2f, y}) == 6);
    CHECK(vv_editor_under(ui, (VividPoint){from.x + wide * 0.8f, y}) == 6 &&
        vv_editor_under(ui, (VividPoint){to.x + 1, y}) == 7);
    CHECK(vv_editor_under(ui, (VividPoint){-50, y}) == SIZE_MAX &&
        vv_editor_under(ui, (VividPoint){5, 190}) == SIZE_MAX);
    vivid_destroy(ui);
    vivid_editor_free(e);

    VividEditor *hidden = vivid_editor((VividEditorOptions){.secret = true});
    vivid_editor_set(hidden, "wide MMMM words");
    ui = vivid_create(&(VividApp){.view = field}, hidden);
    vivid_frame(ui, 300, 200, 1, 1);
    vivid_focus(ui, "edit");
    vivid_frame(ui, 300, 200, 1, 2);
    CHECK(vv_editor_focused(ui) == hidden && vv_editor_under(ui,
        (VividPoint){from.x + wide * 0.2f, y}) == SIZE_MAX);
    vivid_destroy(ui);
    vivid_editor_free(hidden);
}

typedef struct { unsigned asked; double value; } Quits;

static bool refuse(void *data, VividEvent e) {
    Quits *q = data;
    if (e.kind != VV_QUIT) return false;
    q->asked++;
    q->value = e.value;
    vivid_keep_open(e.ui);
    return true;
}

static bool quit(void *data, Vivid *ui, VividCommand c) {
    (void)data;
    ui->keep_open = false;
    if (c == VV_APP_QUIT) vv_app_event(ui, (VividEvent){.kind = VV_QUIT});
    return !ui->keep_open;
}

static void restarts(void) {
    static const VvHost asks = {.window = quit};
    Quits q = {.value = -1};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = refuse}, &q);
    vv_adopt(ui->hub, &asks, NULL);
    CHECK(!vivid_restart(ui, "/nowhere/app") && q.asked == 1 && q.value == 1 && !ui->hub->restart);
    CHECK(!vivid_window(ui, VV_APP_QUIT) && q.asked == 2 && q.value == 0);
    vivid_destroy(ui);
}

int main(void) {
    restarts();
    frames();
    keyboard();
    names();
    displays();
    scrollbars();
    menus();
    programs();
    lookup();
    return REPORT("Desktop");
}
