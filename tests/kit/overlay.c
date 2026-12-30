#include "../check.h"

#include "../../src/internal.h"
#include <vivid/kit.h>

typedef enum { MENUS, PANELS, DIALOGS, DRAWER, COVERS, PALETTE, TOURS } Scene;
typedef struct {
    Scene scene;
    bool open, nested, danger, sticky, visible, controlled, off;
    VividDrawerSide side;
    int64_t step, index, picked;
    unsigned presses, behind, asked, submits, shuts, changes, menus, steps, order[4], orders;
    size_t count;
    float value;
    char text[32];
} State;
enum { SAVE = 1, BEHIND, ASK, STEP, SHOW, PICK, OPENED, HOSTED, COPY = 100, MAIL, OPEN, CUT, LINK, RUN };

static const VividMenuItem share[] = {{"Email", .action = MAIL}, {"Link", .action = LINK}};
static const VividMenuItem items[] = {
    {.label = "Edit"}, {"Copy", .action = COPY, .shortcut = "cmd-c"}, {0}, {"Off", .disabled = true},
    {"Share", .items = share, .count = 2},
};
static const VividMenuItem file[] = {{"Open", .action = OPEN}, {"Share", .items = share, .count = 2}};
static const VividMenuItem edit[] = {{"Cut", .action = CUT}};
static const VividMenuItem bar[] = {
    {"File", .items = file, .count = 2}, {"Off", .items = edit, .count = 1, .disabled = true},
    {"Format", .items = edit, .count = 1}, {"Run", .action = RUN},
};
static const VividSpotlightItem commands[] = {
    {"New file", .group = "File", .action = OPEN, .shortcut = "cmd-n", .index = 5}, {"Paste", .group = "File",
    .action = CUT, .disabled = true}, {"Save", .group = "File", .action = SAVE, .detail = "Writes to disk"},
    {"Zoom in", .group = "View", .action = COPY, .keywords = "larger Größe"},
};
static const VividTourStep steps[] = {
    {"One", "First", .target = "save"}, {"Two", "Second", .target = "nowhere"},
    {.title = "Three", .text = "Third"},
};

static bool eats(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui;
    (void)context;
    return e->kind == VV_KEY_DOWN && e->keyboard == VV_DOWN;
}

static void menus(Vivid *ui, VividId parent, const State *s) {
    MenuBar(.key = "bar", .items = bar, .count = 4, .disabled = s->off);
    TextInput(NULL, .key = "input", .width = 150);
    PushButton("Eats", .key = "eats", .on = eats, .self = VV_SELF_START);
    ContextMenu(.key = "area", .items = items, .count = s->count ? s->count : 5, .disabled = s->off,
            .menu_width = s->value) {
        PushButton("Inside", .key = "inside", .action = SAVE);
        Column(.height = 60);
    }
}

static void panels(Vivid *ui, VividId parent, const State *s) {
    Row(.gap = 10) {
        Popover("Filter", .key = "filter", .action = SHOW, .disabled = s->off, .controlled = s->controlled,
                .open = s->open, .width = 200) {
            PushButton("One", .key = "one", .action = SAVE);
            Select("Pick", .key = "pick", .options = (const VividOption[]){{.label = "A"}, {.label = "B"}},
                .count = 2, .selected = s->picked, .action = PICK);
        }
        PushButton("Own", .key = "own", .on = vivid_popover_toggle, .context = "apart");
        Popover(NULL, .key = "apart", .from = "own") Label("Apart", .key = "body");
        PushButton("Save", .key = "save", .action = SAVE);
    }
    PushButton("Ada", .key = "ada", .margin = {60, 0, 0, 0}, .self = VV_SELF_START, .action = SAVE);
    HoverCard(.key = "card", .from = "ada", .disabled = s->off) PushButton("Follow",
        .key = "follow", .action = SAVE);
    PushButton("Tip", .key = "tip", .margin = {120, 0, 0, 200}, .self = VV_SELF_START, .action = SAVE);
    Tooltip("Saves", .key = "bubble", .from = "tip", .shortcut = "cmd-s", .disabled = s->off);
}

static void hosted(Vivid *ui, VividId parent, void *context) {
    Label("Hosted");
    PushButton(*(bool *)context ? "Again" : "More", .key = "again", .action = ASK);
}

static void dialogs(Vivid *ui, VividId parent, const State *s) {
    PushButton("Save", .key = "save", .action = SAVE);
    PushButton("Ask", .key = "ask", .action = ASK);
    ConfirmModal("Delete it?", .key = "confirm", .message = "No way back.", .open = s->open,
        .danger = s->danger, .action = ASK);
    Modal("Outer", .key = "outer", .open = s->nested, .action = SHOW, .sticky = s->sticky) {
        Select("Pick", .key = "pick", .options = (const VividOption[]){{.label = "A"}, {.label = "B"}},
            .count = 2, .selected = s->picked, .action = PICK);
        Menu("More", .key = "more", .items = items, .count = 5);
        Drawer("Inner", .key = "inner", .open = s->visible, .side = s->side,
            .action = STEP) PushButton("Done", .key = "done", .action = STEP);
    }
    OverlayHost(.key = "host");
}

static void covers(Vivid *ui, VividId parent, const State *s) {
    LoadingOverlay(.key = "cover", .visible = s->visible, .width = 200, .gap = 10) {
        PushButton("Save", .key = "save", .action = SAVE);
        PushButton("Next", .key = "next", .action = SAVE);
    }
    PushButton("Out", .key = "out", .action = SAVE);
}

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    Column(.padding = 20, .gap = 10, .width = VV_FILL, .height = VV_FILL, .key = "root", .action = BEHIND,
            .align = VV_STRETCH) switch (s->scene) {
        case MENUS: menus(ui, parent, s); break;
        case PANELS: panels(ui, parent, s); break;
        case DIALOGS: dialogs(ui, parent, s); break;
        case DRAWER:
            PushButton("Save", .key = "save", .action = SAVE, .self = VV_SELF_START);
            Drawer("Inner", .key = "inner", .open = s->visible, .action = STEP) {
                PushButton("Done", .key = "done", .action = STEP);
                Select("List", .key = "list", .options = (const VividOption[]){{.label = "A"},
                    {.label = "B"}}, .count = 2, .action = PICK);
            }
            PushButton("After", .key = "after", .action = SAVE, .self = VV_SELF_START);
            break;
        case COVERS: covers(ui, parent, s); break;
        case PALETTE:
            PushButton("Save", .key = "save", .action = SAVE);
            Modal("Under", .key = "under", .open = s->nested) Label("Under the search");
            Spotlight(NULL, .key = "palette", .open = s->open, .items = commands, .count = s->count,
                .action = SHOW, .limit = s->index > 0 ? (size_t)s->index : 0);
            break;
        case TOURS:
            PushButton("Save", .key = "save", .action = SAVE);
            Modal("Under", .key = "under", .open = s->nested) Label("Under the tour");
            Tour(.key = "tour", .steps = steps, .count = s->count, .step = s->step,
                .open = s->open, .action = STEP);
            break;
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    static bool more;
    if (vivid_menubar_key(e.ui, &e)) return true;
    if (e.kind == VV_INVOKE) {
        s->menus++;
        s->order[s->orders++ % 4] = e.action;
        s->index = e.index;
        return true;
    }
    s->value = e.value;
    switch (e.action) {
        case SAVE: s->presses++; return true;
        case BEHIND: s->behind++; return true;
        case SHOW:
            s->changes++;
            s->order[s->orders++ % 4] = SHOW;
            if (e.kind == VV_DISMISS) { s->shuts++; s->open = s->nested = false; }
            else s->open = e.value > 0;
            return true;
        case PICK: s->picked = e.index; return true;
        case STEP:
            if (e.kind == VV_CHANGE) s->step = e.index;
            else {
                s->steps += e.kind == VV_PRESS;
                s->submits += e.kind == VV_SUBMIT;
                s->shuts += e.kind == VV_DISMISS;
                s->visible = s->open = false;
            }
            return true;
        case ASK:
            if (e.kind == VV_PRESS) {
                s->asked++;
                more = !more;
                return vivid_dialog(e.ui, (VividDialog){.title = "Hosted", .body = hosted, .context = &more,
                    .action = HOSTED}) != 0;
            }
            s->submits += e.kind == VV_SUBMIT;
            s->shuts += e.kind == VV_DISMISS;
            s->open = false;
            return true;
        case HOSTED: s->submits += e.kind == VV_SUBMIT; s->shuts += e.kind == VV_DISMISS; return true;
        default: return false;
    }
}

static double now;
static void frame(Vivid *ui) { vivid_frame(ui, 640, 520, 1, now += 0.016); }
static void rest(Vivid *ui, double seconds) { for (double end = now + seconds; now < end;) frame(ui); }
static bool idle(Vivid *ui) {
    rest(ui, 0.6);
    return !vivid_changed(ui) && !isfinite(vivid_deadline(ui));
}

static void move(Vivid *ui, float x, float y) { vivid_pointer(ui, x, y, -1); frame(ui); }
static void click(Vivid *ui, float x, float y) {
    vivid_pointer(ui, x, y, 1);
    frame(ui);
    vivid_pointer(ui, x, y, 0);
    frame(ui);
}

static VividPoint middle(const Vivid *ui, VividKey key) {
    VividRect r = {-100, -100, 0, 0};
    vivid_rect(ui, key, &r);
    return (VividPoint){r.x + r.w / 2, r.y + r.h / 2};
}

static void click_key(Vivid *ui, const char *key) {
    const VividPoint p = middle(ui, vivid_key(key));
    click(ui, p.x, p.y);
}

static void hover_key(Vivid *ui, const char *key) {
    const VividPoint p = middle(ui, vivid_key(key));
    move(ui, p.x, p.y);
}

static void key(Vivid *ui, VividKeyboardKey k) { vivid_keyboard(ui, k, 0); frame(ui); }
static unsigned layers(const Vivid *ui) { return vivid_stats(ui).layers; }
static unsigned darker(const Vivid *ui, float *sum) {
    unsigned count = 0;
    *sum = 0;
    for (unsigned i = 0; i < ui->instance_count; ++i) {
        const VvInstance *in = &ui->instances[i];
        const uint8_t *c = (const uint8_t *)&in->fill;
        if (in->rect.x > 0 || in->rect.y > 0 || in->rect.w < 640 || in->rect.h < 520 ||
                c[0] || c[1] || c[2] || !c[3]) continue;
        *sum += (float)c[3] / 255;
        count++;
    }
    return count;
}

static VividKey part(const char *key, const char *name) { return vivid_subkey(vivid_key(key), name); }
static void enter(Vivid *ui, State *s, State next) {
    *s = next;
    vivid_blur(ui);
    move(ui, 639, 519);
    frame(ui);
    frame(ui);
}

#include "overlay/menu.h"
#include "overlay/panel.h"
#include "overlay/dialog.h"
#include "overlay/palette.h"

int main(void) {
    State s = {0};
    const VividApp app = {.view = view, .update = update};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    strokes(ui);
    context(ui, &s);
    contextcalls(ui, &s);
    menubar(ui, &s);
    queued(ui, &s);
    popover(ui, &s);
    hovercard(ui, &s);
    tooltip(ui, &s);
    confirm(ui, &s);
    nested(ui, &s);
    drawers(ui, &s);
    leaving(ui, &s);
    shades(ui, &s);
    host(ui, &s);
    loading(ui, &s);
    matches();
    palette(ui, &s);
    tour(ui, &s);
    reduced(ui, &s);
    CHECK(!vivid_stats(ui).overflow);
    vivid_destroy(ui);
    return REPORT("Overlay");
}
