#include "../check.h"

#include "../../src/kit/kit.h"
#include <vivid/kit/shell.h>
#include <vivid/window.h>

enum { ACT = 1 };
typedef struct { int part; bool closed, fixed, bare; unsigned presses; } State;

static void shell(Vivid *ui, VividId parent, const State *s) {
    ShellHeader() Label("Never");
    AppShell(.key = "shell", .fixed = s->fixed, .padding = VV_XS) {
        if (!s->bare) {
            Column(.key = "content", .height = 1000, .rigid = true) PushButton("Main",
                .key = "main", .action = ACT);
            ShellFooter(.key = "footer") PushButton("Foot", .key = "foot", .action = ACT);
            ShellAside(.key = "aside", .width = 100, .padding = VV_XS) PushButton("Side",
                .key = "side", .action = ACT);
            ShellNavbar(.key = "navbar", .closed = s->closed) PushButton("Nav", .key = "nav", .action = ACT);
            ShellHeader(.key = "header", .padding = VV_MD) PushButton("Head", .key = "head", .action = ACT);
        } else Column(.key = "content", .height = VV_FILL);
    }
}

static void boxes(Vivid *ui, VividId parent) {
    Container(.key = "container", .size = VV_XS) Column(.key = "inside", .height = 10);
    Container(.key = "fluid", .fluid = true, .padding = VV_SCALE_NONE) Column(.key = "fluidin", .height = 10);
    Center(.key = "center", .height = 100) Column(.key = "middle", .width = 20, .height = 10);
    Row() Center(.key = "hug", .hug = true) Column(.width = 20, .height = 10);
    Group(.key = "group", .width = 200) {
        Column(.key = "g1", .width = 90, .height = 10);
        Column(.key = "g2", .width = 90, .height = 30);
        Column(.key = "g3", .width = 90, .height = 10);
    }
    Group(.key = "equal", .width = 216, .equal = true, .align = VV_SELF_START) {
        Column(.key = "e1", .width = 10, .height = 10);
        Column(.key = "e2", .height = 30);
    }
    Group(.key = "line", .width = 300, .no_wrap = true, .align = VV_SELF_END) {
        Column(.key = "l1", .width = 20, .height = 10);
        Space(.key = "free");
        Column(.key = "l2", .width = 20, .height = 30);
        Space(.key = "fixed", .size = VV_XL);
        Column(.key = "l3", .width = 20, .height = 10);
    }
    Stack(.key = "stack", .width = 100) {
        Column(.key = "s1", .height = 10);
        Space(.key = "gap", .size = VV_XS);
        Column(.key = "s2", .height = 10);
    }
    SimpleGrid(.key = "grid", .columns = 2, .md = 4, .gap = VV_SM, .row_gap = VV_XS)
        for (int i = 0; i < 5; ++i) Column(.id = vivid_indexkey(9, (uint64_t)i + 1), .height = 10);
    SimpleGrid(.key = "empty");
    Group(.key = "nobody", .equal = true);
}

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    Column(.width = VV_FILL, .height = VV_FILL, .align = VV_STRETCH) {
        if (s->part == 0) shell(ui, parent, s);
        if (s->part == 1) boxes(ui, parent);
        if (s->part == 2) {
            TitleBar(.key = "bar", .title = "Name") {
                Space();
                PushButton("Act", .key = "act", .action = ACT);
            }
            WindowControls(.key = "controls");
            WindowControls(.key = "few", .button = 30, .height = 20, .no_minimize = true, .no_zoom = true);
            ResizeHandles(.key = "handles");
        }
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    if (e.action != ACT || e.kind != VV_PRESS) return false;
    s->presses++;
    return true;
}

static double now;
static float width = 1000;
static void frame(Vivid *ui) { vivid_frame(ui, width, 600, 1, now += 0.016); }
static bool idle(Vivid *ui) {
    for (int i = 0; i < 40; ++i) frame(ui);
    return !vivid_changed(ui) && !isfinite(vivid_deadline(ui));
}

static VividRect cell(const Vivid *ui, VividKey key) {
    VividRect r = {-1, -1, -1, -1};
    vivid_rect(ui, key, &r);
    return r;
}

static void press(Vivid *ui, float x, float y) {
    for (int down = 1; down >= 0; --down) { vivid_pointer(ui, x, y, down); frame(ui); }
}

static void check_responsive(void) {
    CHECK(vivid_breakpoint_of(0) == VV_XS && vivid_breakpoint_of(639.9f) == VV_XS &&
        vivid_breakpoint_of(640) == VV_SM);
    CHECK(vivid_breakpoint_of(767) == VV_SM && vivid_breakpoint_of(768) == VV_MD &&
        vivid_breakpoint_of(1024) == VV_LG);
    CHECK(vivid_breakpoint_of(1280) == VV_XL && vivid_breakpoint_of(1e9f) == VV_XL &&
        vivid_breakpoint_of(NAN) == VV_XS);
    const VividResponsive v = {.base = 1, .md = 2, .xl = -1};
    CHECK(vivid_responsive_at(VV_XS, v) == 1 && vivid_responsive_at(VV_SM, v) == 1 &&
        vivid_responsive_at(VV_MD, v) == 2);
    CHECK(vivid_responsive_at(VV_LG, v) == 2 && vivid_responsive_at(VV_XL, v) == 0);
    CHECK(vivid_responsive_at(VV_SCALE_AUTO, v) == 1 && vivid_responsive_at(VV_SCALE_FULL, v) == 0);
}

static void check_shell(Vivid *ui, State *s) {
    CHECK(idle(ui));
    const VividRect head = rect_of(ui, "header"), foot = rect_of(ui, "footer"), nav = rect_of(ui, "navbar"),
        side = rect_of(ui, "aside");
    NEAR(head.w, 1000); NEAR(head.h, 48); NEAR(head.y, 0); NEAR(foot.y, 572); NEAR(foot.h, 28);
    NEAR(nav.x, 0); NEAR(nav.w, 220); NEAR(nav.y, 48); NEAR(nav.h, 524); NEAR(side.x, 900); NEAR(side.w, 100);
    const VividRect button = rect_of(ui, "head");
    NEAR(button.x, 16); NEAR(button.y + button.h / 2, 23.5);
    const VividKey main = vivid_subkey(vivid_key("shell"), "main");
    NEAR(cell(ui, main).x, 220); NEAR(cell(ui, main).w, 680); NEAR(cell(ui, main).h, 524);
    NEAR(rect_of(ui, "content").w, 660);
    vivid_wheel(ui, 500, 300, 200);
    frame(ui);
    NEAR(vivid_scroll_offset(ui, main).y, 200);
    static const char *const order[] = {"head", "nav", "side", "foot"};
    vivid_scroll_set(ui, main, (VividPoint){0, 0});
    frame(ui);
    vivid_focus(ui, "head");
    vivid_keyboard(ui, VV_TAB, 0); CHECK(vivid_focused(ui, order[1]));
    vivid_keyboard(ui, VV_TAB, 0); CHECK(vivid_focused(ui, "main"));
    vivid_keyboard(ui, VV_TAB, 0); CHECK(vivid_focused(ui, order[2]));
    vivid_keyboard(ui, VV_TAB, 0); CHECK(vivid_focused(ui, order[3]));

    s->closed = true;
    for (int i = 0; i < 4; ++i) frame(ui);
    const float partly = cell(ui, main).x;
    CHECK(partly > 1 && partly < 219 && vivid_changed(ui));
    NEAR(rect_of(ui, "navbar").x + 220, partly);
    CHECK(idle(ui));
    NEAR(cell(ui, main).x, 0);
    CHECK(rect_of(ui, "nav").w < 0);
    s->closed = false;
    CHECK(idle(ui));
    NEAR(cell(ui, main).x, 220);
    s->fixed = s->bare = true;
    CHECK(idle(ui));
    NEAR(cell(ui, main).w, 1000); NEAR(rect_of(ui, "content").h, 580);
}

static void check_boxes(Vivid *ui) {
    CHECK(idle(ui));
    NEAR(rect_of(ui, "container").w, 540);
    NEAR(rect_of(ui, "container").x, 230);
    NEAR(rect_of(ui, "inside").w, 508);
    NEAR(rect_of(ui, "fluid").w, 1000); NEAR(rect_of(ui, "fluidin").w, 1000);
    NEAR(rect_of(ui, "center").w, 1000); NEAR(rect_of(ui, "middle").x, 490);
    NEAR(rect_of(ui, "middle").y, rect_of(ui, "center").y + 45);
    NEAR(rect_of(ui, "hug").w, 20); NEAR(rect_of(ui, "hug").h, 10);
    const VividRect g = rect_of(ui, "group");
    NEAR(rect_of(ui, "g1").y, g.y + 10);
    NEAR(rect_of(ui, "g2").x, g.x + 106);
    NEAR(rect_of(ui, "g3").x, g.x);
    NEAR(rect_of(ui, "g3").y, g.y + 46);
    NEAR(rect_of(ui, "e1").w, 100); NEAR(rect_of(ui, "e2").x, rect_of(ui, "equal").x + 116);
    const VividRect line = rect_of(ui, "line");
    NEAR(rect_of(ui, "l3").x, line.x + 280); NEAR(rect_of(ui, "l2").x, line.x + 280 - 16 - 32 - 16 - 20);
    NEAR(rect_of(ui, "fixed").w, 32); NEAR(rect_of(ui, "l1").y + 10, rect_of(ui, "l2").y + 30);
    NEAR(rect_of(ui, "s2").y, rect_of(ui, "s1").y + 10 + 16 + 10 + 16); NEAR(rect_of(ui, "s1").w, 100);
    static const float widths[] = {600, 700, 800, 1300};
    static const unsigned counts[] = {2, 2, 4, 4};
    for (unsigned i = 0; i < 4; ++i) {
        width = widths[i];
        frame(ui);
        const VividRect first = cell(ui, vivid_indexkey(9, 1)),
            next = cell(ui, vivid_indexkey(9, 1 + counts[i]));
        NEAR(first.w, (width - 12 * (float)(counts[i] - 1)) / (float)counts[i]);
        NEAR(next.x, first.x); NEAR(next.y, first.y + 20);
    }
    width = 1000;
}

static unsigned commands[16], ran, gripped;
static bool window(void *data, Vivid *ui, VividCommand command) {
    (void)data; (void)ui;
    if (ran < 16) commands[ran++] = (unsigned)command;
    return true;
}

static bool grip(void *data, Vivid *ui, unsigned edges) {
    (void)data;
    (void)ui;
    gripped = edges;
    return true;
}

static void check_window(Vivid *ui, State *s) {
    ui->app.frame = VV_FRAME_SYSTEM;
    CHECK(idle(ui) && !vivid_windowcontrols_needed(ui));
    NEAR(rect_of(ui, "bar").h, 36); NEAR(rect_of(ui, "bar").w, 1000); NEAR(rect_of(ui, "controls").h, 28);
    const VividRect act = rect_of(ui, "act"), c = rect_of(ui, "controls");
    CHECK(act.x + act.w > 980);
    CHECK(vv_area(ui, 200, 10) == VV_AREA_DRAG && vv_area(ui, act.x + 5, act.y + 5) == VV_AREA_NONE);
    CHECK(vv_area(ui, c.x + 5, c.y + 5) == VV_AREA_MINIMIZE &&
        vv_area(ui, c.x + 50, c.y + 5) == VV_AREA_ZOOM);
    CHECK(vv_area(ui, c.x + 100, c.y + 5) == VV_AREA_CLOSE);
    press(ui, act.x + 5, act.y + 5);
    CHECK(s->presses == 1);
    for (int i = 0; i < 3; ++i) press(ui, c.x + 5 + 46 * (float)i, c.y + 5);
    CHECK(ran == 3 && commands[0] == VV_WINDOW_MINIMIZE && commands[1] == VV_WINDOW_ZOOM &&
        commands[2] == VV_WINDOW_CLOSE);
    CHECK(vivid_activate(ui, "Close") && ran == 4);
    ui->shown.fullscreen = true;
    frame(ui);
    CHECK(vivid_activate(ui, "Leave full screen") && commands[4] == VV_WINDOW_FULLSCREEN);
    ui->shown.fullscreen = false;
    ui->shown.maximized = true;
    frame(ui);
    CHECK(vivid_activate(ui, "Restore") && commands[5] == VV_WINDOW_ZOOM);
    ui->shown.maximized = false;
    const VividRect few = rect_of(ui, "few");
    CHECK(vv_area(ui, few.x + 5, few.y + 5) == VV_AREA_CLOSE && few.h == 20);
    CHECK(vv_area(ui, few.x + 40, few.y + 5) == VV_AREA_NONE);
    press(ui, 2, 300);
    CHECK(!gripped);

    ui->app.frame = VV_FRAME_NONE;
    CHECK(idle(ui) && vivid_windowcontrols_needed(ui));
    CHECK(vv_area(ui, 980, 10) == VV_AREA_CLOSE);
    static const struct { float x, y; unsigned edges; } spots[] = {
        {500, 2, VV_EDGE_TOP}, {500, 598, VV_EDGE_BOTTOM}, {2, 300, VV_EDGE_LEFT}, {998, 300, VV_EDGE_RIGHT},
        {9, 9, VV_EDGE_TOP | VV_EDGE_LEFT}, {991, 3, VV_EDGE_TOP | VV_EDGE_RIGHT},
        {3, 591, VV_EDGE_BOTTOM | VV_EDGE_LEFT}, {995, 595, VV_EDGE_BOTTOM | VV_EDGE_RIGHT},
        {500, 300, 0}, {8, 300, 0},
    };
    for (unsigned i = 0; i < sizeof(spots) / sizeof(*spots); ++i) {
        gripped = 0;
        press(ui, spots[i].x, spots[i].y);
        CHECK(gripped == spots[i].edges);
    }
    ui->shown.maximized = true;
    CHECK(idle(ui));
    gripped = 0;
    press(ui, 2, 300);
    CHECK(!gripped);
    ui->shown.maximized = false;
    ui->app.fixed_size = ui->app.no_minimize = true;
    frame(ui);
    frame(ui);
    press(ui, 2, 300);
    CHECK(!gripped && !vivid_activate(ui, "Minimize") && !vivid_activate(ui, "Maximize"));
    ui->app.frame = VV_FRAME_HIDDEN;
    ui->app.fixed_size = false;
    frame(ui);
#ifdef __APPLE__
    CHECK(!vivid_windowcontrols_needed(ui));
#else
    CHECK(vivid_windowcontrols_needed(ui));
#endif
    ui->app.kind = VV_WINDOW_POPUP;
    CHECK(!vivid_windowcontrols_needed(ui) && !vivid_windowcontrols_needed(NULL));
}

int main(void) {
    State s = {0};
    const VividApp app = {.view = view, .update = update};
    Vivid *ui = vivid_create(&app, &s);
    VvHost host = *ui->hub->host;
    host.window = window;
    host.window_grip = grip;
    ui->hub->host = &host;
    frame(ui);
    check_responsive();
    check_shell(ui, &s);
    s.part = 1;
    check_boxes(ui);
    s.part = 2;
    check_window(ui, &s);
    CHECK(!vivid_stats(ui).overflow);
    vivid_destroy(ui);
    return REPORT("Layout");
}
