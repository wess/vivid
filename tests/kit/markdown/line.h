#include "../../../src/kit/markdown/block.h"

static const char *runs_of(const char *text) {
    static char out[1024];
    VvArena arena = {0};
    const VvInline in = vv_mark_inline(&arena, text, strlen(text));
    size_t n = 0;
    uint32_t end = 0;
    bool covers = true;
    for (unsigned i = 0; i < in.run_count; ++i) {
        const VvRun *r = &in.runs[i];
        covers = covers && r->start == end && r->end > r->start;
        end = r->end;
        if (r->flags & VV_IS_SYNTAX) continue;
        static const char names[] = "bishcLn";
        if (r->flags) n += (size_t)snprintf(out + n, sizeof(out) - n, "{");
        for (unsigned k = 0; k < 7; ++k) if (r->flags & (1 << k)) out[n++] = names[k];
        n += (size_t)snprintf(out + n, sizeof(out) - n, r->flags ? ":%.*s}" : "%.*s",
            (int)(r->end - r->start), text + r->start);
    }
    for (unsigned i = 0; i < in.link_count; ++i) {
        const char *target = vv_mark_target(&arena, text, &in.links[i]);
        n += (size_t)snprintf(out + n, sizeof(out) - n, "|%u %s", in.links[i].kind, target);
    }
    out[n] = 0;
    CHECK(covers && end == strlen(text));
    vv_arena_free(&arena);
    return out;
}

static void inline_is(const char *text, const char *expected) {
    const char *got = runs_of(text);
    CHECK(!strcmp(got, expected));
    if (strcmp(got, expected)) fprintf(stderr, "  %s\n  gave %s\n  not  %s\n", text, got, expected);
}

static void inlines(void) {
    static const char *const cases[][2] = {
        {"plain", "plain"},
        {"**bold** *i* _u_ __b__", "{b:bold} {i:i} {i:u} {b:b}"},
        {"***both***", "{bi:both}"},
        {"**bold *and italic***", "{b:bold }{bi:and italic}"},
        {"a ** b *x", "a ** b *x"},
        {"2 * 3 * 4", "2 * 3 * 4"},
        {"snake_case_name", "snake_case_name"},
        {"a==b==c ==h== ~~gone~~ ~a~", "a==b==c {h:h} {s:gone} ~a~"},
        {"`**no**` ``a ` b``", "{c:**no**} {c:a ` b}"},
        {"\\*no\\* \\`x`", "*no* `x`"},
        {"****", "****"},
        {"foo*bar*baz", "foo{i:bar}baz"},
        {"[docs](https://x.dev) now", "{L:docs} now|0 https://x.dev"},
        {"[**b** l](u \"title\")", "{bL:b}{L: l}|0 u"},
        {"[a](<b c>) [a](b(c)d) [a](b", "{L:a} {L:a} [a](b|0 b c|0 b(c)d"},
        {"[x](\\)y)", "{L:x}|0 )y"},
        {"![alt](img.png)", "{L:alt}|1 img.png"},
        {"[[Home]] [[Page|the page]]", "{L:Home} {L:the page}|2 Home|2 Page"},
        {"a [b] c f(x)[0]", "a [b] c f(x)[0]"},
        {"https://a.com/x_(y). (http://b.c/d) www.go.dev,",
        "{L:https://a.com/x_(y)}. ({L:http://b.c/d}) {L:www.go.dev},|0 https://a.com/x_(y)|0 http://b.c/d|3 https://www.go.dev"},
        {"<https://a.b/c> <me@x.org> <div>",
        "{L:https://a.b/c} {L:me@x.org} <div>|0 https://a.b/c|4 mailto:me@x.org"},
        {"a<br>b<br/>", "a{n:<br>}b{n:<br/>}"},
        {"**h\xc3\xa9llo \xe6\x97\xa5**", "{b:h\xc3\xa9llo \xe6\x97\xa5}"},
        {"[a`](b)`", "[a{c:](b)}"},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); ++i) inline_is(cases[i][0], cases[i][1]);
    VvArena arena = {0};
    const VvInline none = vv_mark_inline(&arena, "", 0);
    CHECK(!none.run_count && !none.link_count);
    vv_arena_free(&arena);
}

static VvMarkLine line_of(const char *text) {
    VvMarkScan scan = {.before = 1};
    return vv_mark_line(text, strlen(text), &scan);
}

static void lines(void) {
    CHECK(line_of("").kind == VV_LINE_BLANK && line_of(" \t").kind == VV_LINE_BLANK &&
        line_of(">").kind == VV_LINE_BLANK);
    CHECK(line_of("## A #").kind == VV_LINE_HEADING && line_of("## A #").level == 2 &&
        line_of("## A #").end == 4);
    CHECK(line_of("####### x").kind == VV_LINE_TEXT && line_of("#x").kind == VV_LINE_TEXT &&
        line_of("#").kind == VV_LINE_HEADING);
    CHECK(line_of("* * *").kind == VV_LINE_RULE && line_of("---").kind == VV_LINE_RULE &&
        line_of("--").kind == VV_LINE_TEXT);
    CHECK(line_of("- a").kind == VV_LINE_BULLET && line_of("-a").kind == VV_LINE_TEXT &&
        line_of("+").kind == VV_LINE_BULLET);
    CHECK(line_of("12) a").kind == VV_LINE_ORDERED && line_of("12) a").number == 12 &&
        line_of("12) a").mark == ')');
    CHECK(line_of("1234567890. a").kind == VV_LINE_TEXT && line_of("999999999. a").number == 999999999);
    const VvMarkLine task = line_of("  - [X] done");
    CHECK(task.task && task.checked && task.box == 4 && task.content == 8 && task.indent == 2);
    CHECK(!line_of("- [y] a").task && !line_of("- [x]a").task && line_of("1. [ ] a").task &&
        !line_of("1. [ ] a").checked);
    CHECK(line_of("> > a").quotes == 2 && line_of(">>>a").quotes == 3 && line_of("> > a").content == 4);
    CHECK(line_of("```c").kind == VV_LINE_FENCE && line_of("```c").language == VV_LANGUAGE_C &&
        line_of("``` a`").kind == VV_LINE_TEXT);
    char deep[200];
    memset(deep, '>', sizeof(deep));
    VvMarkScan scan = {.before = 1};
    CHECK(vv_mark_line(deep, sizeof(deep), &scan).quotes == VV_QUOTES);
}
