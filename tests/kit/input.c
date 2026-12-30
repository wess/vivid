#include "../check.h"

#include <vivid/form.h>
#include <vivid/kit.h>
#include "../../src/internal.h"
#include "../../src/kit/input/input.h"

typedef struct State State;
struct State {
    void (*page)(Vivid *ui, VividId parent, const State *s);
    unsigned counts[VV_EVENT_KINDS], leaves;
    char text[256];
    int64_t index;
    float value;
    double number;
    VividColor color;
    int64_t chosen[16];
    size_t chosen_count;
    const char *tags[16];
    size_t tag_count;
    bool controlled, off, flag;
    VividForm *form;
};
static State state;
static double now;

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    Column(.padding = 20, .gap = 10, .width = 320, .align = VV_STRETCH) {
        s->page(ui, parent, s);
        PushButton("Other", .key = "other");
    }
}

static unsigned last_action;
static bool update(void *data, VividEvent e) {
    State *s = data;
    if (s->form) return vivid_form_event(s->form, e);
    if (!e.action) return false;
    s->counts[e.kind]++;
    last_action = e.action;
    if (e.kind == VV_FOCUS) { s->leaves += e.value <= 0; return true; }
    snprintf(s->text, sizeof(s->text), "%s", e.text ? e.text : "(none)");
    s->index = e.index;
    s->value = e.value;
    return true;
}

static void frame(Vivid *ui) { vivid_frame(ui, 400, 900, 1, now += 0.016); }
static void key(Vivid *ui, VividKeyboardKey k, unsigned held) { vivid_keyboard(ui, k, held); frame(ui); }
static void type(Vivid *ui, const char *text) { vivid_text(ui, text); frame(ui); }
static void paste(Vivid *ui, const char *text) { vivid_clipboard_set(ui, text); key(ui, 'v', VV_COMMAND); }
static void press(Vivid *ui, float x, float y, VividButton button, unsigned held) {
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = x, .y = y, .button = button,
        .modifiers = held, .clicks = 1});
    frame(ui);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = x, .y = y, .button = button,
        .modifiers = held, .clicks = 1});
    frame(ui);
}

static VividRect part(Vivid *ui, const char *name, const char *piece) {
    VividRect r = {-1, -1, -1, -1};
    vivid_rect(ui, vivid_subkey(vivid_key(name), piece), &r);
    return r;
}

static void click(Vivid *ui, VividRect r) { press(ui, r.x + r.w / 2, r.y + r.h / 2, VV_PRIMARY, 0); }

static bool act(Vivid *ui, const char *name) {
    const bool done = vivid_activate(ui, name);
    frame(ui);
    return done;
}

static void blank(Vivid *ui, VividId parent, const State *s) { (void)ui; (void)parent; (void)s; }
static void show(Vivid *ui, void (*page)(Vivid *, VividId, const State *)) {
    vivid_blur(ui);
    state = (State){.page = blank};
    frame(ui);
    state.page = page;
    vivid_clipboard_set(ui, "");
    frame(ui);
    frame(ui);
}

static unsigned layers(Vivid *ui) { return vivid_stats(ui).layers; }

static bool seen(Vivid *ui, const char *text) {
    char *out = tree_text(ui);
    const bool found = strstr(out, text) != NULL;
    free(out);
    return found;
}
#define SENT(kind, words) (state.counts[kind] && !strcmp(state.text, words))
#define COUNT(kind) (state.counts[kind])

static struct { unsigned count, action; bool folders, multiple; char type[16]; } picked;
static bool pick(void *host, Vivid *ui, const VividPicker *p, unsigned action) {
    (void)host;
    (void)ui;
    picked.count++;
    picked.action = action;
    picked.folders = p->folders;
    picked.multiple = p->multiple;
    snprintf(picked.type, sizeof(picked.type), "%s", p->types && *p->types ? *p->types : "");
    return true;
}

static void numbers(void) {
    char out[VV_DECIMAL];
    double v = 0;
    CHECK(vv_decimal("12.5", &v) && v == 12.5);
    CHECK(vv_decimal(" -3e2 ", &v) && v == -300);
    CHECK(vv_decimal("0.1", &v) && v == 0.1);
    CHECK(vv_decimal("1e-320", &v) && v > 0 && v < 1e-319);
    CHECK(vv_decimal("0.000000000000000000000000000000001", &v) && fabs(v - 1e-33) < 1e-47);
    CHECK(vv_decimal("123456789012345678901234567890", &v) && fabs(v / 1.2345678901234568e29 - 1) < 1e-14);
    CHECK(!vv_decimal("", &v) && !vv_decimal("-", &v) && !vv_decimal(".", &v) && !vv_decimal("1e", &v) &&
        !vv_decimal("1e999", &v));
    CHECK(!vv_decimal("nan", &v) && !vv_decimal("0x10", &v) && !vv_decimal("1,5", &v) &&
        !vv_decimal("1 2", &v) && !vv_decimal(NULL, &v));
    const struct { double v; int places; bool padded; const char *text; } cases[] = {
        {0.1, -1, false, "0.1"}, {0.30000000000000004, 2, false, "0.3"}, {1.5, 2, true, "1.50"},
        {-0.001, 2, false, "0"}, {-2.25, -1, false, "-2.25"}, {1234567, -1, false, "1234567"},
        {1e21, -1, false, "1e21"}, {1.5e-9, -1, false, "1.5e-9"}, {2.675, 1, false, "2.7"}, {0.999, 2, false,
        "1"}, {99.999, 2, true, "100.00"}, {0, -1, false, "0"}, {NAN, -1, false, ""}, {INFINITY, 2, true, ""},
        {9007199254740991.0, -1, false, "9007199254740991"},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
        vv_decimal_text(out, cases[i].v, cases[i].places, cases[i].padded);
        CHECK(!strcmp(out, cases[i].text));
        if (strcmp(out, cases[i].text)) fprintf(stderr, "  %s, not %s\n", out, cases[i].text);
    }
    CHECK(vv_decimal_places("1.250") == 3 && vv_decimal_places("12") == 0);
}

static void fields(Vivid *ui, VividId parent, const State *s) {
    TextInput("Name", .key = "name", .action = 1, .max_length = 5, .clearable = true, .disabled = s->off);
    TextInput("Fixed", .key = "fixed", .value = "locked", .action = 1,
        .readonly = s->flag, .clearable = true);
    PasswordInput("Secret", .key = "secret", .action = 1, .max_length = 8);
}

static void unlabeled(Vivid *ui, VividId parent, const State *s) {
    static const VividOption options[] = {{.label = "One"}};
    (void)s;
    TextInput(NULL, .alt = "alt 0", .key = "a");
    NumberInput(NULL, .alt = "alt 1", .key = "b");
    PasswordInput(NULL, .alt = "alt 2", .key = "c");
    Select(NULL, .alt = "alt 3", .key = "d", .options = options, .count = 1);
    TextArea(NULL, .alt = "alt 4", .key = "e");
    PinInput(NULL, .alt = "alt 5", .key = "f");
    Autocomplete(NULL, .alt = "alt 6", .key = "g");
    TagsInput(NULL, .alt = "alt 7", .key = "h");
    Combobox(NULL, .alt = "alt 8", .key = "i", .options = options, .count = 1);
    ColorInput(NULL, .alt = "alt 9", .key = "j");
    DatePicker(NULL, .alt = "alt 10", .key = "k");
    TimePicker(NULL, .alt = "alt 11", .key = "l");
    ValueSlider(NULL, .alt = "alt 12", .key = "m");
}

static void names(Vivid *ui) {
    show(ui, unlabeled);
    for (unsigned i = 0; i < 13; ++i) {
        unsigned count = 0;
        const char *name = vivid_format(ui, "alt %u", i);
        for (VividId id = 1; id <= ui->count; ++id) {
            const VividNode *d = &ui->nodes[id].desc;
            if (!d->label || strcmp(d->label, name)) continue;
            count++;
            CHECK(d->role == VV_TEXTBOX || d->role == VV_COMBOBOX || d->role == VV_SLIDER);
        }
        CHECK(count == 1);
    }
}

static void text(Vivid *ui) {
    show(ui, fields);
    vivid_focus(ui, "name");
    frame(ui);
    CHECK(COUNT(VV_FOCUS) == 1 && state.leaves == 0);
    type(ui, "abc");
    CHECK(SENT(VV_CHANGE, "abc"));
    paste(ui, "d\xc3\xa9" "fgh");
    CHECK(SENT(VV_CHANGE, "abcd\xc3\xa9"));
    key(ui, 'z', VV_COMMAND);
    CHECK(SENT(VV_CHANGE, "abc"));
    key(ui, 'a', VV_COMMAND);
    type(ui, "123456789");
    CHECK(SENT(VV_CHANGE, "12345"));
    key(ui, VV_ENTER, 0);
    CHECK(COUNT(VV_SUBMIT) == 1);
    CHECK(act(ui, "Clear") && SENT(VV_CHANGE, "") && vivid_focused(ui, "name"));
    type(ui, "x");
    vivid_focus(ui, "fixed");
    CHECK(state.leaves == 1);
    state.flag = true;
    frame(ui);
    const unsigned before = COUNT(VV_CHANGE);
    type(ui, "no");
    CHECK(COUNT(VV_CHANGE) == before);
    state.off = true;
    frame(ui);
    CHECK(!vivid_focus(ui, "name"));

    show(ui, fields);
    vivid_focus(ui, "secret");
    type(ui, "hunter2");
    CHECK(SENT(VV_CHANGE, "hunter2") && !seen(ui, "hunter2"));
    vivid_clipboard_set(ui, "old");
    key(ui, 'a', VV_COMMAND);
    key(ui, 'c', VV_COMMAND);
    CHECK(!strcmp(vivid_clipboard(ui), "old"));
    CHECK(act(ui, "Show text") && seen(ui, "hunter2"));
    vivid_focus(ui, "secret");
    key(ui, 'a', VV_COMMAND);
    key(ui, 'c', VV_COMMAND);
    CHECK(!strcmp(vivid_clipboard(ui), "hunter2"));
    paste(ui, "a much longer one");
    CHECK(SENT(VV_CHANGE, "a much l"));
    CHECK(act(ui, "Hide text") && !seen(ui, "a much l"));
    key(ui, VV_TAB, 0);
    CHECK(!vivid_focused(ui, "secret") && !vivid_focused(ui, "other"));
    key(ui, VV_SPACE, 0);
    CHECK(seen(ui, "a much l"));
}

static void edits(Vivid *ui) {
    show(ui, fields);
    vivid_focus(ui, "name");
    type(ui, "word");
    const VividRect r = rect_of(ui, "name");
    vivid_focus(ui, "other");
    press(ui, r.x + r.w - 5, r.y + r.h / 2, VV_SECONDARY, 0);
    CHECK(layers(ui) >= 1 && seen(ui, "Select all") && state.leaves == 1);
    CHECK(act(ui, "Select all") && vivid_focused(ui, "name") && layers(ui) == 0);
    key(ui, VV_HOME, 0);
    key(ui, VV_RIGHT, VV_SHIFT);
    press(ui, r.x + 10, r.y + r.h / 2, VV_SECONDARY, 0);
    CHECK(act(ui, "Copy") && !strcmp(vivid_clipboard(ui), "w"));
    press(ui, r.x + r.w - 5, r.y + r.h / 2, VV_SECONDARY, 0);
    CHECK(!vivid_activate(ui, "Cut"));
    key(ui, VV_ESCAPE, 0);
    CHECK(layers(ui) == 0 && vivid_focused(ui, "name"));
    key(ui, 'a', VV_COMMAND);
    key(ui, VV_MENU_KEY, 0);
    CHECK(layers(ui) >= 1 && act(ui, "Cut"));
    CHECK(SENT(VV_CHANGE, "") && !strcmp(vivid_clipboard(ui), "word"));
    key(ui, VV_MENU_KEY, 0);
    key(ui, VV_DOWN, 0);
    CHECK(act(ui, "Paste") && SENT(VV_CHANGE, "word") && vivid_focused(ui, "name"));
    CHECK(state.leaves == 1);
    key(ui, VV_MENU_KEY, 0);
    click(ui, rect_of(ui, "secret"));
    CHECK(layers(ui) == 0 && state.leaves == 1 && vivid_focused(ui, "name"));
    click(ui, rect_of(ui, "secret"));
    CHECK(state.leaves == 2 && vivid_focused(ui, "secret"));
    type(ui, "pw");
    key(ui, 'a', VV_COMMAND);
    key(ui, VV_MENU_KEY, 0);
    CHECK(!vivid_activate(ui, "Copy") && !vivid_activate(ui, "Cut"));
    key(ui, VV_ESCAPE, 0);
}

static void areas(Vivid *ui, VividId parent, const State *s) {
    TextArea("Notes", .key = "notes", .action = 1, .rows = 2, .autosize = true,
        .max_rows = 4, .submit = s->flag);
    TextArea("Plain", .key = "plain", .action = 1);
}

static void area(Vivid *ui) {
    show(ui, areas);
    const float line = 21, two = part(ui, "notes", "frame").h;
    NEAR(two, 2 * line + 16);
    NEAR(part(ui, "plain", "frame").h, 3 * line + 16);
    vivid_focus(ui, "notes");
    type(ui, "one");
    key(ui, VV_ENTER, 0);
    type(ui, "two");
    CHECK(SENT(VV_CHANGE, "one\ntwo") && !COUNT(VV_SUBMIT));
    NEAR(part(ui, "notes", "frame").h, two);
    key(ui, VV_ENTER, 0);
    type(ui, "three");
    frame(ui);
    NEAR(part(ui, "notes", "frame").h, two + line);
    paste(ui, "\n4\n5\n6\n7");
    frame(ui);
    NEAR(part(ui, "notes", "frame").h, two + 2 * line);
    frame(ui);
    CHECK(vivid_scroll_offset(ui, vivid_subkey(vivid_key("notes"), "scroll")).y > 0);
    key(ui, VV_ENTER, VV_COMMAND);
    CHECK(SENT(VV_SUBMIT, "one\ntwo\nthree\n4\n5\n6\n7"));
    state.flag = true;
    frame(ui);
    key(ui, VV_ENTER, 0);
    CHECK(COUNT(VV_SUBMIT) == 2);
    key(ui, VV_ENTER, VV_SHIFT);
    CHECK(COUNT(VV_SUBMIT) == 2 && SENT(VV_CHANGE, "one\ntwo\nthree\n4\n5\n6\n7\n"));
}

static double amount;
static bool take(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui;
    (void)context;
    if (e->kind == VV_CHANGE && e->data) amount = *(const double *)e->data;
    return false;
}

static void figures(Vivid *ui, VividId parent, const State *s) {
    NumberInput("Count", .key = "count", .action = 1, .value = amount, .min = 1, .max = 10, .on = take,
        .disabled = s->off, .readonly = s->flag);
    NumberInput("Price", .key = "price", .action = 2, .value = 0.1, .step = 0.1,
        .precision = 2, .padded = true);
    NumberInput("Free", .key = "free", .action = 3, .value = NAN, .optional = true);
}

static void number(Vivid *ui) {
    amount = 5;
    show(ui, figures);
    vivid_focus(ui, "count");
    key(ui, VV_UP, 0);
    CHECK(amount == 6 && SENT(VV_CHANGE, "6") && state.value == 6);
    key(ui, VV_UP, VV_SHIFT);
    CHECK(amount == 10);
    const unsigned before = COUNT(VV_CHANGE);
    key(ui, VV_UP, 0);
    click(ui, part(ui, "count", "more"));
    CHECK(COUNT(VV_CHANGE) == before);
    key(ui, VV_PAGE_DOWN, 0);
    CHECK(amount == 1);
    key(ui, 'a', VV_COMMAND);
    type(ui, "7x");
    CHECK(amount == 7);
    type(ui, "5");
    CHECK(amount == 7);
    vivid_focus(ui, "other");
    frame(ui);
    CHECK(amount == 10 && SENT(VV_CHANGE, "10") && seen(ui, "10") && !seen(ui, "75"));
    vivid_focus(ui, "count");
    key(ui, 'a', VV_COMMAND);
    key(ui, VV_BACKSPACE, 0);
    key(ui, VV_ENTER, 0);
    CHECK(amount == 10 && SENT(VV_SUBMIT, "10"));
    amount = 3;
    frame(ui);
    CHECK(seen(ui, "\"3\""));
    const VividRect r = rect_of(ui, "count");
    vivid_wheel(ui, r.x + 5, r.y + 5, 20);
    frame(ui);
    CHECK(amount == 2);
    vivid_wheel(ui, r.x + 5, r.y + 5, -20);
    frame(ui);
    CHECK(amount == 3);
    vivid_focus(ui, "other");
    vivid_wheel(ui, r.x + 5, r.y + 5, -20);
    frame(ui);
    CHECK(amount == 3);
    click(ui, part(ui, "count", "more"));
    CHECK(amount == 4 && vivid_focused(ui, "count"));
    click(ui, part(ui, "count", "less"));
    CHECK(amount == 3);
    state.flag = true;
    frame(ui);
    key(ui, VV_UP, 0);
    CHECK(amount == 3);
    state.flag = false;
    state.off = true;
    frame(ui);
    CHECK(!vivid_focus(ui, "count"));

    vivid_focus(ui, "price");
    CHECK(seen(ui, "0.10"));
    key(ui, VV_UP, 0);
    CHECK(SENT(VV_CHANGE, "0.20"));
    key(ui, 'a', VV_COMMAND);
    for (const char *c = "1,239"; *c; ++c) type(ui, (char[]){*c, 0});
    CHECK(SENT(VV_CHANGE, "1.23"));
    vivid_focus(ui, "free");
    frame(ui);
    paste(ui, "$1,234,567.5");
    CHECK(SENT(VV_CHANGE, "1234567.5"));
    key(ui, 'a', VV_COMMAND);
    paste(ui, "1.234,5");
    CHECK(SENT(VV_CHANGE, "1234.5"));
    key(ui, 'a', VV_COMMAND);
    paste(ui, "3 eggs");
    CHECK(SENT(VV_CHANGE, "3"));
}

static char code[40];
static void pins(Vivid *ui, VividId parent, const State *s) {
    PinInput("Code", .key = "code", .action = 1, .digits = true, .length = 6,
        .value = s->controlled ? code : NULL, .disabled = s->off);
    PinInput("Hidden", .key = "hidden", .action = 2, .masked = true);
    PinInput("Long", .key = "long", .action = 3, .length = 4000);
}

static void pin(Vivid *ui) {
    show(ui, pins);
    vivid_focus(ui, "code");
    type(ui, "1");
    type(ui, "a");
    CHECK(SENT(VV_CHANGE, "1") && COUNT(VV_CHANGE) == 1);
    type(ui, "2");
    key(ui, VV_LEFT, 0);
    type(ui, "2");
    CHECK(COUNT(VV_CHANGE) == 2);
    key(ui, VV_BACKSPACE, 0);
    CHECK(SENT(VV_CHANGE, "1"));
    paste(ui, "12 34-56 78");
    CHECK(SENT(VV_SUBMIT, "123456") && COUNT(VV_SUBMIT) == 1);
    paste(ui, "123456");
    type(ui, "6");
    CHECK(COUNT(VV_SUBMIT) == 1);
    key(ui, VV_ENTER, 0);
    CHECK(COUNT(VV_SUBMIT) == 2);
    key(ui, 'c', VV_COMMAND);
    CHECK(!strcmp(vivid_clipboard(ui), "123456"));
    const VividRect r = rect_of(ui, "code");
    press(ui, r.x + 44 + 10, r.y + 10, VV_PRIMARY, 0);
    key(ui, VV_DELETE, 0);
    CHECK(SENT(VV_CHANGE, "13456") && COUNT(VV_SUBMIT) == 2);
    type(ui, "9");
    CHECK(SENT(VV_SUBMIT, "193456"));
    key(ui, VV_HOME, 0);
    key(ui, VV_LEFT, 0);
    type(ui, "8");
    CHECK(SENT(VV_SUBMIT, "893456"));
    state.controlled = true;
    snprintf(code, sizeof(code), "42");
    frame(ui);
    type(ui, "7");
    CHECK(SENT(VV_CHANGE, "427"));
    press(ui, r.x + 10, r.y + 10, VV_SECONDARY, 0);
    CHECK(act(ui, "Paste") && SENT(VV_SUBMIT, "123456"));
    state.off = true;
    frame(ui);
    CHECK(!vivid_focus(ui, "code"));

    vivid_focus(ui, "hidden");
    paste(ui, "abcd");
    CHECK(SENT(VV_SUBMIT, "abcd") && !seen(ui, "abcd") && !seen(ui, "\"a\""));
    key(ui, 'c', VV_COMMAND);
    key(ui, 'x', VV_COMMAND);
    CHECK(!strcmp(vivid_clipboard(ui), "abcd") && COUNT(VV_CHANGE) && SENT(VV_SUBMIT, "abcd"));
    key(ui, VV_TAB, 0);
    CHECK(vivid_focused(ui, "long"));
    char many[200];
    memset(many, 'z', sizeof(many));
    many[199] = 0;
    paste(ui, many);
    CHECK(COUNT(VV_SUBMIT) && strlen(state.text) == 32);
}

static bool retag(Vivid *ui, const VividEvent *e, void *context) {
    static char words[16][32];
    static unsigned next;
    (void)ui;
    (void)context;
    if (e->kind != VV_CHANGE) return false;
    if (e->value <= 0)
        memmove(state.tags + e->index, state.tags + e->index + 1, (--state.tag_count - (size_t)e->index) *
            sizeof(*state.tags));
    else if (state.tag_count < 16) {
        CHECK(e->index == (int64_t)state.tag_count);
        snprintf(words[next % 16], 32, "%s", e->text);
        state.tags[state.tag_count++] = words[next++ % 16];
    }
    return false;
}

static void labels(Vivid *ui, VividId parent, const State *s) {
    TagsInput("Tags", .key = "tags", .tags = s->tags, .count = s->tag_count, .action = 1, .on = retag,
        .most = s->flag ? 4 : 0, .duplicates = s->controlled, .disabled = s->off, .placeholder = "Add a tag");
}

static void tags(Vivid *ui) {
    show(ui, labels);
    vivid_focus(ui, "tags");
    type(ui, " red ");
    key(ui, VV_ENTER, 0);
    CHECK(SENT(VV_CHANGE, "red") && state.value == 1 && state.tag_count == 1);
    type(ui, "blue");
    type(ui, ",");
    CHECK(state.tag_count == 2 && !strcmp(state.tags[1], "blue") && COUNT(VV_CHANGE) == 2);
    type(ui, "red,");
    CHECK(state.tag_count == 2);
    paste(ui, "green, black\nred\n");
    CHECK(state.tag_count == 4 && !strcmp(state.tags[3], "black"));
    type(ui, "x");
    key(ui, VV_BACKSPACE, 0);
    CHECK(state.tag_count == 4);
    key(ui, VV_BACKSPACE, 0);
    CHECK(state.tag_count == 3 && SENT(VV_CHANGE, "black") && state.value == 0 && state.index == 3);
    key(ui, VV_LEFT, 0);
    key(ui, VV_LEFT, 0);
    key(ui, VV_DELETE, 0);
    CHECK(state.tag_count == 2 && SENT(VV_CHANGE, "blue"));
    CHECK(act(ui, "Remove red") && state.tag_count == 1 && !strcmp(state.tags[0], "green"));
    state.flag = true;
    frame(ui);
    vivid_focus(ui, "tags");
    paste(ui, "a,b,c,d,e");
    CHECK(state.tag_count == 4 && seen(ui, "d,e"));
    key(ui, VV_ENTER, 0);
    CHECK(state.tag_count == 4 && !COUNT(VV_SUBMIT));
    key(ui, 'a', VV_COMMAND);
    key(ui, VV_BACKSPACE, 0);
    key(ui, VV_ENTER, 0);
    CHECK(SENT(VV_SUBMIT, ""));
    state.flag = false;
    state.controlled = true;
    frame(ui);
    type(ui, "a");
    key(ui, VV_MENU_KEY, 0);
    CHECK(state.tag_count == 4);
    key(ui, VV_ESCAPE, 0);
    vivid_focus(ui, "other");
    CHECK(state.tag_count == 5 && state.leaves == 1);
    frame(ui);
    vivid_keyboard(ui, VV_BACKSPACE, 0);
    vivid_focus(ui, "tags");
    vivid_keyboard(ui, VV_BACKSPACE, 0);
    vivid_keyboard(ui, VV_BACKSPACE, 0);
    CHECK(state.tag_count == 3);
    state.off = true;
    frame(ui);
    CHECK(!vivid_focus(ui, "tags") && !vivid_activate(ui, "Remove a"));
}

/* The best of a few frames, since other programs can hold up any one of them. */
static double fastest(Vivid *ui, const char *name) {
    double best = 1;
    for (int i = 0; i < 20; ++i) {
        frame(ui);
        best = fmin(best, vivid_stats(ui).build_time);
    }
    printf("%s: %.0f us a frame for 10,000 options\n", name, best * 1e6);
    return best;
}

static const VividOption cities[] = {{"Amsterdam", .group = "Europe"}, {"Berlin", .group = "Europe",
    .detail = "Germany"}, {"Boston", .group = "America", .disabled = true}, {"Buenos Aires",
    .group = "America"}, {"\xc3\x85rhus", .group = "Europe"}};
enum { CITIES = 5, LOTS = 10000 };
static VividOption lots[LOTS];
static char lot_names[LOTS][16];

static void suggests(Vivid *ui, VividId parent, const State *s) {
    Autocomplete("City", .key = "city", .options = cities, .count = CITIES, .action = 1, .loose = s->flag,
        .eager = s->controlled, .disabled = s->off);
    Autocomplete("Many", .key = "many", .options = lots, .count = LOTS, .action = 2, .shown = LOTS);
}

static void complete(Vivid *ui) {
    show(ui, suggests);
    vivid_focus(ui, "city");
    frame(ui);
    CHECK(layers(ui) == 0);
    type(ui, "B");
    CHECK(SENT(VV_CHANGE, "B") && layers(ui) == 1 && seen(ui, "Berlin") && !seen(ui, "Amsterdam") &&
        vivid_focused(ui, "city"));
    key(ui, VV_DOWN, 0);
    key(ui, VV_ENTER, 0);
    CHECK(SENT(VV_SUBMIT, "Buenos Aires") && state.index == 3 && COUNT(VV_SUBMIT) == 1 &&
        COUNT(VV_CHANGE) == 2 && layers(ui) == 0);
    key(ui, 'a', VV_COMMAND);
    type(ui, "\xc3\xa5");
    CHECK(seen(ui, "\xc3\x85rhus"));
    key(ui, VV_ESCAPE, 0);
    CHECK(layers(ui) == 0 && vivid_focused(ui, "city"));
    key(ui, VV_ENTER, 0);
    CHECK(SENT(VV_SUBMIT, "\xc3\xa5") && state.index == VV_NO_OPTION);
    key(ui, 'a', VV_COMMAND);
    type(ui, "ber");
    click(ui, rect_of(ui, "other"));
    CHECK(layers(ui) == 0 && !vivid_focused(ui, "city"));
    vivid_focus(ui, "city");
    key(ui, VV_DOWN, 0);
    CHECK(layers(ui) == 1 && act(ui, "Berlin") && SENT(VV_SUBMIT, "Berlin") && state.index == 1 &&
        vivid_focused(ui, "city"));
    state.flag = true;
    frame(ui);
    key(ui, 'a', VV_COMMAND);
    type(ui, "am");
    key(ui, VV_ENTER, 0);
    CHECK(SENT(VV_SUBMIT, "am") && state.index == VV_NO_OPTION);
    vivid_text(ui, "s");
    vivid_keyboard(ui, VV_DOWN, 0);
    vivid_keyboard(ui, VV_ENTER, 0);
    CHECK(SENT(VV_SUBMIT, "Amsterdam") && state.index == 0);
    frame(ui);
    key(ui, 'a', VV_COMMAND);
    key(ui, VV_BACKSPACE, 0);
    CHECK(layers(ui) == 0);
    state.controlled = true;
    vivid_focus(ui, "other");
    frame(ui);
    vivid_focus(ui, "city");
    frame(ui);
    CHECK(layers(ui) == 1 && seen(ui, "Amsterdam"));
    state.off = true;
    frame(ui);
    CHECK(layers(ui) == 0 && !vivid_focus(ui, "city"));

    vivid_focus(ui, "many");
    type(ui, "row");
    frame(ui);
    CHECK(layers(ui) == 1 && vivid_stats(ui).nodes < 300 && !vivid_stats(ui).overflow);
    key(ui, VV_UP, 0);
    frame(ui);
    key(ui, VV_ENTER, 0);
    CHECK(SENT(VV_SUBMIT, "Row 9999") && state.index == 9999);
}

static bool choose(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui;
    (void)context;
    if (e->kind != VV_CHANGE || !e->data) return false;
    const VividChoices *c = e->data;
    state.chosen_count = c->count < 16 ? c->count : 16;
    if (c->count) memcpy(state.chosen, c->items, state.chosen_count * sizeof(int64_t));
    return false;
}

static int64_t town;
static bool settle(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui;
    (void)context;
    if (e->kind == VV_CHANGE) town = e->index;
    return false;
}

static void combos(Vivid *ui, VividId parent, const State *s) {
    Combobox("Town", .key = "town", .options = cities, .count = CITIES, .selected = town, .action = 1,
        .on = settle, .clearable = true, .disabled = s->off);
    Combobox("Towns", .key = "towns", .options = cities, .count = CITIES, .multiple = true,
        .chosen = s->chosen, .chosen_count = s->chosen_count, .on = choose, .action = 2,
        .create = true, .shown = 2);
    Combobox("Many", .key = "manytowns", .options = lots, .count = LOTS, .selected = 5000, .action = 3);
    Combobox("None", .key = "none", .action = 4, .selected = 7, .empty = "Nothing yet");
}

static void combo(Vivid *ui) {
    town = VV_NO_OPTION;
    show(ui, combos);
    vivid_focus(ui, "town");
    key(ui, VV_DOWN, 0);
    CHECK(layers(ui) == 1 && seen(ui, "Amsterdam") && vivid_focused(ui, "town"));
    key(ui, VV_ENTER, 0);
    CHECK(town == 0 && SENT(VV_CHANGE, "Amsterdam") && layers(ui) == 0 && state.value == 1);
    type(ui, "ber");
    CHECK(layers(ui) == 1 && COUNT(VV_CHANGE) == 1);
    key(ui, VV_ENTER, 0);
    CHECK(town == 1 && SENT(VV_CHANGE, "Berlin"));
    type(ui, "zzz");
    CHECK(seen(ui, "No matches"));
    key(ui, VV_ENTER, 0);
    CHECK(town == 1 && layers(ui) == 1);
    key(ui, VV_ESCAPE, 0);
    CHECK(layers(ui) == 0 && town == 1);
    type(ui, "q");
    vivid_focus(ui, "other");
    frame(ui);
    CHECK(layers(ui) == 0 && state.leaves == 1 && !seen(ui, "\"q\""));
    click(ui, part(ui, "town", "toggle"));
    CHECK(layers(ui) == 1 && vivid_focused(ui, "town"));
    click(ui, part(ui, "town", "toggle"));
    CHECK(layers(ui) == 0);
    click(ui, rect_of(ui, "town"));
    CHECK(layers(ui) == 1);
    CHECK(!vivid_activate(ui, "Boston"));
    CHECK(act(ui, "Buenos Aires") && town == 3 && layers(ui) == 0 && vivid_focused(ui, "town"));
    key(ui, VV_BACKSPACE, 0);
    CHECK(town == VV_NO_OPTION && SENT(VV_CHANGE, "") && state.value == 0);
    state.off = true;
    frame(ui);
    CHECK(!vivid_focus(ui, "town"));

    vivid_focus(ui, "towns");
    key(ui, VV_DOWN, 0);
    key(ui, VV_DOWN, 0);
    key(ui, VV_ENTER, 0);
    CHECK(state.chosen_count == 1 && state.chosen[0] == 1 && layers(ui) == 1 &&
        SENT(VV_CHANGE, "Berlin") && state.value == 1);
    type(ui, "ams");
    key(ui, VV_ENTER, 0);
    CHECK(state.chosen_count == 2 && state.chosen[0] == 0 && state.chosen[1] == 1);
    key(ui, VV_ENTER, 0);
    CHECK(state.chosen_count == 1 && state.value == 0 && state.index == 0);
    type(ui, "Paris");
    CHECK(seen(ui, "Create"));
    key(ui, VV_ENTER, 0);
    CHECK(SENT(VV_SUBMIT, "Paris") && state.index == VV_NO_OPTION);
    type(ui, "BERLIN");
    CHECK(!seen(ui, "Create"));
    key(ui, VV_ESCAPE, 0);
    key(ui, VV_BACKSPACE, 0);
    CHECK(state.chosen_count == 0 && SENT(VV_CHANGE, "Berlin") && state.value == 0);
    const int64_t some[] = {4, 1, 99, 1, 0, -3};
    memcpy(state.chosen, some, sizeof(some));
    state.chosen_count = 6;
    frame(ui);
    CHECK(seen(ui, "+1 more") && act(ui, "Remove Amsterdam"));
    CHECK(state.chosen_count == 2 && state.chosen[0] == 1 && state.chosen[1] == 4 &&
        SENT(VV_CHANGE, "Amsterdam"));
    vivid_focus(ui, "towns");
    key(ui, VV_LEFT, 0);
    key(ui, VV_LEFT, 0);
    key(ui, VV_BACKSPACE, 0);
    CHECK(state.chosen_count == 1 && state.chosen[0] == 4);

    vivid_focus(ui, "manytowns");
    key(ui, VV_DOWN, 0);
    CHECK(layers(ui) == 1 && vivid_stats(ui).nodes < 300 && seen(ui, "Row 5000") && !seen(ui, "Row 4900"));
    CHECK(fastest(ui, "Combobox") < 0.05);
    key(ui, VV_PAGE_DOWN, 0);
    key(ui, VV_ENTER, 0);
    CHECK(SENT(VV_CHANGE, "Row 5008") && state.index == 5008);
    type(ui, "row 77");
    vivid_scroll(ui, rect_of(ui, "manytowns").x + 20, rect_of(ui, "manytowns").y + 80, 0, 1e9f, 0);
    frame(ui);
    frame(ui);
    CHECK(seen(ui, "Row 7799") && vivid_stats(ui).nodes < 300);
    vivid_focus(ui, "none");
    key(ui, VV_DOWN, 0);
    CHECK(seen(ui, "Nothing yet"));
}

static void lists(Vivid *ui, VividId parent, const State *s) {
    Select("Long", .key = "long", .options = lots, .count = LOTS, .selected = 9000,
        .action = 1, .disabled = s->off);
    Select("Grouped", .key = "grouped", .options = cities, .count = CITIES, .selected = 1, .action = 2);
}

static void selects(Vivid *ui) {
    show(ui, lists);
    vivid_focus(ui, "long");
    key(ui, VV_ENTER, 0);
    CHECK(layers(ui) == 1 && seen(ui, "Row 9000") && vivid_stats(ui).nodes < 300);
    key(ui, VV_PAGE_UP, 0);
    key(ui, VV_ENTER, 0);
    CHECK(SENT(VV_CHANGE, "Row 8992") && state.index == 8992 && layers(ui) == 0);
    key(ui, VV_DOWN, 0);
    key(ui, VV_END, 0);
    key(ui, VV_DOWN, 0);
    CHECK(seen(ui, "\"Row 0\""));
    key(ui, VV_ENTER, 0);
    CHECK(SENT(VV_CHANGE, "Row 0") && state.index == 0);
    vivid_focus(ui, "grouped");
    key(ui, VV_DOWN, 0);
    key(ui, VV_DOWN, 0);
    key(ui, VV_SPACE, 0);
    CHECK(SENT(VV_CHANGE, "Buenos Aires"));
    state.off = true;
    frame(ui);
    CHECK(!vivid_focus(ui, "long"));
}

static bool tint(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui;
    (void)context;
    if (e->kind == VV_CHANGE && e->data) state.color = *(const VividColor *)e->data;
    return false;
}

static const VividColor brand[] = {{1, 0, 0, 1}, {0, 1, 0, 1}, {0, 0, 1, 1}};
static void colors(Vivid *ui, VividId parent, const State *s) {
    ColorInput("Brand", .key = "brand", .value = s->color, .action = 1, .on = tint, .disabled = s->off);
    ColorInput("Tint", .key = "tint", .value = {1, 1, 1, 0.5f}, .action = 2, .alpha = true,
        .swatches = brand, .swatch_count = 3);
}

static void color(Vivid *ui) {
    show(ui, colors);
    CHECK(seen(ui, "#000000") && seen(ui, "#ffffff80"));
    vivid_focus(ui, "brand");
    key(ui, 'a', VV_COMMAND);
    type(ui, "teal");
    CHECK(SENT(VV_CHANGE, "#008080") && state.color.a == 1);
    CHECK(seen(ui, "teal"));
    key(ui, VV_ENTER, 0);
    CHECK(SENT(VV_SUBMIT, "#008080") && seen(ui, "#008080"));
    key(ui, 'a', VV_COMMAND);
    type(ui, "nonsense");
    vivid_focus(ui, "other");
    frame(ui);
    CHECK(COUNT(VV_CHANGE) == 1 && seen(ui, "#008080") && !seen(ui, "nonsense"));
    state.color = VV_COLOR(0xff0000);
    frame(ui);
    CHECK(seen(ui, "#ff0000"));
    click(ui, part(ui, "brand", "swatch"));
    CHECK(layers(ui) == 1 && !vivid_focused(ui, "brand"));
    const VividRect hue = part(ui, "brand", "hue"), field = part(ui, "brand", "field");
    press(ui, hue.x + hue.w / 3, hue.y + 8, VV_PRIMARY, 0);
    CHECK(SENT(VV_CHANGE, "#00ff00"));
    vivid_pointer(ui, field.x + field.w / 2, field.y + 5, 1);
    vivid_pointer(ui, field.x - 50, field.y - 50, -1);
    frame(ui);
    CHECK(SENT(VV_CHANGE, "#ffffff"));
    vivid_pointer(ui, field.x + field.w + 50, field.y, -1);
    vivid_pointer(ui, field.x + field.w + 50, field.y, 0);
    frame(ui);
    CHECK(SENT(VV_CHANGE, "#00ff00"));
    key(ui, VV_TAB, 0);
    key(ui, VV_HOME, 0);
    CHECK(SENT(VV_CHANGE, "#ff0000"));
    key(ui, VV_TAB, 0);
    key(ui, VV_HOME, 0);
    key(ui, VV_DOWN, 0);
    key(ui, VV_ENTER, 0);
    CHECK(layers(ui) == 0 && vivid_focused(ui, "brand") && COUNT(VV_CHANGE) > 4);
    key(ui, VV_DOWN, 0);
    CHECK(layers(ui) == 1);
    key(ui, VV_ESCAPE, 0);
    CHECK(layers(ui) == 0 && vivid_focused(ui, "brand"));
    state.off = true;
    frame(ui);
    CHECK(!vivid_focus(ui, "brand"));
    vivid_focus(ui, "tint");
    key(ui, VV_DOWN, 0);
    CHECK(act(ui, "#0000ff") && SENT(VV_CHANGE, "#0000ffff") && layers(ui) == 0);
    key(ui, VV_DOWN, 0);
    const VividRect alpha = part(ui, "tint", "alpha");
    press(ui, alpha.x + 1, alpha.y + 5, VV_PRIMARY, 0);
    CHECK(!strncmp(state.text, "#ffffff0", 8));
    press(ui, 395, 5, VV_PRIMARY, 0);
    CHECK(layers(ui) == 0);
}

static const char *const pictures[] = {".PNG", "jpg", NULL};
static const char *chosen_files;
static void files(Vivid *ui, VividId parent, const State *s) {
    FileInput("Photo", .key = "photo", .files = chosen_files, .accept = pictures,
        .action = 1, .disabled = s->off);
    FileInput("Folders", .key = "folders", .files = "/a/b\n/c\n", .multiple = true,
        .folders = true, .action = 2);
    Dropzone("Drop pictures", .key = "zone", .accept = pictures, .action = 3, .hint = "PNG or JPG",
        .single = s->flag, .no_click = s->controlled, .disabled = s->off);
}

static void movers(Vivid *ui, VividId parent, const State *s);
static void file(Vivid *ui) {
    chosen_files = NULL;
    memset(&picked, 0, sizeof(picked));
    show(ui, files);
    CHECK(seen(ui, "Choose a file") && seen(ui, "2 folders"));
    click(ui, rect_of(ui, "photo"));
    CHECK(picked.count == 1 && !picked.multiple && !strcmp(picked.type, "png"));
    unsigned asked = picked.action;
    CHECK(!vv_app_event(ui, (VividEvent){.kind = VV_FILES, .action = 1, .text = "/x/one.gif"}) ||
        SENT(VV_FILES, "/x/one.gif"));
    const unsigned old = COUNT(VV_FILES);
    CHECK(vv_app_event(ui, (VividEvent){.kind = VV_FILES, .action = asked,
        .text = "/x/notes.txt\n/x/two.png\n/x/three.png"}));
    CHECK(COUNT(VV_FILES) == old + 1 && SENT(VV_FILES, "/x/two.png") && last_action == 1);
    vv_app_event(ui, (VividEvent){.kind = VV_FILES, .action = asked, .text = "/x/two.png"});
    CHECK(COUNT(VV_FILES) == old + 1);
    click(ui, rect_of(ui, "photo"));
    asked = picked.action;
    vv_app_event(ui, (VividEvent){.kind = VV_FILES, .action = asked});
    CHECK(COUNT(VV_FILES) == old + 1);
    click(ui, rect_of(ui, "photo"));
    asked = picked.action;
    show(ui, movers);
    vv_app_event(ui, (VividEvent){.kind = VV_FILES, .action = asked, .text = "/x/one.gif"});
    CHECK(SENT(VV_FILES, "/x/one.gif") && last_action == 1);
    show(ui, files);
    picked.count = 1;
    chosen_files = "/Users/me/Pictures/cat.png";
    frame(ui);
    CHECK(seen(ui, "cat.png"));
    CHECK(act(ui, "Clear") && SENT(VV_FILES, "") && picked.count == 1);
    vivid_focus(ui, "photo");
    key(ui, VV_BACKSPACE, 0);
    CHECK(COUNT(VV_FILES) == 2);
    key(ui, VV_ENTER, 0);
    CHECK(picked.count == 2);
    act(ui, "folders");
    CHECK(picked.count == 3 && picked.folders && picked.multiple && !*picked.type);
    const VividRect r = rect_of(ui, "photo"), z = rect_of(ui, "zone");
    vivid_drop_files(ui, r.x + 5, r.y + 5, "/x/notes.txt\n/x/one.PNG\n/x/two.jpg");
    CHECK(SENT(VV_FILES, "/x/one.PNG"));

    vivid_drag_files(ui, z.x + 5, z.y + 5, true);
    frame(ui);
    vivid_drop_files(ui, z.x + 5, z.y + 5, "/x/one.png\n/x/two.JPG\n/x/three.gif\n/x/.png\n/x.png/four");
    frame(ui);
    CHECK(SENT(VV_FILES, "/x/one.png\n/x/two.JPG"));
    const unsigned before = COUNT(VV_FILES);
    vivid_drop_files(ui, z.x + 5, z.y + 5, "/x/three.gif");
    frame(ui);
    CHECK(COUNT(VV_FILES) == before);
    click(ui, z);
    CHECK(picked.count == 4 && picked.multiple);
    vivid_focus(ui, "zone");
    key(ui, VV_SPACE, 0);
    CHECK(picked.count == 5);
    state.flag = state.controlled = true;
    frame(ui);
    click(ui, z);
    CHECK(picked.count == 5 && !vivid_focus(ui, "zone"));
    vivid_drop_files(ui, z.x + 5, z.y + 5, "/x/one.png\n/x/two.jpg");
    CHECK(SENT(VV_FILES, "/x/one.png"));
    state.off = true;
    frame(ui);
    const unsigned total = COUNT(VV_FILES);
    vivid_drop_files(ui, z.x + 5, z.y + 5, "/x/one.png");
    CHECK(COUNT(VV_FILES) == total || SENT(VV_FILES, "/x/one.png"));
}

static void movers(Vivid *ui, VividId parent, const State *s) {
    if (s->flag)
        Transfer("Big", .key = "big", .options = lots, .count = LOTS, .action = 2, .chosen = s->chosen,
            .chosen_count = s->chosen_count, .on = choose);
    else
        Transfer("Cities", .key = "move", .options = cities, .count = CITIES, .chosen = s->chosen,
            .chosen_count = s->chosen_count, .action = 1, .on = choose, .disabled = s->off);
}

static VividKey side(const char *name, const char *piece, int which) {
    return vivid_indexkey(vivid_subkey(vivid_key(name), piece), (uint64_t)which);
}

static VividRect box(Vivid *ui, VividKey id) {
    VividRect r = {-1, -1, -1, -1};
    vivid_rect(ui, id, &r);
    return r;
}

static void transfer(Vivid *ui) {
    show(ui, movers);
    click(ui, box(ui, side("move", "move", 0)));
    CHECK(!COUNT(VV_CHANGE));
    CHECK(act(ui, "Berlin") && act(ui, "Amsterdam"));
    click(ui, box(ui, side("move", "move", 0)));
    CHECK(COUNT(VV_CHANGE) == 1 && state.value == 1 && state.chosen_count == 2 &&
        state.chosen[0] == 0 && state.chosen[1] == 1);
    click(ui, box(ui, side("move", "all", 0)));
    vivid_focus_key(ui, side("move", "list", 0));
    key(ui, VV_ENTER, 0);
    CHECK(state.chosen_count == 4 && state.chosen[2] == 3 && state.chosen[3] == 4);
    vivid_focus_key(ui, side("move", "list", 1));
    frame(ui);
    key(ui, VV_DOWN, 0);
    key(ui, VV_SPACE, 0);
    key(ui, VV_END, 0);
    key(ui, VV_SPACE, 0);
    key(ui, VV_ENTER, 0);
    CHECK(state.chosen_count == 2 && state.value == 0 && state.chosen[0] == 0 && state.chosen[1] == 3);
    vivid_focus_key(ui, side("move", "search", 0));
    type(ui, "BER");
    CHECK(seen(ui, "Berlin") && !seen(ui, "rhus"));
    vivid_focus_key(ui, side("move", "list", 0));
    key(ui, 'a', VV_COMMAND);
    key(ui, VV_ENTER, 0);
    CHECK(state.chosen_count == 3 && state.chosen[1] == 1);
    state.off = true;
    frame(ui);
    CHECK(!vivid_activate(ui, "Berlin"));

    state.off = false;
    state.flag = true;
    state.chosen_count = 0;
    frame(ui);
    frame(ui);
    CHECK(vivid_stats(ui).nodes < 400 && fastest(ui, "Transfer") < 0.05);
    vivid_focus_key(ui, side("big", "list", 0));
    key(ui, VV_END, 0);
    CHECK(seen(ui, "Row 9999"));
    key(ui, 'a', VV_COMMAND);
    key(ui, VV_ENTER, 0);
    CHECK(state.chosen_count == 16 && state.chosen[15] == 15);
}

static void signup(Vivid *ui, VividId parent, const State *s) {
    TextInput("Email", .key = "email", .action = 1, .value = vivid_form_value(s->form, "email"),
        .error = vivid_form_error(s->form, "email"));
    NumberInput("Age", .key = "age", .action = 1, .value = 18, .min = 18, .max = 120,
        .error = vivid_form_error(s->form, "age"));
    PinInput("Code", .key = "pin", .action = 1, .error = vivid_form_error(s->form, "pin"));
}

static void form(Vivid *ui) {
    static const VividRule email[] = {{.kind = VV_RULE_EMAIL}}, pinned[] = {{.kind = VV_RULE_MIN_LENGTH,
        .limit = 4}}, old[] = {{.kind = VV_RULE_MIN, .limit = 21}};
    const VividFormField all[] = {{"email", "", email, 1}, {"age", "18", old, 1}, {"pin", "", pinned, 1}};
    VividForm *made = vivid_form(all, 3);
    show(ui, blank);
    state.form = made;
    state.page = signup;
    frame(ui);
    vivid_focus(ui, "email");
    type(ui, "ada");
    CHECK(!strcmp(vivid_form_value(made, "email"), "ada") && !vivid_form_error(made, "email"));
    vivid_focus(ui, "age");
    frame(ui);
    CHECK(vivid_form_error(made, "email"));
    key(ui, VV_UP, 0);
    CHECK(!strcmp(vivid_form_value(made, "age"), "19"));
    vivid_focus(ui, "pin");
    CHECK(vivid_form_error(made, "age"));
    type(ui, "12");
    vivid_focus(ui, "email");
    CHECK(vivid_form_error(made, "pin") && !strcmp(vivid_form_value(made, "pin"), "12"));
    show(ui, blank);
    vivid_form_free(made);
}

static void still(Vivid *ui) {
    void (*const all[])(Vivid *, VividId, const State *) = {pins, labels, lists, files, movers};
    for (size_t i = 0; i < sizeof(all) / sizeof(*all); ++i) {
        show(ui, all[i]);
        vivid_focus(ui, "other");
        for (int n = 0; n < 60; ++n) frame(ui);
        CHECK(!vivid_changed(ui) && isinf(vivid_deadline(ui)));
    }
}

int main(void) {
    for (int i = 0; i < LOTS; ++i) {
        snprintf(lot_names[i], sizeof(lot_names[i]), "Row %d", i);
        lots[i] = (VividOption){.label = lot_names[i]};
    }
    const VividApp app = {.view = view, .update = update};
    state.page = fields;
    Vivid *ui = vivid_create(&app, &state);
    VvHost host = *ui->hub->host;
    host.pick = pick;
    ui->hub->host = &host;
    frame(ui);
    numbers();
    names(ui);
    text(ui);
    edits(ui);
    area(ui);
    number(ui);
    pin(ui);
    tags(ui);
    complete(ui);
    combo(ui);
    selects(ui);
    color(ui);
    file(ui);
    transfer(ui);
    form(ui);
    still(ui);
    CHECK(!vivid_stats(ui).overflow);
    vivid_destroy(ui);
    return REPORT("Input");
}
