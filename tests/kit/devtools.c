#include "../check.h"
#include "../pace.h"

#include "../../src/kit/devtools/devtools.h"
#include "../../src/task/thread.h"
#include <vivid/kit.h>

#if defined(NDEBUG)
static const bool named = false;
#else
static const bool named = true;
#endif

typedef struct {
    bool shown, extra, empty, moving, noted;
    VividDevTab tab;
    unsigned presses, closed, changes, opened;
    VividDevChange last;
    char file[256];
    char name[32], secret[32];
    size_t many;
} State;
enum { PRESS = 1, TOOLS, NAME };

static void rows(Vivid *ui, VividId parent, const State *s) {
    for (size_t i = 0; i < s->many; ++i) Text("Row", .ink = VV_COLOR(0x111111));
}

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    if (s->moving) vivid_animate(ui);
    if (s->noted) VV_DEV_NOTE(ui, VV_DEV_LOG, "From the view");
    Row(.width = VV_FILL, .height = VV_FILL, .align = VV_STRETCH, .key = "root", .fill = VV_COLOR(0xffffff)) {
        Column(.key = "page", .width = VV_FLEX(1), .padding = 20, .gap = 10, .align = VV_START) {
            if (!s->empty) {
                PushButton("Save", .action = PRESS, .key = "save");
                TextInput("Name", .value = s->name, .action = NAME, .key = "name");
                PasswordInput("Password", .value = s->secret, .action = NAME, .key = "password");
                Text("Quiet words", .key = "words", .ink = VV_COLOR(0x111111));
                if (s->extra) Text("One more", .key = "extra", .ink = VV_COLOR(0x111111));
                rows(ui, parent, s);
            }
        }
        if (s->shown) DevTools(.key = "tools", .width = 620, .action = TOOLS, .tab = s->tab);
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    if (e.action == PRESS && e.kind == VV_PRESS) { s->presses++; return true; }
    if (e.action != TOOLS) return false;
    if (e.kind == VV_DISMISS) { s->closed++; s->shown = false; return true; }
    if (e.kind != VV_CHANGE || !e.data) return false;
    s->last = *(const VividDevChange *)e.data;
    if (s->last.source.file) snprintf(s->file, sizeof(s->file), "%s", s->last.source.file);
    s->last.source.file = NULL;
    s->changes++;
    return true;
}

static double now = 1;
static void frame(Vivid *ui) { vivid_frame(ui, 1200, 700, 1, now += 0.016); }
static unsigned rest(Vivid *ui) {
    unsigned count = 0;
    while (count < 20 && (vivid_poll(ui, now), vivid_changed(ui))) { frame(ui); count++; }
    return count;
}

static void click(Vivid *ui, float x, float y) {
    vivid_pointer(ui, x, y, 1);
    frame(ui);
    vivid_pointer(ui, x, y, 0);
    rest(ui);
}

static VividKey tools(void) { return vivid_key("tools"); }
static const VvPanel *panel(Vivid *ui) { return vv_dev(ui)->panels; }
static VividRect part(Vivid *ui, const char *name, uint64_t i) {
    VividRect r = {-1, -1, 0, 0};
    vivid_rect(ui, vv_dev_key(panel(ui), name, i), &r);
    return r;
}

static void press_part(Vivid *ui, const char *name) {
    const VividRect r = part(ui, name, 0);
    CHECK(r.w > 0);
    click(ui, r.x + r.w / 2, r.y + r.h / 2);
}

static void key(Vivid *ui, VividKeyboardKey k) { vivid_keyboard(ui, k, 0); rest(ui); }

static bool says(const Vivid *ui, const char *word, bool own) {
    bool *mine = calloc(ui->count + 1, sizeof(*mine)), found = false;
    for (VividId id = 1; mine && id <= ui->count; ++id) {
        const VvNode *n = &ui->nodes[id];
        mine[id] = mine[n->parent] || n->key == tools();
        if (own && !mine[id]) continue;
        const char *const texts[] = {n->desc.text, n->desc.label, n->desc.tooltip};
        for (unsigned i = 0; i < 3; ++i) found |= texts[i] && strstr(texts[i], word);
    }
    free(mine);
    return found;
}

static const VvElement *element(Vivid *ui, const char *name) {
    const VvTree *t = &panel(ui)->tree;
    for (unsigned i = 0; i < t->count; ++i) if (t->items[i].key == vivid_key(name)) return &t->items[i];
    return NULL;
}

#include "devtools/store.h"
#include "devtools/tree.h"
#include "devtools/audit.h"
#include "devtools/panel.h"
#include "devtools/tabs.h"
#include "devtools/window.h"
#include "devtools/options.h"

int main(void) {
    store();
    domains();
    threads();
    formats();
    reader();
    secrets();
    details();
    audit();
    contrast();
    worst();
    crowds();
    readable();
    inspector();
    picking();
    recording();
    idle();
    tabs_show();
    lists();
    newest();
    network();
    sources();
    windows();
    options();
    attributes();
    readback();
    return REPORT("devtools");
}
