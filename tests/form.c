#include "check.h"

static bool even(const char *value, const VividForm *form, void *context) {
    (void)form;
    (*(unsigned *)context)++;
    return strlen(value) % 2 == 0;
}

static bool wrong(const VividForm *f, const char *name, const char *text) {
    const char *error = vivid_form_error(f, name);
    return error && !strcmp(error, text);
}

static void rules(void) {
    static const char *const sizes[] = {"small", "large"};
    unsigned calls = 0;
    const VividRule all[] = {{.kind = VV_RULE_REQUIRED}, {VV_RULE_MIN_LENGTH, .limit = 3},
        {VV_RULE_MAX_LENGTH, .limit = 5}, {.kind = VV_RULE_EMAIL}, {.kind = VV_RULE_NUMBER}, {VV_RULE_MIN,
        .limit = 1.5}, {VV_RULE_MAX, .limit = 10}, {VV_RULE_ONE_OF, .options = sizes, .count = 2},
        {VV_RULE_CUSTOM, .valid = even, .context = &calls, .message = "Odd"}};
    const struct { unsigned rule; const char *value; bool good; } cases[] = {
        {0, "", false}, {0, " \t\n", false}, {0, "x", true}, {1, "ab", false}, {1, "abc", true},
        {1, "", true}, {1, "\u00e9\u00e9", false}, {2, "\u00e9\u00e9\u00e9\u00e9\u00e9", true}, {2, "abcdef",
        false}, {3, "a@b.co", true}, {3, "a@b", false}, {3, "@b.co", false}, {3, "a@.co", false},
        {3, "a@b.", false}, {3, "a b@c.de", false}, {3, "a@b@c.de", false}, {3, "a@b..de", false},
        {4, "1.5e3", true}, {4, "1,5", false}, {4, "0x10", false}, {4, "nan", false}, {4, "-2", true},
        {5, "1.5", true}, {5, "1.4", false}, {5, "x", false}, {6, "10", true}, {6, "10.01", false},
        {7, "small", true}, {7, "Small", false}, {8, "ab", true}, {8, "abc", false},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
        VividForm *f = vivid_form(&(VividFormField){"x", cases[i].value, &all[cases[i].rule], 1}, 1);
        CHECK(f && vivid_form_valid(f) == cases[i].good && !vivid_form_error(f, "x"));
        CHECK(vivid_form_submit(f) == cases[i].good && !vivid_form_error(f, "x") == cases[i].good);
        vivid_form_free(f);
    }
    CHECK(calls == 4);
    VividForm *f = vivid_form(&(VividFormField){"x", "ab", &all[1], 1}, 1);
    CHECK(!vivid_form_check(f, "x") && wrong(f, "x", "Use at least 3 characters"));
    vivid_form_free(f);
}

static const VividRule needed[] = {{.kind = VV_RULE_REQUIRED}, {VV_RULE_MIN_LENGTH, .limit = 4}};
static const VividRule repeated[] = {{VV_RULE_SAME, .other = "password", .message = "Passwords must match"}};
static const VividFormField fields[] = {{"password", "", needed, 2}, {"again", "", repeated, 1},
    {"note", "hello", NULL, 0}};

static void values(void) {
    VividForm *f = vivid_form(fields, 3);
    CHECK(f);
    if (!f) return;
    CHECK(!strcmp(vivid_form_value(f, "note"), "hello") && !strcmp(vivid_form_value(f, "none"), ""));
    CHECK(!vivid_form_dirty(f, NULL) && !vivid_form_valid(f) && !vivid_form_touched(f, "password"));
    CHECK(vivid_form_set(f, "password", "abc") && !vivid_form_error(f, "password"));
    CHECK(vivid_form_dirty(f, "password") && !vivid_form_dirty(f, "note") && vivid_form_dirty(f, NULL));
    CHECK(!vivid_form_submit(f));
    CHECK(wrong(f, "password", "Use at least 4 characters") && wrong(f, "again", "Passwords must match"));
    vivid_form_set(f, "again", "abcd");
    CHECK(vivid_form_error(f, "again"));
    vivid_form_set(f, "password", "abcd");
    CHECK(!vivid_form_error(f, "password") && !vivid_form_error(f, "again") && vivid_form_submit(f));
    vivid_form_fail(f, "password", "Too common");
    CHECK(wrong(f, "password", "Too common"));
    vivid_form_set(f, "password", vivid_form_value(f, "password"));
    CHECK(!vivid_form_error(f, "password") && !strcmp(vivid_form_value(f, "password"), "abcd"));
    CHECK(!vivid_form_set(f, "none", "x") && !vivid_form_check(f, "none") && !vivid_form_error(f, "none"));
    vivid_form_reset(f);
    CHECK(!vivid_form_dirty(f, NULL) && !vivid_form_error(f, "again") && !vivid_form_touched(f, "password"));

    const VividKey key = vivid_key("password");
    CHECK(!vivid_form_event(f, (VividEvent){.kind = VV_FOCUS, .key = key, .value = 0}) &&
        !vivid_form_error(f, "password"));
    CHECK(vivid_form_event(f, (VividEvent){.kind = VV_CHANGE, .key = key, .text = "ab"}));
    CHECK(!vivid_form_error(f, "password"));
    CHECK(vivid_form_event(f, (VividEvent){.kind = VV_FOCUS, .key = key, .value = 0}) &&
        vivid_form_error(f, "password"));
    CHECK(!vivid_form_event(f, (VividEvent){.kind = VV_PRESS, .key = key}));
    CHECK(!vivid_form_event(f, (VividEvent){.kind = VV_CHANGE, .key = vivid_key("other"), .text = "ab"}));
    vivid_form_free(f);

    CHECK(!vivid_form(&(VividFormField){0}, 1) && !vivid_form(NULL, 1));
    VividForm *none = vivid_form(NULL, 0);
    CHECK(none && vivid_form_submit(none));
    vivid_form_free(none);
    vivid_form_free(NULL);
    CHECK(!vivid_form_submit(NULL) && !vivid_form_event(NULL, (VividEvent){0}));
}

typedef struct { uint64_t version; bool show; unsigned changes; const char *outer, *inner; } State;
static unsigned computed, dropped;
typedef struct { char *text; } Result;
static void compute(void *out, const void *context) {
    computed++;
    Result *r = out;
    CHECK(!r->text);
    r->text = malloc(32);
    snprintf(r->text, 32, "version %llu", (unsigned long long)*(const uint64_t *)context);
}

static void drop(void *out) { dropped++; free(((Result *)out)->text); }

static void view(Vivid *ui, const void *data) {
    State *s = (State *)data;
    if (!s->show) return;
    const Result *r = vivid_memo(ui, vivid_key("slow"), s->version, sizeof(Result),
        compute, &s->version, drop);
    char want[32];
    snprintf(want, sizeof(want), "version %llu", (unsigned long long)s->version);
    CHECK(r && !strcmp(r->text, want));
    s->changes += vivid_watch(ui, vivid_key("seen"), s->version);
    const VividId outer = vivid_node(ui, VV_ROOT, (VividNode){0}),
        inner = vivid_node(ui, outer, (VividNode){0});
    const VividId leaf = vivid_node(ui, inner, (VividNode){0});
    vivid_provide(ui, VV_ROOT, "name", "root");
    vivid_provide(ui, inner, "name", "inner");
    s->outer = vivid_context(ui, outer, "name");
    s->inner = vivid_context(ui, leaf, "name");
    CHECK(!vivid_context(ui, leaf, "other"));
}

static void helpers(void) {
    State s = {.version = 1, .show = true};
    Vivid *ui = vivid_create(&(VividApp){.view = view}, &s);
    for (unsigned i = 0; i < 3; ++i) vivid_frame(ui, 100, 100, 1, i);
    CHECK(computed == 1 && dropped == 0 && s.changes == 1);
    s.version = 2;
    for (unsigned i = 3; i < 6; ++i) vivid_frame(ui, 100, 100, 1, i);
    CHECK(computed == 2 && dropped == 1 && s.changes == 2);
    CHECK(s.outer && !strcmp(s.outer, "root") && s.inner && !strcmp(s.inner, "inner"));
    s.show = false;
    vivid_frame(ui, 100, 100, 1, 7);
    CHECK(dropped == 2);
    s.show = true;
    vivid_frame(ui, 100, 100, 1, 8);
    vivid_destroy(ui);
    CHECK(computed == 3 && dropped == 3);
    CHECK(vivid_hash("ab", 2) != vivid_hash("ac", 2));
}

static bool explain(const char *value, const VividForm *form, void *context, char *message, size_t room) {
    if (!strcmp(value, "short"))
        snprintf(message, room, "%s is %u less than %s", value, *(const unsigned *)context,
            vivid_form_value(form, "other"));
    if (!strcmp(value, "long"))
        for (size_t i = 0; i < room; ++i) message[i] = i ? "\xe2\x82\xac"[(i - 1) % 3] : 0x78;
    return !strcmp(value, "good");
}

static void explained(void) {
    unsigned by = 3;
    const VividRule rule = {VV_RULE_CUSTOM, .check = explain, .context = &by, .message = "Something else"};
    VividForm *f = vivid_form((VividFormField[]){{"name", "good", &rule, 1}, {"other", "8", NULL, 0}}, 2);
    CHECK(vivid_form_check(f, "name") && !vivid_form_error(f, "name"));
    vivid_form_set(f, "name", "short");
    CHECK(!vivid_form_valid(f) && !vivid_form_submit(f) &&
        !strcmp(vivid_form_error(f, "name"), "short is 3 less than 8"));
    vivid_form_set(f, "name", "long");
    CHECK(vivid_form_error(f, "name") && strlen(vivid_form_error(f, "name")) == 253);
    vivid_form_set(f, "name", "bad");
    CHECK(!strcmp(vivid_form_error(f, "name"), "Something else"));
    vivid_form_set(f, "name", "good");
    CHECK(!vivid_form_error(f, "name"));
    vivid_form_free(f);
}

int main(void) {
    rules();
    explained();
    values();
    helpers();
    return REPORT("form");
}
