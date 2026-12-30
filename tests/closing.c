#include "check.h"

#include "../src/internal.h"

typedef struct Room Room;
struct Room {
    Vivid *ui;
    Room *shuts;
    Room *opens;
    bool turns;
    unsigned heard, layouts;
    float last;
};

static void view(Vivid *ui, const void *data) { (void)ui; (void)data; }
static bool update(void *data, VividEvent e);
static const VividApp app = {.view = view, .update = update};

static bool update(void *data, VividEvent e) {
    Room *r = data;
    if (e.kind != VV_APPEARANCE && e.kind != VV_KEYBOARD) return false;
    if (e.kind == VV_KEYBOARD) r->layouts++;
    else { r->heard++; r->last = e.value; }
    if (r->shuts && r->shuts->ui) { vivid_destroy(r->shuts->ui); r->shuts->ui = NULL; }
    if (r->opens && !r->opens->ui) r->opens->ui = vivid_open(e.ui, &app, r->opens);
    if (r->turns) { r->turns = false; vv_appearance(e.ui->hub, !e.ui->hub->dark); }
    return false;
}

enum { ROOMS = 5 };
static void open(Room rooms[ROOMS]) {
    memset(rooms, 0, ROOMS * sizeof(*rooms));
    rooms[0].ui = vivid_create(&app, &rooms[0]);
    for (unsigned i = 1; i < ROOMS - 1; ++i) rooms[i].ui = vivid_open(rooms[0].ui, &app, &rooms[i]);
}

static void shut(Room rooms[ROOMS]) { for (unsigned i = 0; i < ROOMS; ++i) vivid_destroy(rooms[i].ui); }

static void dark(VvHub *hub) { vv_appearance(hub, !hub->dark); }
static void bars(VvHub *hub) { vv_scrollbars(hub, !hub->scrollbars_hide); }

static void leaving(void (*change)(VvHub *), unsigned who, unsigned gone) {
    Room rooms[ROOMS];
    open(rooms);
    rooms[who].shuts = &rooms[gone];
    change(rooms[who].ui->hub);
    for (unsigned i = 0; i < ROOMS - 1; ++i) {
        const unsigned heard = rooms[i].heard + rooms[i].layouts;
        if (heard != (i != gone || gone < who))
            fprintf(stderr, "window %u closes %u: %u hears it %u times\n", who, gone, i, heard);
        CHECK(heard == (i != gone || gone < who));
        CHECK(!rooms[i].ui || vivid_changed(rooms[i].ui));
    }
    shut(rooms);
}

int main(void) {
    static void (*const changes[])(VvHub *) = {dark, bars, vv_keyboard_changed};
    for (unsigned c = 0; c < 3; ++c)
        for (unsigned who = 0; who < ROOMS - 1; ++who)
            for (unsigned gone = 0; gone < ROOMS - 1; ++gone) if (who != gone) leaving(changes[c], who, gone);
    Room rooms[ROOMS];
    open(rooms);
    rooms[1].opens = &rooms[4];
    dark(rooms[0].ui->hub);
    CHECK(rooms[4].ui && !rooms[4].heard && rooms[3].heard == 1);
    rooms[1].turns = true;
    dark(rooms[0].ui->hub);
    for (unsigned i = 0; i < ROOMS; ++i)
        CHECK(rooms[i].heard && rooms[i].last == (float)rooms[0].ui->hub->dark);
    shut(rooms);
    return REPORT("Closing");
}
