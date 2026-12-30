#include "check.h"

static bool same(const VividEditor *e, const char *text) { return !strcmp(vivid_editor_text(e), text); }

static void history(void) {
    VividEditor *e = vivid_editor((VividEditorOptions){.multiline = true});
    CHECK(vivid_editor_insert(e, "one"));
    CHECK(vivid_editor_insert(e, " two"));
    CHECK(vivid_editor_insert(e, " three"));
    CHECK(same(e, "one two three"));
    CHECK(vivid_editor_undo(e) && same(e, "one two"));
    CHECK(vivid_editor_undo(e) && same(e, "one"));
    CHECK(vivid_editor_redo(e) && same(e, "one two"));
    CHECK(vivid_editor_insert(e, "!") && !vivid_editor_can_redo(e));
    vivid_editor_select(e, 0, 3);
    CHECK(vivid_editor_insert(e, "1") && same(e, "1 two!"));
    CHECK(vivid_editor_undo(e) && same(e, "one two!"));
    const VividRange r = vivid_editor_selection(e);
    CHECK(r.anchor == 0 && r.head == 3);
    while (vivid_editor_undo(e)) {}
    CHECK(same(e, "") && !vivid_editor_can_undo(e));
    while (vivid_editor_redo(e)) {}
    CHECK(same(e, "1 two!") || same(e, "one two!"));
    CHECK(vivid_editor_set(e, "a\r\nb\rc") && same(e, "a\nb\nc"));
    CHECK(vivid_editor_lines(e) == 3 && !vivid_editor_can_undo(e));
    vivid_editor_free(e);
}

static void movement(void) {
    VividEditor *e = vivid_editor((VividEditorOptions){.multiline = true});
    vivid_editor_set(e,
        "a\xf0\x9f\x91\xa8\xe2\x80\x8d\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x91\xa7\xf0\x9f\x87\xba\xf0\x9f\x87\xb8"
        "e\xcc\x81z");
    size_t at = 0, steps = 0;
    while (at < vivid_editor_length(e)) { at = vivid_editor_step(e, at, VV_GRAPHEME, false); steps++; }
    CHECK(steps == 5);
    steps = 0;
    while (at) { at = vivid_editor_step(e, at, VV_GRAPHEME, true); steps++; }
    CHECK(steps == 5);
    vivid_editor_set(e, "hello, big world\nnext");
    CHECK(vivid_editor_step(e, 0, VV_WORD, false) == 5);
    CHECK(vivid_editor_step(e, 5, VV_WORD, false) == 10);
    CHECK(vivid_editor_step(e, 16, VV_WORD, true) == 11);
    CHECK(vivid_editor_step(e, 3, VV_LINE, false) == 16);
    CHECK(vivid_editor_step(e, 17, VV_GRAPHEME, true) == 16);
    const VividRange word = vivid_editor_around(e, 8, VV_WORD), line = vivid_editor_around(e, 8, VV_LINE);
    CHECK(word.anchor == 7 && word.head == 10 && line.anchor == 0 && line.head == 17);
    CHECK(vivid_editor_find(e, "WORLD", 0, false, false) == 11);
    CHECK(vivid_editor_find(e, "WORLD", 0, false, true) == SIZE_MAX);
    CHECK(vivid_editor_find(e, "e", 18, true, true) == 1);
    vivid_editor_select(e, 16, 16);
    CHECK(vivid_editor_delete(e, VV_WORD, true) && !strncmp(vivid_editor_text(e), "hello, big \n", 12));
    vivid_editor_free(e);
}

static void limits(void) {
    VividEditor *e = vivid_editor((VividEditorOptions){.limit = 5});
    CHECK(vivid_editor_insert(e, "ab\ncdef") && same(e, "ab cd"));
    CHECK(!vivid_editor_insert(e, "x"));
    CHECK(vivid_editor_set(e, "") && vivid_editor_insert(e, "key\r\n") && same(e, "key"));
    CHECK(vivid_editor_set(e, "") && vivid_editor_insert(e, "ab\xe2\x82\xac\xe2\x82\xac") &&
        same(e, "ab\xe2\x82\xac"));
    vivid_editor_free(e);
    e = vivid_editor((VividEditorOptions){.secret = true});
    CHECK(vivid_editor_insert(e, "\nab\tc\x01\nd\n\n") && same(e, "ab\tc\x01" "d"));
    vivid_editor_free(e);
    e = vivid_editor((VividEditorOptions){.readonly = true});
    CHECK(!vivid_editor_insert(e, "x") && vivid_editor_set(e, "fixed") &&
        !vivid_editor_delete(e, VV_WORD, true));
    vivid_editor_free(e);
    e = vivid_editor((VividEditorOptions){0});
    CHECK(vivid_editor_set(e, "bad \xff\xc0 bytes"));
    for (const char *p = vivid_editor_text(e); *p; ++p) CHECK((unsigned char)*p != 0xff);
    vivid_editor_free(e);
}

static void composing(void) {
    VividEditor *e = vivid_editor((VividEditorOptions){0});
    vivid_editor_set(e, "ab");
    vivid_editor_select(e, 1, 1);
    CHECK(vivid_editor_mark(e, "ni", 2, 2) && same(e, "anib"));
    CHECK(vivid_editor_mark(e, "nih", 3, 3) && same(e, "anihb"));
    CHECK(vivid_editor_marked(e).anchor == 1 && vivid_editor_marked(e).head == 4);
    CHECK(vivid_editor_insert(e, "\xe4\xbd\xa0") && same(e, "a\xe4\xbd\xa0" "b"));
    CHECK(vivid_editor_undo(e) && same(e, "ab"));
    CHECK(vivid_editor_mark(e, "x", 1, 1) && vivid_editor_mark(e, "", 0, 0) && same(e, "ab"));
    vivid_editor_free(e);
}

static void random_edits(void) {
    VividEditor *e = vivid_editor((VividEditorOptions){.multiline = true});
    char model[4096] = "";
    unsigned seed = 7;
    for (unsigned i = 0; i < 4000; ++i) {
        seed = seed * 1103515245 + 12345;
        const size_t n = strlen(model), a = n ? (seed >> 8) % (n + 1) : 0;
        size_t b = a + (seed >> 20) % 9;
        if (b > n) b = n;
        static const char *const words[] = {"", "x", "\n", "two\nlines", "word ", "\n\n"};
        const char *word = n > 3000 ? "" : words[(seed >> 16) % 6];
        if (vivid_editor_replace(e, a, b, word)) {
            memmove(model + a + strlen(word), model + b, n - b + 1);
            memcpy(model + a, word, strlen(word));
        }
        if (i % 7 == 0 && vivid_editor_undo(e)) CHECK(vivid_editor_redo(e));
        if (strcmp(model, vivid_editor_text(e))) { CHECK(!"model"); break; }
        size_t lines = 1;
        for (const char *p = model; *p; ++p) lines += *p == '\n';
        if (lines != vivid_editor_lines(e)) { CHECK(!"lines"); break; }
        for (size_t l = 1; l < lines; ++l)
            if (model[vivid_editor_line_start(e, l) - 1] != '\n') { CHECK(!"line start"); break; }
    }
    while (vivid_editor_undo(e)) {}
    CHECK(vivid_editor_length(e) == 0);
    vivid_editor_free(e);
}

typedef struct { VividEditor *one, *many, *secret; unsigned changes, submits; } State;
static void view(Vivid *ui, const void *data) {
    const State *s = data;
    VV_NODE(ui, VV_ROOT, .key = "one", .role = VV_TEXTBOX, .editor = s->one, .action = 1, .width = 100,
        .height = 30, .ink = VV_COLOR(0xffffff));
    const VividId scroll = VV_NODE(ui, VV_ROOT, .key = "scroll", .role = VV_SCROLL, .keep_scroll = true,
        .width = 200, .height = 100);
    VV_NODE(ui, scroll, .key = "many", .role = VV_TEXTBOX, .editor = s->many, .action = 2, .wrap = true,
        .width = VV_FILL, .ink = VV_COLOR(0xffffff));
    VV_NODE(ui, VV_ROOT, .key = "secret", .role = VV_TEXTBOX, .editor = s->secret, .action = 3, .width = 100,
        .height = 30, .ink = VV_COLOR(0xffffff));
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    s->changes += e.kind == VV_CHANGE;
    s->submits += e.kind == VV_SUBMIT;
    return e.kind == VV_CHANGE;
}

static void interface(void) {
    State s = {vivid_editor((VividEditorOptions){0}), vivid_editor((VividEditorOptions){.multiline = true}),
               vivid_editor((VividEditorOptions){.secret = true}), 0, 0};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    double time = 0;
#define FRAME() vivid_frame(ui, 400, 300, 1, time += 0.1)
    FRAME();
    CHECK(vivid_focus(ui, "one") && vivid_text(ui, "hello world"));
    FRAME();
    CHECK(s.changes == 1 && same(s.one, "hello world"));
    CHECK(vivid_keyboard(ui, 'a', VV_COMMAND) && vivid_keyboard(ui, 'c', VV_COMMAND));
    CHECK(!strcmp(vivid_clipboard(ui), "hello world"));
    vivid_keyboard(ui, VV_ENTER, 0);
    CHECK(s.submits == 1);
    CHECK(vivid_keyboard(ui, 'x', VV_COMMAND) && same(s.one, "") && vivid_keyboard(ui, 'z', VV_COMMAND));
    CHECK(same(s.one, "hello world"));
    FRAME();
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = 8, .y = 15,
        .button = VV_PRIMARY, .clicks = 2});
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = 8, .y = 15,
        .button = VV_PRIMARY, .clicks = 2});
    CHECK(vivid_editor_selection(s.one).anchor == 0 && vivid_editor_selection(s.one).head == 5);
    CHECK(vivid_focus(ui, "secret") && vivid_text(ui, "hunter2"));
    FRAME();
    CHECK(vivid_clipboard_set_secret(ui, "key") && !strcmp(vivid_clipboard(ui), "key"));
    vivid_clipboard_set(ui, "before");
    vivid_keyboard(ui, 'a', VV_COMMAND);
    vivid_keyboard(ui, 'c', VV_COMMAND);
    CHECK(!strcmp(vivid_clipboard(ui), "before"));
    char *tree = NULL;
    FILE *file = tmpfile();
    CHECK(file && vivid_tree(ui, file));
    const long size = ftell(file);
    rewind(file);
    tree = calloc((size_t)size + 1, 1);
    CHECK(fread(tree, 1, (size_t)size, file) == (size_t)size && !strstr(tree, "hunter2") &&
        strstr(tree, "hello world"));
    free(tree);
    fclose(file);
    CHECK(vivid_focus(ui, "many"));
    for (unsigned i = 0; i < 60; ++i) { vivid_text(ui, "line of text"); vivid_keyboard(ui, VV_ENTER, 0); }
    FRAME();
    FRAME();
    const VividPoint end = vivid_scroll_offset(ui, vivid_key("scroll")),
        limit = vivid_scroll_limit(ui, vivid_key("scroll"));
    CHECK(limit.y > 500);
    NEAR(end.y, limit.y);
    CHECK(vivid_editor_lines(s.many) == 61);
    vivid_keyboard(ui, VV_UP, 0);
    vivid_keyboard(ui, VV_UP, VV_SHIFT);
    CHECK(vivid_editor_line_at(s.many, vivid_editor_selection(s.many).head) == 58);
    for (unsigned i = 0; i < 70; ++i) { vivid_keyboard(ui, VV_UP, 0); FRAME(); }
    NEAR(vivid_scroll_offset(ui, vivid_key("scroll")).y, 0);
    CHECK(vivid_compose(ui, "ka", 2, 2));
    FRAME();
    CHECK(vivid_text(ui, "\xe3\x81\x8b"));
    CHECK(!strncmp(vivid_editor_text(s.many), "\xe3\x81\x8b", 3));
    CHECK(vivid_compose(ui, "ni", 2, 2));
    FRAME();
    vivid_blur(ui);
    FRAME();
    CHECK(!strncmp(vivid_editor_text(s.many), "\xe3\x81\x8bni", 5) && !vivid_editor_marked(s.many).head);
    vivid_destroy(ui);
    vivid_editor_free(s.one);
    vivid_editor_free(s.many);
    vivid_editor_free(s.secret);
}

static void unfinished(void) {
    VividEditor *e = vivid_editor((VividEditorOptions){.limit = 9});
    vivid_editor_set(e, "ab");
    vivid_editor_select(e, 1, 1);
    CHECK(vivid_editor_mark(e, "kana", 4, 4) && same(e, "akanab"));
    vivid_editor_move(e, VV_GRAPHEME, true, false);
    CHECK(same(e, "akanab") && vivid_editor_marked(e).head == 0 && vivid_editor_selection(e).head == 4);
    CHECK(vivid_editor_undo(e) && same(e, "ab") && vivid_editor_redo(e) && same(e, "akanab"));
    CHECK(vivid_editor_mark(e, "xx", 2, 2) && vivid_editor_undo(e) && same(e, "akanab"));
    vivid_editor_select(e, 6, 6);
    CHECK(!vivid_editor_mark(e, "too long", 8, 8) && same(e, "akanab"));
    CHECK(vivid_editor_mark(e, "xyz", 3, 3) && vivid_editor_replace(e, 0, 1, "A") && same(e, "Akanabxyz"));
    CHECK(vivid_editor_selection(e).head <= vivid_editor_length(e));
    vivid_editor_free(e);
}

static void splicing(void) {
    VividEditor *e = vivid_editor((VividEditorOptions){.multiline = true, .limit = 12});
    vivid_editor_set(e, "a word");
    vivid_editor_select(e, 2, 6);
    CHECK(vivid_editor_splice(e, 2, 6, "**word**", (VividRange){4, 8}) && same(e, "a **word**"));
    CHECK(vivid_editor_selection(e).anchor == 4 && vivid_editor_selection(e).head == 8);
    CHECK(vivid_editor_undo(e) && same(e, "a word") && vivid_editor_selection(e).anchor == 2 &&
        vivid_editor_selection(e).head == 6);
    CHECK(vivid_editor_redo(e) && vivid_editor_selection(e).anchor == 4 &&
        vivid_editor_selection(e).head == 8);
    CHECK(!vivid_editor_splice(e, 8, 900, "", (VividRange){0, 0}) &&
        vivid_editor_splice(e, 8, 10, "", (VividRange){900, 3}) && same(e, "a **word"));
    CHECK(vivid_editor_selection(e).anchor == 8 && vivid_editor_selection(e).head == 3);
    vivid_editor_free(e);
}

typedef struct { VividEditor *text; float height; } Places;
static void places_view(Vivid *ui, const void *state) {
    const Places *s = state;
    vivid_node(ui, VV_ROOT, (VividNode){.id = vivid_key("text"), .margin = {20, 0, 0, 10}, .wrap = true,
        .width = 100, .height = s->height, .editor = s->text, .focusable = true});
}

static void places(void) {
    Places s = {.text = vivid_editor((VividEditorOptions){.multiline = true}), .height = 200};
    Vivid *ui = vivid_create(&(VividApp){.title = "Places", .width = 300, .height = 300, .view = places_view},
        &s);
    vivid_editor_set(s.text, "one two three four five six\nend");
    CHECK(ui && vivid_frame(ui, 300, 300, 1, 0));
    const VividKey key = vivid_key("text");
    VividRect first, last, r;
    CHECK(vivid_editor_rect(ui, key, 0, &first) && vivid_editor_rect(ui, key, 31, &last));
    NEAR(first.x, 10);
    NEAR(first.y, 20);
    CHECK(last.y > first.y + first.h * 1.5f && last.x > first.x);
    for (size_t at = 0; at <= 31; ++at) {
        CHECK(vivid_editor_rect(ui, key, at, &r));
        const size_t back = vivid_editor_at(ui, key, (VividPoint){r.x + 0.5f, r.y + r.h / 2});
        CHECK(back == at || (back + 1 == at && vivid_editor_text(s.text)[back] == ' ') ||
            (back == at + 1 && vivid_editor_text(s.text)[at] == ' '));
    }
    CHECK(vivid_editor_rect(ui, key, 9000, &r) && r.x == last.x && r.y == last.y);
    CHECK(!vivid_editor_rect(ui, key, 0, NULL) && !vivid_editor_rect(ui, vivid_key("other"), 0, &r));
    CHECK(vivid_editor_at(ui, vivid_key("other"), (VividPoint){0, 0}) == SIZE_MAX);
    CHECK(vivid_editor_at(ui, key, (VividPoint){-1000, -1000}) == 0 &&
        vivid_editor_at(ui, key, (VividPoint){1000, 1000}) == 31);
    vivid_destroy(ui);
    vivid_editor_free(s.text);
}

static void swap_view(Vivid *ui, const void *state) {
    const VividId row = VV_NODE(ui, VV_ROOT, .flow = VV_ROW);
    VV_NODE(ui, row, .key = "file", .role = VV_TEXTBOX, .editor = *(VividEditor *const *)state,
        .ink = VV_COLOR(0xffffff));
}

static float swap_width(Vivid *ui) {
    VividRect r = {0};
    CHECK(vivid_frame(ui, 900, 100, 1, 0) && vivid_rect(ui, vivid_key("file"), &r));
    return r.w;
}

static void swapping(void) {
    VividEditor *wide = vivid_editor((VividEditorOptions){.multiline = true}),
        *thin = vivid_editor((VividEditorOptions){.multiline = true});
    vivid_editor_set(wide, "A line that is a good deal longer than the other");
    vivid_editor_set(thin, "Short");
    VividEditor *shown = wide;
    Vivid *ui = vivid_create(&(VividApp){.view = swap_view}, &shown);
    const float before = swap_width(ui);
    shown = thin;
    const float after = swap_width(ui);
    CHECK(after < before / 3);
    shown = wide;
    CHECK(swap_width(ui) == before);
    vivid_destroy(ui);
    vivid_editor_free(wide);
    vivid_editor_free(thin);
}

int main(void) {
    swapping();
    history();
    splicing();
    unfinished();
    places();
    movement();
    limits();
    composing();
    random_edits();
    interface();
    return REPORT("editor");
}
