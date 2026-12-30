#include "../check.h"

#include <vivid/kit.h>
#include "../../src/kit/overlay/items.h"

enum { TOLD = 1, FIRST, INNER, SECOND, DEEP };
static const VividMenuItem deepest[] = {{"Deep", .action = DEEP}};
static const VividMenuItem inner[] = {{"Off", .action = INNER, .disabled = true}, {"Inside", .action = INNER},
    {"Second", .action = SECOND}, {"Deeper", .items = deepest, .count = 1}};
static const VividMenuItem more[] = {{"Open", .action = FIRST}, {"Sub", .items = inner, .count = 4},
    {"Other", .items = deepest, .count = 1}};
static const VividOption trail[] = {{.label = "Home"}, {.label = "Docs"}, {.label = "Here"}};
static VividEvent last, before;
static unsigned count;

static bool seen(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui; (void)context;
    before = *e;
    return false;
}

static void view(Vivid *ui, const void *data) {
    (void)data;
    Column(.padding = 20, .gap = 10, .width = 400, .align = VV_START) {
        Anchor("Link", .key = "link", .action = TOLD, .on = seen);
        Breadcrumbs(.items = trail, .count = 3, .key = "trail", .action = TOLD);
        Panel("Panel", .key = "panel", .collapsible = true, .action = TOLD) Text("Inside");
        Checkbox("Check", .key = "check", .action = TOLD);
        ToggleSwitch("Switch", .key = "switch", .action = TOLD);
        Chip("Chip", .key = "chip", .action = TOLD);
        Radio("Radio", .key = "radio", .action = TOLD);
        SegmentedControl(trail, .count = 3, .selected = 1, .key = "segments",
            .label = "Place", .action = TOLD);
        CopyButton("text", .key = "copy", .action = TOLD);
        CloseButton(.key = "close", .action = TOLD);
        PushButton("Button", .key = "button", .action = TOLD);
        Menu("More", .key = "more", .items = more, .count = 3, .on = seen);
    }
}

static bool update(void *data, VividEvent e) {
    (void)data;
    if (e.action == TOLD) { last = e; count++; }
    return false;
}

static double now;
static void frame(Vivid *ui) { vivid_frame(ui, 600, 900, 1, now += 0.016); }

static void press(Vivid *ui, const char *name) {
    const VividId top = vv_lookup(ui, vivid_key(name));
    VividId id = top;
    while (id && id <= ui->count && !vv_focusable(&ui->nodes[id])) id++;
    CHECK(top && id <= ui->count);
    const VividRect r = ui->nodes[id].rect;
    last = (VividEvent){0};
    count = 0;
    for (int clicks = 1; clicks <= 2; ++clicks) for (int up = 0; up < 2; ++up)
        vivid_mouse(ui, (VividPointer){.kind = up ? VV_POINTER_UP : VV_POINTER_DOWN, .x = r.x + 5,
            .y = r.y + 6, .button = VV_PRIMARY, .modifiers = VV_ALT | VV_SHIFT, .clicks = clicks});
    if (count != 2 || last.modifiers != (VV_ALT | VV_SHIFT) || last.clicks != 2 || last.button != VV_PRIMARY)
        fprintf(stderr, "%s: %u events, modifiers %u, clicks %d, button %d\n", name, count, last.modifiers,
            last.clicks, last.button);
    CHECK(count == 2 && last.modifiers == (VV_ALT | VV_SHIFT) && last.clicks == 2 &&
        last.button == VV_PRIMARY);
    CHECK(last.x == r.x + 5 && last.y == r.y + 6 && last.key == vivid_key(name));
    frame(ui);
}

static void keys(Vivid *ui, const VividKeyboardKey *all, unsigned count_of, unsigned action) {
    CHECK(vivid_focus(ui, "more"));
    vivid_keyboard(ui, VV_ENTER, 0);
    frame(ui);
    before = (VividEvent){0};
    for (unsigned i = 0; i < count_of; ++i) vivid_keyboard(ui, all[i], 0);
    CHECK(before.kind == VV_INVOKE && before.action == action);
    frame(ui);
    CHECK(!vv_menu_state(ui, vivid_key("more"))->open);
}
#define KEYS(action, ...) keys(ui, (const VividKeyboardKey[]){__VA_ARGS__}, sizeof((const VividKeyboardKey[]){__VA_ARGS__}) / sizeof(VividKeyboardKey), action)

static void click(Vivid *ui, VividRect r) {
    for (int down = 1; down >= 0; --down) vivid_pointer(ui, r.x + 10, r.y + 5, down);
}

static VividRect row_of(Vivid *ui, unsigned level, size_t i) {
    VividRect r = {0};
    CHECK(vivid_rect(ui, vivid_indexkey(vivid_indexkey(vivid_subkey(vivid_key("more"), "item"), level), i),
        &r));
    return r;
}

static void menus(Vivid *ui) {
    KEYS(FIRST, VV_ENTER);
    KEYS(INNER, VV_DOWN, VV_RIGHT, VV_ENTER);
    KEYS(INNER, VV_DOWN, VV_ENTER, VV_ENTER);
    KEYS(SECOND, VV_DOWN, VV_RIGHT, VV_DOWN, VV_SPACE);
    KEYS(DEEP, VV_DOWN, VV_RIGHT, VV_END, VV_RIGHT, VV_ENTER);
    KEYS(FIRST, VV_DOWN, VV_RIGHT, VV_END, VV_RIGHT, VV_LEFT, VV_LEFT, VV_UP, VV_ENTER);
    KEYS(DEEP, VV_DOWN, VV_RIGHT, VV_LEFT, VV_DOWN, VV_RIGHT, VV_ENTER);
    CHECK(vivid_focus(ui, "more"));
    vivid_keyboard(ui, VV_ENTER, 0);
    frame(ui);
    vivid_keyboard(ui, VV_DOWN, 0);
    vivid_keyboard(ui, VV_RIGHT, 0);
    frame(ui);
    const VividRect second = row_of(ui, 1, 2);
    vivid_keyboard(ui, VV_LEFT, 0);
    vivid_keyboard(ui, VV_DOWN, 0);
    vivid_keyboard(ui, VV_RIGHT, 0);
    click(ui, second);
    CHECK(before.kind == VV_INVOKE && before.action == SECOND);
    frame(ui);
}

int main(void) {
    static const char *const names[] = {"link", "trail", "panel", "check", "switch", "chip", "radio",
        "segments", "close", "button"};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, NULL);
    frame(ui);
    for (unsigned i = 0; i < sizeof(names) / sizeof(*names); ++i) press(ui, names[i]);
    press(ui, "link");
    CHECK(before.clicks == 2 && before.modifiers == (VV_ALT | VV_SHIFT) && before.action == TOLD);
    CHECK(vivid_focus(ui, "check"));
    vivid_keyboard(ui, VV_SPACE, VV_SHIFT);
    CHECK(last.kind == VV_CHANGE && last.modifiers == VV_SHIFT && last.clicks == 1 &&
        !last.button && last.x == 0);
    CHECK(vivid_focus(ui, "more"));
    vivid_keyboard(ui, VV_ENTER, 0);
    frame(ui);
    vivid_keyboard(ui, VV_ENTER, VV_SHIFT);
    CHECK(before.kind == VV_INVOKE && before.action == FIRST && before.modifiers == VV_SHIFT);
    frame(ui);
    CHECK(!ui->cause);
    vv_send(ui, &(VvWire){.action = TOLD}, (VividEvent){.kind = VV_CHANGE});
    CHECK(!last.modifiers && !last.clicks);
    menus(ui);
    vivid_destroy(ui);
    return REPORT("Presses");
}
