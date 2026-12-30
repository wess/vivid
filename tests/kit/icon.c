#include "../check.h"

#include <vivid/kit.h>
#include "../../src/kit/kit.h"

static const VividOption steps[] = {{.label = "One", .icon = "\xf0\x9f\x8e\x89"}, {.label = "Two",
    .icon = "no-such-icon"}, {.label = "Three"}};
static const VividOption lines[] = {{.label = "Cake", .icon = "\xf0\x9f\x8e\x82"}, {.label = "Tea"}};

static void view(Vivid *ui, const void *data) {
    (void)data;
    Column(.padding = 20, .gap = 10, .width = 400, .align = VV_START) {
        ActionIcon("+", .label = "Add", .key = "plus");
        ActionIcon("check", .label = "Done", .key = "check");
        ActionIcon("chekc", .label = "Typo", .key = "typo");
        ActionIcon("", .label = "Nothing", .key = "nothing");
        ThemeIcon("A1", .key = "theme");
        Alert("Party", .icon = "\xf0\x9f\x8e\x89", .key = "alert");
        Notification("Text", .title = "News", .icon = "</>", .key = "note");
        NavLink("Home", .icon = "\xf0\x9f\x8f\xa0", .key = "nav", .action = 1);
        List(.items = lines, .count = 2, .icon = "\xe2\x86\x92", .key = "list");
        Stepper(.steps = steps, .count = 3, .active = -1, .key = "steps");
        PushButton("Long", .icon = "MUCH TOO LONG FOR AN ICON", .key = "long");
        Icon("\xe2\x98\x85", .size = 30, .key = "star", .label = "Star");
    }
}

static VividId holds(Vivid *ui, const char *key, const char *text) {
    const VividId top = vv_lookup(ui, vivid_key(key));
    for (VividId id = 1; id <= ui->count; ++id) {
        VividId up = id;
        while (up && up != top) up = ui->nodes[up].parent;
        if (top && up && ui->nodes[id].desc.text && !strcmp(ui->nodes[id].desc.text, text)) return id;
    }
    return 0;
}

static bool lucide(Vivid *ui, const char *key) {
    const VividId top = vv_lookup(ui, vivid_key(key));
    for (VividId id = top; top && id <= ui->count &&
        (id == top || ui->nodes[id].depth > ui->nodes[top].depth); ++id)
        if (ui->nodes[id].desc.font && !strcmp(ui->nodes[id].desc.font, "lucide")) return true;
    return false;
}

int main(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    vivid_frame(ui, 600, 900, 1, 1);
    const VividId plus = holds(ui, "plus", "+");
    CHECK(plus && !ui->nodes[plus].desc.font && !lucide(ui, "plus") && lucide(ui, "check") &&
        !holds(ui, "check", "check"));
    CHECK(holds(ui, "theme", "A1") && holds(ui, "alert", "\xf0\x9f\x8e\x89") && holds(ui, "note", "</>") &&
        holds(ui, "nav", "\xf0\x9f\x8f\xa0"));
    CHECK(holds(ui, "list", "\xf0\x9f\x8e\x82") && holds(ui, "list", "\xe2\x86\x92") &&
        holds(ui, "steps", "\xf0\x9f\x8e\x89") && holds(ui, "steps", "3"));
    const VividId star = holds(ui, "star", "\xe2\x98\x85");
    CHECK(star && ui->nodes[star].rect.h == 30 && ui->nodes[star].rect.w >= 30 && ui->nodes[star].desc.label);
    const VividId wide = holds(ui, "long", "MUCH TOO LONG FOR AN ICON");
    CHECK(wide && ui->nodes[wide].rect.w <= ui->nodes[wide].rect.h * 4);
    CHECK(!holds(ui, "typo", "chekc") && !holds(ui, "steps", "no-such-icon") && !lucide(ui, "nothing"));
    const bool marks = vv_icon_drawn("chekc");
    CHECK(lucide(ui, "typo") == marks && (holds(ui, "steps", "2") == 0) == marks);
    CHECK(vv_icon_drawn("check") && vv_icon_drawn("+") && vv_icon_drawn("x") &&
        !vv_icon_drawn("") && !vv_icon_drawn(NULL));
    vivid_destroy(ui);
    return REPORT("Icon slots");
}
