#include "../check.h"

#include "../../src/internal.h"
#include <vivid/kit.h>

typedef struct { unsigned presses, action; int64_t index; char text[64]; bool stop, off;
    VividScale size; } State;
enum { GO = 1, ICON, CLOSE, COPY };

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    if (s->size) {
        Row(.gap = 4, .align = VV_START, .wrap = true) {
            PushButton("Go", .key = "0", .size = s->size, .action = GO);
            ActionIcon("heart", .key = "1", .size = s->size, .action = GO);
            ActionIcon("heart", .key = "2", .size = s->size, .variant = VV_OUTLINE,
                .loading = true, .action = GO);
            CloseButton(.key = "3", .size = s->size, .action = GO);
            CopyButton("a", .key = "4", .size = s->size, .action = GO);
            CopyButton("a", .key = "5", .size = s->size, .action = GO, .compact = true);
            ActionIcon("heart", .key = "6", .size = s->size, .width = 80, .action = GO);
        }
        return;
    }
    Column(.padding = 20, .gap = 10, .width = 400) {
        PushButton("Go", .action = GO, .index = 3, .disabled = s->off);
        PushButton("Busy", .action = GO, .loading = s->stop);
        PushButton("Wide", .action = GO, .full = true, .size = VV_XL);
        PushButton(NULL, .key = "bare", .icon = "plus", .action = GO);
        ActionIcon("heart", .label = "Like", .action = ICON, .disabled = s->off);
        CloseButton(.action = CLOSE, .index = 9);
        CloseButton(.label = "Stuck", .key = "stuck", .action = CLOSE, .disabled = true);
        CopyButton("hello world", .action = COPY, .key = "copy");
        CopyButton("quiet", .key = "quiet", .compact = true, .seconds = 0.5f);
        CopyButton(NULL, .key = "nothing", .action = COPY);
        CopyButton("no", .key = "off", .action = COPY, .disabled = true);
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    if (e.kind != VV_PRESS) return false;
    s->presses++;
    s->action = e.action;
    s->index = e.index;
    snprintf(s->text, sizeof(s->text), "%s", e.text ? e.text : "");
    return true;
}

static double now;
static void frame(Vivid *ui) { vivid_frame(ui, 440, 700, 1, now += 0.016); }
static void click(Vivid *ui, const char *key) {
    const VividRect r = rect_of(ui, key);
    for (int down = 1; down >= 0; --down) {
        vivid_pointer(ui, r.x + r.w / 2, r.y + r.h / 2, down);
        frame(ui);
    }
}

static void key(Vivid *ui, VividKeyboardKey k) { vivid_keyboard(ui, k, 0); frame(ui); }
static bool idle(Vivid *ui) { frame(ui); return !vivid_changed(ui) && !isfinite(vivid_deadline(ui)); }

static bool shows(Vivid *ui, const char *text) {
    static char tree[65536];
    FILE *file = tmpfile();
    if (!file) return false;
    vivid_tree(ui, file);
    rewind(file);
    tree[fread(tree, 1, sizeof(tree) - 1, file)] = 0;
    fclose(file);
    return strstr(tree, text) != NULL;
}

static void presses(Vivid *ui, State *s) {
    CHECK(vivid_activate(ui, "Go") && s->presses == 1 && s->action == GO && s->index == 3);
    CHECK(vivid_focus(ui, "Go"));
    key(ui, VV_ENTER);
    key(ui, VV_SPACE);
    vivid_key_up(ui, VV_SPACE, 0);
    CHECK(s->presses == 3);
    s->off = s->stop = true;
    frame(ui);
    CHECK(!vivid_activate(ui, "Go") && !vivid_activate(ui, "Busy") &&
        !vivid_activate(ui, "Like") && s->presses == 3);
    CHECK(vivid_changed(ui));
    s->off = s->stop = false;
    frame(ui);
    CHECK(vivid_activate(ui, "Like") && s->action == ICON);
    click(ui, "bare");
    CHECK(s->presses == 5);
    VividRect wide = {0};
    vivid_rect(ui, vivid_key("Wide"), &wide);
    NEAR(wide.w, 360);
    NEAR(wide.h, 60);
}

static void closing(Vivid *ui, State *s) {
    s->presses = 0;
    CHECK(vivid_activate(ui, "Close") && s->presses == 1 && s->action == CLOSE && s->index == 9);
    CHECK(vivid_focus(ui, "Close"));
    key(ui, VV_ENTER);
    CHECK(s->presses == 2);
    click(ui, "stuck");
    CHECK(s->presses == 2 && !vivid_focus(ui, "stuck"));
}

static void copying(Vivid *ui, State *s) {
    s->presses = 0;
    vivid_clipboard_set(ui, "before");
    const float width = rect_of(ui, "copy").w;
    CHECK(idle(ui) && !shows(ui, "\"label\":\"Copied\",\"bounds\":[20"));
    click(ui, "copy");
    CHECK(!strcmp(vivid_clipboard(ui), "hello world") && s->presses == 1 && s->action == COPY &&
        !strcmp(s->text, "hello world"));
    CHECK(shows(ui, "\"role\":\"button\",\"key\":\"copy\",\"label\":\"Copied\"") ||
        shows(ui, "\"label\":\"Copied\",\"bounds\":[20"));
    NEAR(rect_of(ui, "copy").w, width);
    CHECK(!vivid_changed(ui) && vivid_deadline(ui) > now + 1 && vivid_deadline(ui) < now + 1.3);
    now += 1.3;
    CHECK(idle(ui) && !shows(ui, "\"label\":\"Copied\",\"bounds\":[20"));
    CHECK(vivid_focus(ui, "quiet"));
    key(ui, VV_ENTER);
    CHECK(!strcmp(vivid_clipboard(ui), "quiet") && s->presses == 1 && vivid_deadline(ui) < now + 0.6);
    click(ui, "nothing");
    click(ui, "off");
    CHECK(s->presses == 1 && !strcmp(vivid_clipboard(ui), "quiet"));
}

static void targets(Vivid *ui, State *s) {
    static const float marks[] = {18, 22, 28, 34, 44};
    for (s->size = VV_XS; s->size <= VV_XL; ++s->size) {
        frame(ui);
        for (char name[] = "0"; *name < '7'; ++*name) {
            const VividRect r = rect_of(ui, name);
            CHECK(r.w >= 24 && r.h >= 24);
            if (*name == '2') continue;
            s->presses = 0;
            for (int down = 1; down >= 0; --down) {
                vivid_pointer(ui, r.x + r.w / 2, r.y + 1, down);
                frame(ui);
            }
            CHECK(s->presses == 1);
        }
        const float mark = marks[s->size - VV_XS];
        const VvNode *n = &ui->nodes[vv_lookup(ui, vivid_key("2"))],
            *look = mark < 24 ? &ui->nodes[n->first] : n;
        NEAR(look->rect.w, mark);
        NEAR(look->rect.h, mark);
        CHECK(look->desc.border > 0 && (look == n || !(n->desc.border > 0)));
        NEAR(rect_of(ui, "6").w, 80);
    }
    s->size = 0;
}

static VividColor ink_of(const Vivid *ui, const char *text) {
    for (VividId id = 1; id <= ui->count; ++id) {
        const VividNode *n = &ui->nodes[id].desc;
        if (n->text && !strcmp(n->text, text)) return n->ink;
    }
    return (VividColor){0};
}

static bool same(VividColor a, VividColor b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

static void filled(Vivid *ui, const void *data) {
    (void)data;
    Label("Before");
    PushButton("Save", .key = "save") {
        CHECK(same(vivid_text_color(ui, parent), ink_of(ui, "Save")));
        Row() {
            Label("Inside");
            Label("Faint", .dimmed = true);
            Label("Red", .color = VV_RED);
            Column(.layer = 2) Label("Floating");
        }
    }
    Label("After");
    ActionIcon("heart", .label = "Like", .variant = VV_FILLED, .color = VV_RED) Label("3");
    Title("Last");
    Text("White", .ink = vivid_text_color(ui, parent));
}

static void inks(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = filled}, NULL);
    for (int i = 0; i < 3; ++i) {
        vivid_frame(ui, 400, 300, 1, 1 + i);
        const VividColor save = ink_of(ui, "Save"), text = vivid_theme(ui)->text;
        CHECK(!same(save, text) && same(ink_of(ui, "Inside"), save) && same(ink_of(ui, "Faint"), save));
        CHECK(!same(ink_of(ui, "Red"), save) && same(ink_of(ui, "Floating"), text) &&
            same(ink_of(ui, "3"), save));
        CHECK(same(ink_of(ui, "Before"), text) && same(ink_of(ui, "After"), text) &&
            same(ink_of(ui, "Last"), text) && same(ink_of(ui, "White"), text));
    }
    vivid_destroy(ui);
}

int main(void) {
    inks();
    State s = {0};
    const VividApp app = {.view = view, .update = update};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    presses(ui, &s);
    closing(ui, &s);
    copying(ui, &s);
    targets(ui, &s);
    CHECK(!vivid_stats(ui).overflow);
    vivid_destroy(ui);
    return REPORT("Buttons");
}
