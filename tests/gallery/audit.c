#define main gallery
#include "../../examples/gallery/src/main.c"
#undef main
#include "../check.h"

enum { ROOM = 512, KINDS = 64 };
typedef struct { char rule[48]; unsigned count; } Kind;
static Kind kinds[KINDS];
static unsigned severe;
static double now;

static void settle(Vivid *ui, float width, float height) {
    for (unsigned i = 0; i < 30; ++i) vivid_frame(ui, width, height, 1, now += 0.1);
}

static void tally(const char *page, const char *theme, const VividDevFinding *f, bool list) {
    severe += f->severity == VV_DEV_SEVERE;
    for (unsigned i = 0; i < KINDS; ++i) {
        if (*kinds[i].rule && strcmp(kinds[i].rule, f->rule)) continue;
        snprintf(kinds[i].rule, sizeof(kinds[i].rule), "%s", f->rule);
        kinds[i].count++;
        break;
    }
    if (list)
        printf("%s, %s: %d %s: %s (%s \"%s\" at %.0f %.0f)\n", page, theme, f->severity, f->rule, f->message,
            f->element, f->text, (double)f->rect.x, (double)f->rect.y);
}

static void audit(Vivid *ui, Gallery *g, bool list) {
    static VividDevFinding found[ROOM];
    for (unsigned dark = 0; dark < 2; ++dark) {
        vivid_theme_scheme(ui, dark ? VV_SCHEME_DARK : VV_SCHEME_LIGHT);
        for (g->page = 0; g->page < PAGES; ++g->page) {
            settle(ui, 1100, 6000);
            CHECK(!vivid_stats(ui).overflow);
            const size_t count = vivid_dev_audit(ui, found, ROOM);
            for (size_t i = 0; i < count && i < ROOM; ++i)
                tally(pages[g->page]->name, dark ? "dark" : "light", &found[i], list);
        }
    }
    for (unsigned i = 0; i < KINDS && *kinds[i].rule; ++i) printf("%4u  %s\n", kinds[i].count, kinds[i].rule);
    CHECK(!severe);
}

static unsigned seed = 7;
static unsigned chance(unsigned n) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % n; }

static void noise(Vivid *ui, Gallery *g, unsigned rounds) {
    for (g->page = 0; g->page < PAGES; ++g->page) {
        const int64_t page = g->page;
        for (unsigned i = 0; i < rounds; ++i) {
            const float width = 320 + (float)chance(900), height = 240 + (float)chance(700);
            const VividPoint p = {(float)chance((unsigned)width), (float)chance((unsigned)height)};
            switch (chance(8)) {
                case 0: vivid_keyboard(ui, (VividKeyboardKey)chance(128), chance(4) ? 0 : chance(16)); break;
                case 1: vivid_text(ui, chance(2) ? "a" : "\xf0\x9f\x98\x80 \xd7\xa9"); break;
                case 2: vivid_wheel(ui, p.x, p.y, (float)chance(400) - 200); break;
                case 3:
                    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = p.x, .y = p.y,
                        .button = chance(5) ? VV_PRIMARY : VV_SECONDARY});
                break;
                case 4:
                    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = p.x, .y = p.y,
                        .button = VV_PRIMARY});
                break;
                case 5: vivid_leave(ui); break;
                default: vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_MOVE, .x = p.x, .y = p.y}); break;
            }
            vivid_poll(ui, now += 0.03);
            if (g->page != page) g->page = page;
            vivid_frame(ui, width, height, 1, now);
        }
        CHECK(!vivid_stats(ui).overflow);
    }
}

int main(int argc, char **argv) {
    Gallery g = {0};
    const VividApp app = {.title = "Gallery", .view = view, .update = update};
    Vivid *ui = vivid_create(&app, &g);
    audit(ui, &g, argc > 1 && *argv[1]);
    noise(ui, &g, argc > 2 ? (unsigned)atoi(argv[2]) : 300);
    vivid_destroy(ui);
    return REPORT("Gallery");
}
