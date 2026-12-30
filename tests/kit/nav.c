#include "../check.h"

#include "../../src/kit/nav/pages.h"
#include <vivid/kit.h>

typedef struct {
    int64_t page, total, step, link;
    int siblings, boundaries;
    unsigned crumbs, links, turns, invoked, pages, status;
    int64_t crumb;
    float value;
    size_t count;
    bool edges, off, open;
} State;
enum { CRUMB = 1, LINK, FOLDER, PAGE, STATUS, HOME = 100, API, GUIDE, PRICING };

static const VividOption path[] = {{.label = "Home"}, {.label = "Gone", .disabled = true},
    {.label = "Work"}, {.label = "Here"}};
static const VividMenuItem docs[] = {{"Guide", .action = GUIDE}, {"API", .action = API}};
static const VividMenuItem site[] = {{"Home", .action = HOME}, {"Docs", .items = docs, .count = 2},
    {"Pricing", .action = PRICING}};
static const VividOption steps[] = {{.label = "Account"},
    {.label = "Team", .detail = "Invite"}, {.label = "Done"}};

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    Column(.padding = 20, .gap = 12, .width = VV_FILL, .align = VV_STRETCH) {
        PushButton("Before", .key = "before", .self = VV_SELF_START);
        Breadcrumbs(.key = "path", .items = path, .count = s->count, .action = CRUMB,
            .index = 9, .disabled = s->off);
        Breadcrumbs(.key = "text", .items = path, .count = s->count);
        NavigationMenu(.key = "site", .items = site, .count = 3, .active = API, .disabled = s->off,
            .self = VV_SELF_START);
        NavLink("Inbox", .key = "inbox", .badge = "3", .active = s->link == 1, .action = LINK,
            .index = 1, .disabled = s->off);
        NavLink("Folder", .key = "folder", .nested = true, .open = s->open,
            .action = FOLDER, .disabled = s->off)
            NavLink("Inside", .key = "inside", .action = LINK, .index = 2);
        Pagination(.key = "pages", .page = s->page, .total = s->total, .siblings = s->siblings,
            .boundaries = s->boundaries, .edges = s->edges, .action = PAGE, .disabled = s->off);
        Stepper(.key = "steps", .steps = steps, .count = s->count < 3 ? s->count : 3, .active = s->step);
        StatusBar(.key = "bar") {
            StatusGroup(.key = "left", .side = VV_STATUS_LEFT) StatusItem("main", .key = "branch",
                .action = STATUS, .disabled = s->off);
            StatusGroup(.key = "center", .side = VV_STATUS_CENTER) StatusItem("Saved", .key = "saved");
            StatusGroup(.key = "right", .side = VV_STATUS_RIGHT) StatusItem("UTF-8", .key = "coding");
        }
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    s->value = e.value;
    if (e.kind == VV_INVOKE) { s->invoked = e.action; return true; }
    switch (e.action) {
        case CRUMB: s->crumbs++; s->crumb = e.index; return true;
        case LINK: s->links++; s->link = e.index; return true;
        case FOLDER: s->turns++; return true;
        case PAGE: s->pages++; s->page = e.index; return true;
        case STATUS: s->status++; return true;
        default: return false;
    }
}

static double now;
static void frame(Vivid *ui) { vivid_frame(ui, 800, 700, 1, now += 0.016); }
static void click(Vivid *ui, VividKey key) {
    VividRect r = {-100, -100, 0, 0};
    vivid_rect(ui, key, &r);
    for (int button = -1; button < 3; button += 1) {
        if (button == 2) break;
        vivid_pointer(ui, r.x + r.w / 2, r.y + r.h / 2, button < 0 ? -1 : !button);
        frame(ui);
    }
}

static void key(Vivid *ui, VividKeyboardKey k) { vivid_keyboard(ui, k, 0); frame(ui); }
static VividKey part(const char *key, const char *name) { return vivid_subkey(vivid_key(key), name); }
static VividKey crumb(size_t i) { return vivid_indexkey(vivid_key("path"), i); }
static VividKey page(int64_t i) { return vivid_indexkey(part("pages", "page"), (uint64_t)i); }
static void reset(Vivid *ui, State *s) {
    *s = (State){.count = 4, .page = 5, .total = 20, .step = 1};
    vivid_blur(ui);
    vivid_pointer(ui, 790, 690, -1);
    frame(ui);
    frame(ui);
}

static bool same(int64_t at, int64_t total, int siblings, int boundaries, const int64_t *want, size_t count) {
    int64_t cells[VV_PAGE_CELLS];
    return vv_pages(cells, at, total, siblings, boundaries) == count &&
        !memcmp(cells, want, count * sizeof(*want));
}
#define PAGES(at, total, siblings, boundaries, ...) \
    CHECK(same((at), (total), (siblings), (boundaries), (const int64_t[]){__VA_ARGS__}, sizeof((int64_t[]){__VA_ARGS__}) / sizeof(int64_t)))

static void ranges(void) {
    PAGES(3, 5, 1, 1, 1, 2, 3, 4, 5);
    PAGES(1, 1, 1, 1, 1);
    PAGES(5, 10, 1, 1, 1, 0, 4, 5, 6, 0, 10);
    PAGES(1, 10, 1, 1, 1, 2, 3, 4, 5, 0, 10);
    PAGES(4, 10, 1, 1, 1, 2, 3, 4, 5, 0, 10);
    PAGES(7, 10, 1, 1, 1, 0, 6, 7, 8, 9, 10);
    PAGES(10, 10, 1, 1, 1, 0, 6, 7, 8, 9, 10);
    PAGES(5, 10, -1, 1, 1, 0, 5, 0, 10);
    PAGES(5, 10, 1, -1, 0, 4, 5, 6, 0);
    PAGES(10, 20, 2, 2, 1, 2, 0, 8, 9, 10, 11, 12, 0, 19, 20);
    int64_t cells[VV_PAGE_CELLS];
    CHECK(vv_pages(cells, 1, 0, 1, 1) == 0 && vv_pages(cells, 1, -5, 1, 1) == 0);
    for (int siblings = -1; siblings < 14; siblings += 3)
        for (int ends = -1; ends < 14; ends += 3) for (int64_t total = 1; total < 60; total += 7) {
        const size_t length = vv_pages(cells, 1, total, siblings, ends);
        for (int64_t at = 1; at <= total; ++at) {
            const size_t n = vv_pages(cells, at, total, siblings, ends);
            bool found = false, good = n == length && n <= VV_PAGE_CELLS;
            int64_t last = 0;
            for (size_t i = 0; i < n; ++i) {
                found |= cells[i] == at;
                if (!cells[i]) continue;
                good &= i && !cells[i - 1] ? cells[i] > last + 2 : cells[i] == last + 1;
                last = cells[i];
            }
            CHECK(good && found);
        }
    }
    CHECK(vv_pages(cells, INT64_MAX, INT64_MAX, INT32_MAX, INT32_MAX) == 43 && cells[42] == INT64_MAX);
    CHECK(vv_pages(cells, INT64_MIN, INT64_MAX, 1, 1) == 7 && cells[1] == 2);
}

static void breadcrumbs(Vivid *ui, State *s) {
    reset(ui, s);
    click(ui, crumb(2));
    CHECK(s->crumbs == 1 && s->crumb == 2);
    click(ui, crumb(0));
    CHECK(s->crumbs == 2 && s->crumb == 0);
    CHECK(!vivid_rect(ui, crumb(1), NULL) && !vivid_rect(ui, crumb(3), NULL));
    CHECK(!vivid_rect(ui, vivid_indexkey(vivid_key("text"), 0), NULL));
    vivid_focus(ui, "before");
    key(ui, VV_TAB);
    CHECK(vivid_key_focused(ui, crumb(0)));
    key(ui, VV_RIGHT);
    CHECK(vivid_key_focused(ui, crumb(2)));
    key(ui, VV_ENTER);
    CHECK(s->crumbs == 3 && s->crumb == 2);
    key(ui, VV_RIGHT);
    CHECK(vivid_key_focused(ui, crumb(0)));
    key(ui, VV_END);
    CHECK(vivid_key_focused(ui, crumb(2)));
    vivid_keyboard(ui, VV_TAB, 0);
    frame(ui);
    CHECK(!vivid_key_focused(ui, crumb(0)));
    s->off = true;
    frame(ui);
    CHECK(!vivid_rect(ui, crumb(0), NULL));
    s->count = 0;
    frame(ui);
    CHECK(rect_of(ui, "path").h >= 0);
}

static void navigation(Vivid *ui, State *s) {
    reset(ui, s);
    const VividKey label = part("site", "label");
    click(ui, vivid_indexkey(label, 2));
    CHECK(s->invoked == PRICING && vivid_stats(ui).layers == 0);
    click(ui, vivid_indexkey(label, 1));
    CHECK(vivid_stats(ui).layers == 1);
    key(ui, VV_DOWN);
    key(ui, VV_DOWN);
    key(ui, VV_ENTER);
    CHECK(s->invoked == API && vivid_stats(ui).layers == 0);
    vivid_focus_key(ui, vivid_indexkey(label, 0));
    frame(ui);
    key(ui, VV_ENTER);
    CHECK(s->invoked == HOME);
    key(ui, VV_RIGHT);
    key(ui, VV_SPACE);
    CHECK(vivid_stats(ui).layers == 1);
    key(ui, VV_ENTER);
    CHECK(s->invoked == GUIDE);
    s->off = true;
    frame(ui);
    click(ui, vivid_indexkey(label, 1));
    CHECK(vivid_stats(ui).layers == 0);
}

static void links(Vivid *ui, State *s) {
    reset(ui, s);
    click(ui, vivid_key("inbox"));
    CHECK(s->links == 1 && s->link == 1);
    vivid_focus(ui, "inbox");
    key(ui, VV_ENTER);
    CHECK(s->links == 2);
    CHECK(!vivid_rect(ui, vivid_key("inside"), NULL));
    click(ui, vivid_key("folder"));
    CHECK(s->turns == 1 && s->value == 1 && vivid_rect(ui, vivid_key("inside"), NULL));
    CHECK(rect_of(ui, "inside").x > rect_of(ui, "folder").x);
    click(ui, vivid_key("inside"));
    CHECK(s->link == 2);
    vivid_focus(ui, "folder");
    key(ui, VV_RIGHT);
    CHECK(s->turns == 1);
    key(ui, VV_LEFT);
    CHECK(s->turns == 2 && s->value == 0 && !vivid_rect(ui, vivid_key("inside"), NULL));
    key(ui, VV_LEFT);
    CHECK(s->turns == 2);
    key(ui, VV_SPACE);
    CHECK(s->turns == 3 && s->value == 1);
    s->off = true;
    frame(ui);
    click(ui, vivid_key("inbox"));
    click(ui, vivid_key("folder"));
    CHECK(s->links == 3 && s->turns == 3 && vivid_rect(ui, vivid_key("inside"), NULL));
}

static void pagination(Vivid *ui, State *s) {
    reset(ui, s);
    click(ui, page(6));
    CHECK(s->pages == 1 && s->page == 6);
    click(ui, part("pages", "back"));
    CHECK(s->page == 5);
    click(ui, part("pages", "next"));
    CHECK(s->page == 6 && !vivid_rect(ui, part("pages", "last"), NULL));
    const VividRect before = rect_of(ui, "pages");
    VividRect arrow, moved;
    vivid_rect(ui, part("pages", "next"), &arrow);
    vivid_focus_key(ui, part("pages", "next"));
    frame(ui);
    while (s->page < 20) {
        const int64_t was = s->page;
        key(ui, VV_ENTER);
        CHECK(s->page == was + 1 && vivid_rect(ui, part("pages", "next"), &moved));
        NEAR(arrow.x, moved.x);
        if (s->page == was) break;
    }
    frame(ui);
    CHECK(vivid_key_focused(ui, page(20)));
    NEAR(before.h, rect_of(ui, "pages").h);
    const unsigned presses = s->pages;
    click(ui, part("pages", "next"));
    CHECK(s->pages == presses);
    vivid_focus_key(ui, page(20));
    key(ui, VV_LEFT);
    CHECK(vivid_key_focused(ui, page(19)));
    key(ui, VV_HOME);
    CHECK(vivid_key_focused(ui, part("pages", "back")));
    key(ui, VV_RIGHT);
    key(ui, VV_SPACE);
    CHECK(s->page == 1 && vivid_key_focused(ui, page(1)));
    s->edges = true;
    frame(ui);
    click(ui, part("pages", "last"));
    CHECK(s->page == 20);
    click(ui, part("pages", "first"));
    CHECK(s->page == 1);
    s->page = -7;
    s->total = 0;
    frame(ui);
    CHECK(vivid_rect(ui, page(1), NULL));
    s->page = s->total = INT64_MAX;
    s->siblings = s->boundaries = 1000;
    frame(ui);
    CHECK(vivid_rect(ui, page(INT64_MAX), NULL));
    s->page = 5;
    s->total = 20;
    s->siblings = s->boundaries = 0;
    s->off = true;
    frame(ui);
    click(ui, page(6));
    CHECK(s->page == 5);
}

static void rest(Vivid *ui, State *s) {
    reset(ui, s);
    for (s->step = -2; s->step < 6; ++s->step) {
        frame(ui);
        CHECK(rect_of(ui, "steps").h == 30 || rect_of(ui, "steps").h > 30);
    }
    s->step = INT64_MIN;
    frame(ui);
    s->count = 0;
    frame(ui);
    CHECK(rect_of(ui, "steps").h <= 1);
    reset(ui, s);
    const VividRect bar = rect_of(ui, "bar"), branch = rect_of(ui, "branch"), saved = rect_of(ui, "saved"),
        coding = rect_of(ui, "coding");
    CHECK(bar.h == 28 && branch.x < saved.x && saved.x < coding.x);
    NEAR(coding.x + coding.w, bar.x + bar.w - 12);
    NEAR(branch.x, bar.x + 12);
    click(ui, vivid_key("branch"));
    click(ui, vivid_key("saved"));
    CHECK(s->status == 1);
    s->off = true;
    frame(ui);
    click(ui, vivid_key("branch"));
    CHECK(s->status == 1);
    frame(ui);
    CHECK(!vivid_changed(ui) && !isfinite(vivid_deadline(ui)));
}

int main(void) {
    State s = {.count = 4, .page = 5, .total = 20, .step = 1};
    const VividApp app = {.view = view, .update = update};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    ranges();
    breadcrumbs(ui, &s);
    navigation(ui, &s);
    links(ui, &s);
    pagination(ui, &s);
    rest(ui, &s);
    CHECK(!vivid_stats(ui).overflow);
    vivid_destroy(ui);
    return REPORT("Navigation");
}
