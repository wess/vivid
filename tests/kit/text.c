#include "../check.h"

#include "../../src/kit/kit.h"
#include <vivid/kit.h>

typedef struct { unsigned presses, action; char text[64]; bool stopped; } State;
enum { READ = 1, OFF };

static bool stop(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui;
    if (e->kind == VV_PRESS) *(bool *)context = true;
    return e->kind == VV_PRESS;
}

static bool stopped;

static void view(Vivid *ui, const void *data) {
    (void)data;
    static const char *const code =
        "int main(void) {\n    return a_function_with_a_rather_long_name(1, 2, 3, 4, 5, 6, 7);\n}";
    Column(.padding = 20, .gap = 10, .width = 300) {
        Title("Heading", .order = 9, .key = "title");
        Label("Some words that are long enough to need more than one line here", .key = "label");
        Label(NULL, .key = "empty");
        Anchor("Read more", .url = "https://example.com", .action = READ);
        Anchor("Stopped", .url = "https://example.com", .action = READ, .on = stop, .context = &stopped);
        Anchor("Off", .action = OFF, .disabled = true);
        Anchor(NULL, .key = "blank");
        Badge("New", .key = "badge");
        Badge("7", .key = "count");
        Badge("A label that is far too long for its width", .key = "cut", .max_width = 90);
        Badge(NULL, .key = "nobadge");
        Blockquote("Quoted", .cite = "Someone", .key = "quote",
            .icon = "quote") Label("Inside", .key = "inside");
        Blockquote(NULL, .key = "noquote");
        Kbd("Ctrl + Shift + K", .key = "keys");
        Kbd("Ctrl + +", .key = "plus");
        Kbd("+", .key = "single");
        Kbd("  ", .key = "nokeys");
        Kbd("a+b+c+d+e+f+g+h+i+j+k", .key = "manykeys");
        Kbd("A name that is much longer than any key on any keyboard", .key = "longkey");
        Mark("found", .key = "mark");
        Mark(NULL, .key = "nomark");
        Code("x = 1", .key = "inline");
        Code(code, .block = true, .copy = true, .key = "block");
        Code(code, .block = true, .wrap = true, .key = "wrapped");
        Code(NULL, .block = true, .key = "nocode");
        for (unsigned i = 0; i < VV_TONE_TEXT; ++i)
            Label("Tone", .color = VV_TONE(i), .id = vivid_indexkey(9, i));
        Label("Fixed", .key = "fixed", .color = VV_COLOR(0xffff00));
        Mark("tinted", .key = "tinted", .color = VV_COLOR(0x808080));
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    if (e.kind != VV_PRESS) return false;
    s->presses++;
    s->action = e.action;
    snprintf(s->text, sizeof(s->text), "%s", e.text ? e.text : "");
    return true;
}

static double now;
static void frame(Vivid *ui) { vivid_frame(ui, 340, 1400, 1, now += 0.016); }
static void key(Vivid *ui, VividKeyboardKey k) { vivid_keyboard(ui, k, 0); frame(ui); }

static void links(Vivid *ui, State *s) {
    CHECK(vivid_activate(ui, "Read more") && s->presses == 1 && s->action == READ &&
        !strcmp(s->text, "https://example.com"));
    CHECK(vivid_activate(ui, "Stopped") && stopped && s->presses == 1);
    CHECK(!vivid_activate(ui, "Off") && s->presses == 1);
    CHECK(vivid_focus(ui, "Read more"));
    key(ui, VV_ENTER);
    CHECK(s->presses == 2);
    key(ui, VV_TAB);
    CHECK(vivid_key_focused(ui, vivid_key("Stopped")));
}

static void sizes(Vivid *ui) {
    NEAR(rect_of(ui, "badge").h, 20);
    CHECK(rect_of(ui, "cut").w > 60 && rect_of(ui, "cut").w < 90.5f);
    CHECK(rect_of(ui, "count").w >= 20 && rect_of(ui, "nobadge").w >= 20);
    CHECK(rect_of(ui, "label").h > 40 && rect_of(ui, "label").w <= 260);
    CHECK(rect_of(ui, "inside").y > rect_of(ui, "quote").y && rect_of(ui, "noquote").h >= 40);
    CHECK(rect_of(ui, "plus").w > rect_of(ui, "single").w * 1.8f && rect_of(ui, "single").w > 0);
    CHECK(rect_of(ui, "keys").w > rect_of(ui, "plus").w && rect_of(ui, "nokeys").w < 1);
    CHECK(rect_of(ui, "mark").w > 8 && rect_of(ui, "inline").h < 30);
    NEAR(rect_of(ui, "block").w, 260);
    CHECK(rect_of(ui, "wrapped").h > rect_of(ui, "block").h && rect_of(ui, "wrapped").w <= 260.5f);
}

static void code(Vivid *ui) {
    const VividKey view = vivid_subkey(vivid_key("block"), "view");
    const VividRect r = rect_of(ui, "block");
    CHECK(vivid_scroll_limit(ui, view).x > 50 && vivid_scroll_limit(ui, view).y < 1);
    vivid_scroll(ui, r.x + 20, r.y + 20, 0, 60, VV_SHIFT);
    vivid_scroll(ui, r.x + 20, r.y + 20, 40, 0, 0);
    frame(ui);
    CHECK(vivid_scroll_offset(ui, view).x > 30);
    VividRect copy;
    CHECK(vivid_rect(ui, vivid_subkey(vivid_key("block"), "copy"), &copy) &&
        copy.x + copy.w <= r.x + r.w && copy.y >= r.y);
    for (int down = 1; down >= 0; --down) { vivid_pointer(ui, copy.x + 5, copy.y + 5, down); frame(ui); }
    CHECK(vivid_clipboard(ui) && !strncmp(vivid_clipboard(ui), "int main", 8));
}

static VividColor ink(Vivid *ui, VividKey key) { return ui->nodes[vv_lookup(ui, key)].desc.ink; }

static void readable(Vivid *ui) {
    const VividTheme *t = vivid_theme(ui);
    for (unsigned i = 0; i < VV_TONE_TEXT; ++i)
        CHECK(vivid_contrast(ink(ui, vivid_indexkey(9, i)), t->body) >= 4.5f &&
            vivid_contrast(ink(ui, vivid_indexkey(9, i)), t->surface) >= 4.5f);
    CHECK(ink(ui, vivid_key("fixed")).r == 1 && ink(ui, vivid_key("fixed")).b == 0);
    static const char *const marks[] = {"mark", "tinted"};
    for (unsigned i = 0; i < 2; ++i) {
        const VividColor fill = ui->nodes[vv_lookup(ui, vivid_key(marks[i]))].desc.fill;
        CHECK(vivid_contrast(ink(ui, vivid_key(marks[i])),
            vivid_mix(t->body, vivid_alpha(fill, 1), fill.a)) >= 4.5f);
    }
    const VvNode *quote = &ui->nodes[vv_lookup(ui, vivid_key("quote"))];
    const VividColor cite = ui->nodes[quote->last].desc.ink, tint = quote->desc.fill;
    CHECK(vivid_contrast(cite, vivid_mix(t->body, vivid_alpha(tint, 1), tint.a)) >= 4.5f);
}

int main(void) {
    State s = {0};
    const VividApp app = {.view = view, .update = update};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    CHECK(!vivid_changed(ui) && !isfinite(vivid_deadline(ui)));
    links(ui, &s);
    sizes(ui);
    code(ui);
    CHECK(rect_of(ui, "Read more").h >= 24);
    static const VividScheme schemes[] = {VV_SCHEME_LIGHT, VV_SCHEME_DARK};
    for (unsigned i = 0; i < 2; ++i) {
        vivid_theme_scheme(ui, schemes[i]);
        frame(ui);
        frame(ui);
        CHECK(vivid_theme(ui)->dark == (i == 1));
        readable(ui);
    }
    CHECK(!vivid_stats(ui).overflow);
    vivid_destroy(ui);
    return REPORT("Text");
}
