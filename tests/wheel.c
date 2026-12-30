#include "check.h"

#include "../src/internal.h"

static struct { unsigned wheels; VividEvent last; VividCursor shown, chosen; bool alias; } s;

static bool listener(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui; (void)context;
    if (e->kind != VV_WHEEL) return false;
    s.wheels++;
    s.last = *e;
    return false;
}

static bool target(Vivid *ui, const VividEvent *e, void *context) {
    (void)context;
    if (e->kind == VV_DRAG_OVER && s.chosen) vivid_drag_cursor(ui, s.chosen);
    return e->kind == VV_DRAG_OVER || e->kind == VV_DROP;
}

static void view(Vivid *ui, const void *data) {
    (void)data;
    const VividId list = VV_NODE(ui, VV_ROOT, .key = "list", .role = VV_SCROLL, .keep_scroll = true,
        .width = 100, .height = 50);
    VV_NODE(ui, list, .key = "tall", .handler = listener, .listen = VV_LISTEN(VV_WHEEL),
        .width = 100, .height = 300);
    VV_NODE(ui, VV_ROOT, .key = "from", .drag = "x", .drag_cursor = s.alias ? VV_CURSOR_ALIAS : 0,
        .width = 100, .height = 20);
    VV_NODE(ui, VV_ROOT, .key = "edge", .absolute = true, .x = 150, .width = 50, .height = 50,
        .cursor = VV_CURSOR_NONE, .accept = "files", .tooltip = "Explains things");
    VV_NODE(ui, VV_ROOT, .key = "to", .accept = "x", .handler = target, .width = 100, .height = 20);
}

static double now = 1;
static void frame(Vivid *ui) { vivid_frame(ui, 200, 200, 1, now += 0.01); }

static void show(void *host, Vivid *ui, VividCursor cursor) { (void)host; (void)ui; s.shown = cursor; }
static const VvHost host = {.cursor = show};

static void phases(Vivid *ui) {
    CHECK(vivid_scroll_with(ui, (VividWheel){.x = 5, .y = 5, .dy = 7, .precise = true,
        .phase = VV_PHASE_BEGAN}));
    CHECK(s.wheels == 1 && s.last.precise && s.last.phase == VV_PHASE_BEGAN && s.last.dy == 7);
    CHECK(vivid_scroll_offset(ui, vivid_key("list")).y == 7);
    vivid_scroll_with(ui, (VividWheel){.x = 5, .y = 5, .precise = true, .phase = VV_PHASE_ENDED});
    CHECK(s.wheels == 2 && s.last.phase == VV_PHASE_ENDED && s.last.dy == 0 &&
        vivid_scroll_offset(ui, vivid_key("list")).y == 7);
    CHECK(!vivid_scroll_with(ui, (VividWheel){.x = 5, .y = 5, .phase = VV_PHASE_MOVED}) && s.wheels == 2);
    CHECK(!vivid_scroll_with(ui, (VividWheel){.x = 5, .y = 5, .dy = NAN, .phase = VV_PHASE_ENDED}) &&
        s.wheels == 2);
    vivid_wheel(ui, 5, 5, 10);
    CHECK(s.wheels == 3 && !s.last.precise && s.last.phase == VV_PHASE_NONE);
}

static void point(Vivid *ui, float x, float y, VividEventKind kind) {
    vivid_mouse(ui, (VividPointer){.kind = kind, .x = x, .y = y, .button = VV_PRIMARY});
}

static void drag(Vivid *ui) {
    point(ui, 5, 60, VV_POINTER_DOWN);
    point(ui, 30, 62, VV_POINTER_MOVE);
    point(ui, 31, 150, VV_POINTER_MOVE);
    CHECK(vivid_dragging(ui, NULL, NULL, NULL));
}

static void cursors(Vivid *ui) {
    vv_adopt(ui->hub, &host, NULL);
    frame(ui);
    CHECK(!vivid_drag_cursor(ui, VV_CURSOR_ALIAS));
    drag(ui);
    CHECK(s.shown == VV_CURSOR_GRABBING);
    point(ui, 31, 80, VV_POINTER_MOVE);
    CHECK(s.shown == VV_CURSOR_COPY);
    s.chosen = VV_CURSOR_FORBIDDEN;
    point(ui, 32, 80, VV_POINTER_MOVE);
    CHECK(s.shown == VV_CURSOR_FORBIDDEN);
    s.chosen = 0;
    CHECK(vivid_drag_cursor(ui, 0) && s.shown == VV_CURSOR_COPY);
    vivid_drag_cancel(ui);
    CHECK(s.shown != VV_CURSOR_COPY && s.shown != VV_CURSOR_FORBIDDEN);
    point(ui, 32, 80, VV_POINTER_UP);
    s.alias = true;
    frame(ui);
    drag(ui);
    CHECK(s.shown == VV_CURSOR_ALIAS);
    point(ui, 31, 80, VV_POINTER_MOVE);
    CHECK(s.shown == VV_CURSOR_ALIAS);
    vivid_drag_cancel(ui);
}

static void leaving(Vivid *ui) {
    point(ui, 190, 20, VV_POINTER_MOVE);
    CHECK(s.shown == VV_CURSOR_NONE && vivid_hovered(ui, "edge"));
    vivid_leave(ui);
    CHECK(s.shown == VV_CURSOR_ARROW);
    frame(ui);
    CHECK(s.shown == VV_CURSOR_ARROW && !vivid_hovered(ui, "edge"));
    point(ui, 190, 20, VV_POINTER_DOWN);
    vivid_leave(ui);
    CHECK(s.shown == VV_CURSOR_NONE);
    point(ui, 300, 20, VV_POINTER_UP);
    vivid_leave(ui);
    CHECK(s.shown == VV_CURSOR_ARROW);
}

static void files(Vivid *ui) {
    now += 10;
    frame(ui);
    const unsigned layers = vivid_stats(ui).layers;
    CHECK(vivid_drag_files(ui, 190, 20, true) && s.shown == VV_CURSOR_COPY);
    frame(ui);
    CHECK(!vivid_drag_files(ui, 0, 0, false) && s.shown == VV_CURSOR_ARROW);
    for (int i = 0; i < 3; ++i) {
        frame(ui);
        CHECK(!vivid_hovered(ui, "edge") && s.shown == VV_CURSOR_ARROW && vivid_stats(ui).layers == layers);
        now += 1;
    }
    vivid_drag_files(ui, 190, 20, true);
    vivid_drop_files(ui, 190, 20, "/a");
    frame(ui);
    CHECK(vivid_hovered(ui, "edge"));
    vivid_leave(ui);
}

int main(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    frame(ui);
    phases(ui);
    cursors(ui);
    leaving(ui);
    files(ui);
    vivid_destroy(ui);
    return REPORT("Wheel");
}
