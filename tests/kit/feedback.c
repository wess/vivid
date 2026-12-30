#include "../check.h"

#include "../../src/internal.h"
#include <vivid/kit.h>

typedef struct {
    bool alerts, loaders, meters, stack, dialog, off;
    VividToastPlace place;
    unsigned limit;
    float value, seconds;
    unsigned shuts, presses, undone;
    int64_t index;
    size_t parts;
} State;
enum { SHUT = 1, SAVE, UNDO, CLOSE };

static const VividProgressPart parts[] = {{40, VV_ACCENT, "Photos"}, {.value = -5}, {.value = NAN},
    {30, VV_GRAPE, "Apps"}, {90, VV_ORANGE, "Rest"}};

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    Column(.padding = 20, .gap = 10, .width = VV_FILL, .height = VV_FILL, .align = VV_STRETCH) {
        PushButton("Save", .key = "save", .action = SAVE, .self = VV_SELF_START);
        if (s->alerts) {
            Alert("Message", .key = "alert", .title = "Title", .icon = "info", .closable = true,
                .action = SHUT, .index = 4, .disabled = s->off)
                PushButton("More", .key = "more", .action = SAVE, .self = VV_SELF_START);
            Notification("Message", .key = "note", .title = "Title", .closable = true,
                .action = SHUT, .index = 5);
            for (VividVariant v = VV_VARIANT_AUTO; v <= VV_WHITE; ++v) Alert("Same message", .variant = v);
            Alert(NULL);
        }
        if (s->loaders) Scroll(.key = "scroll", .keep_scroll = true, .height = 60, .gap = 100) {
            Loader(.key = "dots");
            Loader(.key = "bars", .kind = VV_LOADER_BARS);
            Loader(.key = "ring", .kind = VV_LOADER_RING);
            Column(.height = 300);
        }
        if (s->meters) {
            Progress(.key = "plain", .value = s->value, .width = 200, .self = VV_SELF_START);
            Progress(.key = "tall", .value = s->value, .size = VV_XL, .label = "Upload", .striped = true,
                .animated = !s->off, .width = 200);
            Progress(.key = "parts", .parts = parts, .part_count = s->parts, .height = 20, .width = 200);
            RingProgress(.key = "circle", .value = s->value, .round = true, .self = VV_SELF_START);
            RingProgress(.key = "slices", .parts = parts, .part_count = s->parts, .size = 40, .thickness = 90,
                .label = "") Icon("check");
        }
        Modal("Dialog", .key = "dialog", .open = s->dialog, .action = CLOSE) PushButton("Inside",
            .key = "inside", .action = SAVE);
        if (s->stack) ToastStack(.place = s->place, .limit = s->limit, .seconds = s->seconds);
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    if (e.action) s->index = e.index;
    switch (e.action) {
        case SHUT: s->shuts++; return true;
        case SAVE: s->presses++; return true;
        case UNDO: s->undone++; return true;
        case CLOSE: s->dialog = false; return true;
        default: return false;
    }
}

static double now;
static void frame(Vivid *ui) { vivid_frame(ui, 600, 700, 1, now += 0.016); }
static void rest(Vivid *ui, double seconds) { for (double end = now + seconds; now < end;) frame(ui); }
static void move(Vivid *ui, float x, float y) { vivid_pointer(ui, x, y, -1); frame(ui); }
static void click(Vivid *ui, VividKey key) {
    VividRect r = {-100, -100, 0, 0};
    vivid_rect(ui, key, &r);
    move(ui, r.x + r.w / 2, r.y + r.h / 2);
    vivid_pointer(ui, r.x + r.w / 2, r.y + r.h / 2, 1);
    frame(ui);
    vivid_pointer(ui, r.x + r.w / 2, r.y + r.h / 2, 0);
    frame(ui);
}

static VividKey part(const char *key, const char *name) { return vivid_subkey(vivid_key(key), name); }
static VividKey card(uint64_t id) { return vivid_indexkey(vivid_key("vivid toasts"), id); }
static bool shown(const Vivid *ui, uint64_t id) { return vivid_rect(ui, card(id), NULL); }
static bool still(const Vivid *ui) { return !vivid_changed(ui) && !isfinite(vivid_deadline(ui)); }
static void enter(Vivid *ui, State *s, State next) {
    *s = next;
    vivid_blur(ui);
    move(ui, 1, 699);
    frame(ui);
    frame(ui);
}

static void alerts(Vivid *ui, State *s) {
    enter(ui, s, (State){.alerts = true});
    CHECK(still(ui));
    click(ui, part("alert", "close"));
    CHECK(s->shuts == 1 && s->index == 4);
    click(ui, part("note", "close"));
    CHECK(s->shuts == 2 && s->index == 5);
    vivid_focus_key(ui, part("alert", "close"));
    vivid_keyboard(ui, VV_ENTER, 0);
    CHECK(s->shuts == 3);
    click(ui, vivid_key("more"));
    CHECK(s->presses == 1);
    NEAR(rect_of(ui, "note").w, 360);
    s->off = true;
    frame(ui);
    click(ui, part("alert", "close"));
    CHECK(s->shuts == 3);
}

static void loaders(Vivid *ui, State *s) {
    enter(ui, s, (State){.loaders = true});
    CHECK(isfinite(vivid_deadline(ui)));
    NEAR(rect_of(ui, "dots").w, 42);
    NEAR(rect_of(ui, "bars").h, 24);
    NEAR(rect_of(ui, "ring").w, 24);
    vivid_scroll_set(ui, vivid_key("scroll"), (VividPoint){0, 400});
    frame(ui);
    frame(ui);
    CHECK(still(ui));
    vivid_scroll_set(ui, vivid_key("scroll"), (VividPoint){0, 0});
    frame(ui);
    CHECK(isfinite(vivid_deadline(ui)));
    ui->hub->reduced_motion = true;
    frame(ui);
    frame(ui);
    CHECK(still(ui));
    ui->hub->reduced_motion = false;
}

static float filled(const Vivid *ui, const char *key, unsigned child) {
    VividId id = ui->nodes[vv_lookup(ui, vivid_key(key))].first;
    while (child-- && id) id = ui->nodes[id].next;
    return id ? ui->nodes[id].rect.w : 0;
}

static float progress(const Vivid *ui, const char *key) {
    return ui->nodes[vv_lookup(ui, vivid_key(key))].desc.progress;
}

static void meters(Vivid *ui, State *s) {
    enter(ui, s, (State){.meters = true, .value = 25, .parts = 5});
    CHECK(isfinite(vivid_deadline(ui)));
    NEAR(rect_of(ui, "plain").h, 8);
    NEAR(rect_of(ui, "tall").h, 16);
    NEAR(filled(ui, "plain", 0), 50);
    NEAR(progress(ui, "plain") * 100, 25);
    NEAR(filled(ui, "parts", 0), 80);
    NEAR(filled(ui, "parts", 1), 60);
    NEAR(filled(ui, "parts", 2), 60);
    NEAR(progress(ui, "slices") * 100, 100);
    NEAR(rect_of(ui, "circle").w, 80);
    s->off = true;
    static const float values[] = {-20, 0, 0.001f, 100, 1e30f, INFINITY, NAN};
    static const float want[] = {0, 0, 0, 200, 200, 200, 0};
    for (unsigned i = 0; i < 7; ++i) {
        s->value = values[i];
        frame(ui);
        NEAR(filled(ui, "plain", 0), want[i]);
    }
    s->parts = 0;
    frame(ui);
    frame(ui);
    CHECK(filled(ui, "parts", 0) == 0 && still(ui));
}

static void timeouts(Vivid *ui, State *s) {
    enter(ui, s, (State){.stack = true});
    CHECK(vivid_toast_count(ui) == 0 && still(ui) && !vivid_toast_close(ui, 1));
    char text[8] = "Saved";
    const uint64_t first = vivid_toast(ui, (VividToast){.message = text, .title = text});
    memset(text, 'x', 5);
    const uint64_t second = vivid_toast(ui, (VividToast){.message = "Two", .seconds = 1});
    const uint64_t stays = vivid_toast(ui, (VividToast){.message = "Three", .seconds = VV_TOAST_STAY});
    CHECK(first && second > first && stays > second && vivid_changed(ui));
    rest(ui, 0.3);
    CHECK(shown(ui, first) && shown(ui, second) && shown(ui, stays) && vivid_toast_count(ui) == 3);
    CHECK(!vivid_changed(ui) && vivid_deadline(ui) - now < 1 && vivid_deadline(ui) - now > 0.4);
    VividRect r, below;
    CHECK(vivid_rect(ui, card(first), &r) && vivid_rect(ui, card(second), &below));
    NEAR(r.x + r.w, 584);
    NEAR(r.y, 16);
    NEAR(r.w, 320);
    NEAR(below.y, r.y + r.h + 10);
    rest(ui, 0.8);
    CHECK(shown(ui, first) && !shown(ui, second) && shown(ui, stays));
    vivid_rect(ui, card(stays), &r);
    move(ui, r.x + 60, r.y + 30);
    frame(ui);
    CHECK(!isfinite(vivid_deadline(ui)));
    rest(ui, 6);
    CHECK(shown(ui, first));
    move(ui, 1, 699);
    CHECK(isfinite(vivid_deadline(ui)));
    rest(ui, 2.5);
    CHECK(shown(ui, first));
    rest(ui, 0.8);
    CHECK(!shown(ui, first) && shown(ui, stays));
    rest(ui, 20);
    CHECK(shown(ui, stays) && still(ui));
    CHECK(vivid_toast_close(ui, stays) && !vivid_toast_close(ui, stays));
    frame(ui);
    CHECK(vivid_toast_count(ui) == 0 && vivid_stats(ui).layers == 0);
}

static void queue(Vivid *ui, State *s) {
    enter(ui, s, (State){.stack = true, .limit = 2, .seconds = 1});
    uint64_t ids[4];
    for (int i = 0; i < 4; ++i) ids[i] = vivid_toast(ui, (VividToast){.message = "Queued"});
    rest(ui, 0.5);
    CHECK(shown(ui, ids[0]) && shown(ui, ids[1]) && !shown(ui, ids[2]) && vivid_toast_count(ui) == 4);
    vivid_toast_close(ui, ids[0]);
    rest(ui, 0.6);
    CHECK(!shown(ui, ids[1]) && shown(ui, ids[2]) && shown(ui, ids[3]));
    rest(ui, 0.3);
    CHECK(shown(ui, ids[2]));
    rest(ui, 1);
    CHECK(vivid_toast_count(ui) == 0 && still(ui));
    s->seconds = VV_TOAST_STAY;
    const uint64_t kept = vivid_toast(ui, (VividToast){.message = "Kept"}),
        brief = vivid_toast(ui, (VividToast){.message = "Brief", .seconds = 1});
    rest(ui, 30);
    CHECK(shown(ui, kept) && !shown(ui, brief) && vivid_toast_count(ui) == 1 && still(ui));
    vivid_toast_close(ui, kept);
    s->seconds = 1;
    frame(ui);
    const uint64_t sync = vivid_toast(ui, (VividToast){.message = "10%"});
    rest(ui, 0.8);
    CHECK(vivid_toast(ui, (VividToast){.message = "20%", .replace = sync}) == sync &&
        vivid_toast_count(ui) == 1);
    rest(ui, 0.8);
    CHECK(shown(ui, sync));
    CHECK(vivid_toast(ui, (VividToast){.message = "New", .replace = 12345}) != 12345);
    vivid_toast_clear(ui);
    frame(ui);
    CHECK(vivid_toast_count(ui) == 0 && !shown(ui, sync));
    for (int i = 0; i < 3000; ++i) vivid_toast(ui, (VividToast){0});
    frame(ui);
    CHECK(vivid_toast_count(ui) == 3000 && vivid_stats(ui).nodes < 100);
    s->stack = false;
    frame(ui);
    frame(ui);
    CHECK(vivid_toast_count(ui) == 0);
}

static void actions(Vivid *ui, State *s) {
    enter(ui, s, (State){.stack = true, .seconds = 1});
    uint64_t id = vivid_toast(ui, (VividToast){.message = "Moved", .button = "Undo",
        .action = UNDO, .index = 8});
    rest(ui, 0.3);
    click(ui, vivid_subkey(card(id), "button"));
    CHECK(s->undone == 1 && s->index == 8 && !shown(ui, id));
    move(ui, 1, 699);
    id = vivid_toast(ui, (VividToast){.message = "Moved", .button = "Undo", .action = UNDO});
    rest(ui, 0.3);
    click(ui, vivid_subkey(card(id), "close"));
    CHECK(s->undone == 1 && !shown(ui, id));
    move(ui, 1, 699);
    vivid_toast(ui, (VividToast){.message = "One", .seconds = VV_TOAST_STAY});
    id = vivid_toast(ui, (VividToast){.message = "Two", .button = "Undo", .action = UNDO});
    rest(ui, 0.3);
    click(ui, vivid_key("save"));
    CHECK(s->presses == 1);
    vivid_focus_key(ui, vivid_subkey(card(id), "button"));
    rest(ui, 3);
    CHECK(shown(ui, id));
    vivid_keyboard(ui, VV_ESCAPE, 0);
    frame(ui);
    CHECK(!shown(ui, id) && vivid_toast_count(ui) == 1);
    s->dialog = true;
    frame(ui);
    id = vivid_toast(ui, (VividToast){.message = "Two", .button = "Undo", .action = UNDO,
        .seconds = VV_TOAST_STAY});
    rest(ui, 0.3);
    click(ui, vivid_subkey(card(id), "button"));
    CHECK(s->undone == 2 && s->dialog);
    vivid_keyboard(ui, VV_TAB, 0);
    frame(ui);
    CHECK(vivid_focused(ui, "inside") || vivid_key_focused(ui, part("dialog", "close")));
    vivid_toast_clear(ui);
}

static void places(Vivid *ui, State *s) {
    static const float x[] = {264, 140, 16};
    for (int place = VV_TOAST_TOPRIGHT; place <= VV_TOAST_BOTTOMLEFT; ++place) {
        enter(ui, s, (State){.stack = true, .place = (VividToastPlace)place});
        const uint64_t old = vivid_toast(ui, (VividToast){.message = "Old"}),
            young = vivid_toast(ui, (VividToast){.message = "New"});
        rest(ui, 0.3);
        VividRect a = {0}, b = {0};
        CHECK(vivid_rect(ui, card(old), &a) && vivid_rect(ui, card(young), &b));
        NEAR(a.x, x[place % 3]);
        if (place < VV_TOAST_BOTTOMRIGHT) { NEAR(a.y, 16); CHECK(b.y > a.y); }
        else { NEAR(a.y + a.h, 684); CHECK(b.y < a.y); }
        vivid_toast_clear(ui);
    }
    vivid_toast(ui, (VividToast){.message = "Left open when the window closes."});
    frame(ui);
}

int main(void) {
    State s = {0};
    const VividApp app = {.view = view, .update = update};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    alerts(ui, &s);
    loaders(ui, &s);
    meters(ui, &s);
    timeouts(ui, &s);
    queue(ui, &s);
    actions(ui, &s);
    places(ui, &s);
    CHECK(!vivid_stats(ui).overflow);
    vivid_destroy(ui);
    return REPORT("Feedback");
}
