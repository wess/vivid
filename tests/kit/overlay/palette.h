#include "../../../src/kit/overlay/match.h"

static void matches(void) {
    const char *const texts[] = {"Export as PDF", NULL, "Größe ändern", "Настройки"};
    CHECK(vv_matches("", texts, 4) && vv_matches("  ", texts, 4) && vv_matches("pdf exp", texts, 4));
    CHECK(vv_matches("GRÖSSE", texts, 4) == false && vv_matches("GRÖßE ÄND", texts, 4) &&
        vv_matches("НАСТ", texts, 4));
    CHECK(!vv_matches("pdf zebra", texts, 4) && !vv_matches("x", NULL, 0) &&
        !vv_matches("export as pdf now", texts, 4));
    CHECK(!vv_matches("\xff\xfe", texts, 4) && !vv_matches("\xe2\x82", texts, 4));
}

static void palette(Vivid *ui, State *s) {
    enter(ui, s, (State){.scene = PALETTE, .count = 4});
    vivid_focus(ui, "save");
    s->open = true;
    frame(ui);
    frame(ui);
    CHECK(layers(ui) == 1 && vivid_key_focused(ui, part("palette", "search")));
    key(ui, VV_ENTER);
    CHECK(!s->open && s->order[0] == SHOW && s->order[1] == OPEN && s->index == 5 &&
        vivid_focused(ui, "save"));

    enter(ui, s, (State){.scene = PALETTE, .count = 4, .open = true});
    key(ui, VV_DOWN);
    key(ui, VV_ENTER);
    CHECK(s->order[1] == SAVE);
    s->open = true;
    frame(ui);
    frame(ui);
    vivid_text(ui, "LARGER größe");
    frame(ui);
    key(ui, VV_ENTER);
    CHECK(s->order[3] == COPY);
    s->open = true;
    frame(ui);
    frame(ui);
    vivid_text(ui, "nothing like it");
    frame(ui);
    key(ui, VV_ENTER);
    key(ui, VV_DOWN);
    CHECK(s->open && s->menus == 2);
    key(ui, VV_ESCAPE);
    CHECK(!s->open && s->shuts == 3);

    enter(ui, s, (State){.scene = PALETTE, .count = 4, .open = true});
    key(ui, VV_UP);
    key(ui, VV_ENTER);
    CHECK(s->order[1] == COPY);
    s->open = true;
    frame(ui);
    frame(ui);
    VividPoint at = middle(ui, vivid_indexkey(part("palette", "row"), 1));
    click(ui, at.x, at.y);
    CHECK(s->open && s->menus == 1);
    at = middle(ui, vivid_indexkey(part("palette", "row"), 2));
    move(ui, at.x, at.y);
    key(ui, VV_ENTER);
    CHECK(s->order[3] == SAVE);
    s->open = true;
    frame(ui);
    click(ui, 5, 5);
    CHECK(!s->open);
    enter(ui, s, (State){.scene = PALETTE, .count = 4, .open = true, .index = 1});
    CHECK(vivid_rect(ui, vivid_indexkey(part("palette", "row"), 0), NULL) &&
        !vivid_rect(ui, vivid_indexkey(part("palette", "row"), 1), NULL));
    vivid_text(ui, "zoom");
    frame(ui);
    key(ui, VV_ENTER);
    CHECK(s->order[1] == COPY);
    enter(ui, s, (State){.scene = PALETTE, .count = 0, .open = true});
    key(ui, VV_DOWN);
    key(ui, VV_ENTER);
    CHECK(s->open && !s->menus);
}

static void tour(Vivid *ui, State *s) {
    enter(ui, s, (State){.scene = TOURS, .count = 3});
    vivid_focus(ui, "save");
    s->open = true;
    rest(ui, 0.4);
    VividRect card;
    CHECK(vivid_rect(ui, part("tour", "card"), &card) && !vivid_changed(ui));
    NEAR(card.y, rect_of(ui, "save").y + rect_of(ui, "save").h + 16);
    click_key(ui, "save");
    CHECK(!s->presses && s->open);
    key(ui, VV_ENTER);
    CHECK(s->step == 1 && s->open);
    rest(ui, 0.4);
    CHECK(vivid_rect(ui, part("tour", "card"), &card));
    NEAR(card.x + card.w / 2, 320);
    vivid_activate(ui, "Back");
    frame(ui);
    CHECK(s->step == 0);
    key(ui, VV_LEFT);
    CHECK(s->step == 0);
    key(ui, VV_RIGHT);
    key(ui, VV_RIGHT);
    key(ui, VV_RIGHT);
    CHECK(s->step == 2 && s->open && !s->submits);
    frame(ui);
    CHECK(!vivid_activate(ui, "Skip"));
    key(ui, VV_ENTER);
    CHECK(s->submits == 1 && !s->open && vivid_focused(ui, "save"));
    s->open = true;
    s->step = 0;
    frame(ui);
    vivid_activate(ui, "Skip");
    CHECK(s->shuts == 1 && !s->open);
    s->open = true;
    s->step = -4;
    frame(ui);
    key(ui, VV_ESCAPE);
    CHECK(s->shuts == 2);
    s->open = true;
    s->step = INT64_MAX;
    frame(ui);
    CHECK(vivid_activate(ui, "Finish") && s->submits == 2);
    s->open = true;
    s->count = 0;
    frame(ui);
    CHECK(layers(ui) == 0 && idle(ui));
}

static void reduced(Vivid *ui, State *s) {
    ui->hub->reduced_motion = true;
    enter(ui, s, (State){.scene = DIALOGS, .nested = true});
    s->visible = true;
    frame(ui);
    VividRect r = {0};
    CHECK(vivid_rect(ui, part("inner", "dialog"), &r));
    NEAR(r.x, 280);
    frame(ui);
    CHECK(!vivid_changed(ui));
    enter(ui, s, (State){.scene = COVERS, .visible = true});
    frame(ui);
    CHECK(!vivid_changed(ui));
    enter(ui, s, (State){.scene = TOURS, .count = 3, .open = true});
    frame(ui);
    CHECK(!vivid_changed(ui));
    ui->hub->reduced_motion = false;
}
