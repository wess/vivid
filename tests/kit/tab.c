#include "../check.h"

#include <vivid/kit.h>
#include "../../src/kit/kit.h"

typedef struct { int segments, number, button, menu, box; } State;
static const VividOption sides[] = {{.label = "Left"}, {.label = "Right"}};
static const VividMenuItem items[] = {{"Copy", .action = 9}};

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    Column(.padding = 20, .gap = 10, .width = 300, .align = VV_STRETCH) {
        PushButton("First", .key = "first");
        SegmentedControl(sides, .count = 2, .key = "segments", .label = "Side", .selected = 1,
            .tab_index = s->segments);
        NumberInput("Number", .key = "number", .value = 3, .tab_index = s->number);
        Menu("More", .key = "menu", .items = items, .count = 1, .tab_index = s->menu);
        Paper(.key = "box", .tab_index = s->box) {
            PushButton("Inner", .key = "inner", .tab_index = 5);
            PushButton("Other", .key = "other");
        }
        PushButton("Last", .key = "last", .tab_index = s->button);
    }
}

static const char *at(Vivid *ui) {
    static const char *const all[] = {"first", "segments", "number", "menu", "inner", "other", "last"};
    for (unsigned i = 0; i < sizeof(all) / sizeof(*all); ++i)
        if (vivid_focus_within(ui, vivid_key(all[i]))) return all[i];
    return "nothing";
}

static void walk(State s, bool back, const char *want) {
    char got[160] = "";
    Vivid *ui = vivid_create(&(VividApp){.view = view}, &s);
    vivid_frame(ui, 400, 600, 1, 1);
    for (unsigned i = 0; i < 8; ++i) {
        vivid_keyboard(ui, VV_TAB, back ? VV_SHIFT : 0);
        vivid_frame(ui, 400, 600, 1, 2 + i);
        const char *here = at(ui);
        if (i && !strncmp(got, here, strlen(here))) break;
        snprintf(got + strlen(got), sizeof(got) - strlen(got), "%s ", here);
    }
    if (strcmp(got, want)) fprintf(stderr, "got  %s\nwant %s\n", got, want);
    CHECK(!strcmp(got, want));
    vivid_destroy(ui);
}

int main(void) {
    walk((State){0}, false, "first segments number menu other last inner ");
    walk((State){.button = -1}, false, "first segments number menu other inner ");
    walk((State){.button = 1, .menu = 2}, false, "first segments number other last menu inner ");
    walk((State){.segments = 2, .number = 1}, false, "first menu other last number segments inner ");
    walk((State){.segments = 2, .number = 1}, true, "inner segments number last other menu first ");
    walk((State){.segments = -1, .number = -1}, false, "first menu other last inner ");
    walk((State){.box = 1}, false, "first segments number menu last other inner ");
    walk((State){.box = -1}, false, "first segments number menu last ");
    return REPORT("Tab order");
}
