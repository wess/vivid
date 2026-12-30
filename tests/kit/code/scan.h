#include "src/kit/code/highlight.h"
#include "src/kit/code/code.h"

static int kind_of(VividLanguage language, const char *text, const char *word) {
    unsigned count;
    VvToken *tokens = vv_code_scan(language, text, strlen(text), &count);
    int kind = -1;
    size_t at = 0;
    for (unsigned i = 0; i < count; ++i) {
        CHECK(tokens[i].start >= at && tokens[i].end > tokens[i].start && tokens[i].end <= strlen(text));
        at = tokens[i].end;
        if (kind < 0 && at - tokens[i].start == strlen(word) &&
                !memcmp(text + tokens[i].start, word, strlen(word)))
            kind = tokens[i].kind;
    }
    free(tokens);
    return kind;
}
#define KIND(language, text, word, kind) CHECK(kind_of(VV_LANGUAGE_##language, text, word) == VV_TOKEN_##kind)

static void languages(void) {
    KIND(RUST, "let x = 10.5e3;", "let", KEYWORD);
    KIND(RUST, "let x = 10.5e3;", "10.5e3", NUMBER);
    KIND(RUST, "let n = 0xff_u8;", "0xff_u8", NUMBER);
    KIND(RUST, "let s = \"hi \\\" there\";", "\"hi \\\" there\"", STRING);
    KIND(RUST, "let v: Vec<u8>;", "Vec", TYPE);
    KIND(RUST, "println!(\"x\")", "println!", FUNCTION);
    KIND(RUST, "a + b // sum", "// sum", COMMENT);
    KIND(RUST, "/* a /* b */ c */ let", "/* a /* b */ c */", COMMENT);
    KIND(RUST, "r#\"a \"b\" c\"# + 1", "r#\"a \"b\" c\"#", STRING);
    KIND(RUST, "fn f<'a>(c: char) { 'x' }", "'a", TYPE);
    KIND(RUST, "fn f<'a>(c: char) { 'x' }", "'x'", STRING);
    KIND(RUST, "let caf\xc3\xa9 = 1;", "caf\xc3\xa9", NAME);
    KIND(RUST, "let s = \"open\nlet y", "let", KEYWORD);
    KIND(SQL, "select * FROM users", "FROM", KEYWORD);
    KIND(SQL, "id INT PRIMARY KEY", "INT", TYPE);
    KIND(SQL, "name = 'it''s' -- note", "'it''s'", STRING);
    KIND(SQL, "name = 'it''s' -- note", "-- note", COMMENT);
    KIND(SQL, "/* a /* b */ tail", "tail", NAME);
    KIND(JSON, "{\"key\": [1.5, true, \"value\"]}", "\"key\"", PROPERTY);
    KIND(JSON, "{\"key\": [1.5, true, \"value\"]}", "\"value\"", STRING);
    KIND(JSON, "{\"key\": [1.5, true, \"value\"]}", "true", KEYWORD);
    KIND(TOML, "[a.b]\nname = \"x\" # crate", "[a.b]", TYPE);
    KIND(TOML, "[a.b]\nname = \"x\" # crate", "name", PROPERTY);
    KIND(TOML, "at = 2026-01-02T03:04:05Z", "2026-01-02T03:04:05Z", NUMBER);
    KIND(PYTHON, "@app\ndef run(): return f\"x\"  # go", "@app", PROPERTY);
    KIND(PYTHON, "@app\ndef run(): return f\"x\"  # go", "f\"x\"", STRING);
    KIND(PYTHON, "a = \"\"\"one\ntwo\"\"\" if b", "two\"\"\"", STRING);
    KIND(JAVASCRIPT, "a = `x ${ {b: 1} } y`; let", "let", KEYWORD);
    KIND(JAVASCRIPT, "a = `x ${ {b: 1} } y`; let", " y`", STRING);
    KIND(JAVASCRIPT, "const r = /a\"[/]/g; f(a / b / c)", "/a\"[/]/g", STRING);
    KIND(JAVASCRIPT, "x.delete(1)", "delete", FUNCTION);
    KIND(TYPESCRIPT, "let n: number = 5;", "number", TYPE);
    KIND(GO, "s := `a \\` + 1", "`a \\`", STRING);
    KIND(GO, "var n int64", "int64", TYPE);
    KIND(C, "#include <stdio.h>\nstatic int n;", "<stdio.h>", STRING);
    KIND(C, "#include <stdio.h>\nstatic int n;", "static", KEYWORD);
    KIND(C, "char *s = \"a\\\nb\"; int", "b\"", STRING);
    KIND(YAML, "a: yes # note", "a", PROPERTY);
    KIND(YAML, "a: yes # note", "yes", KEYWORD);
    KIND(YAML, "a: |\n  b: c\nd: 1", "b: c", STRING);
    KIND(YAML, "a: |\n  b: c\nd: 1", "d", PROPERTY);
    KIND(SHELL, "cat <<END\n$x\nEND\nls", "$x", STRING);
    KIND(SHELL, "cat <<END\n$x\nEND\nls", "ls", FUNCTION);
    KIND(SHELL, "echo \"$HOME\"", "$HOME", PROPERTY);
    KIND(MARKDOWN, "# Title", "# Title", KEYWORD);
    KIND(MARKDOWN, "- item with `code` span", "`code`", STRING);
    KIND(MARKDOWN, "```rust\nlet x\n```\nlet", "let", KEYWORD);
    CHECK(kind_of(VV_LANGUAGE_MARKDOWN, "just a ` tick", "`") == -1);
    CHECK(kind_of(VV_LANGUAGE_NONE, "let", "let") == -1);
    CHECK(vivid_language("Rust") == VV_LANGUAGE_RUST && vivid_language("src/main.rs") == VV_LANGUAGE_RUST);
    CHECK(vivid_language("a.b/c.yml") == VV_LANGUAGE_YAML && vivid_language("zsh") == VV_LANGUAGE_SHELL);
    CHECK(!vivid_language(NULL) && !vivid_language("") && !vivid_language("rust.") &&
        !vivid_language("nothing"));
    CHECK(!strcmp(vivid_language_name(VV_LANGUAGE_C), "C") && !strcmp(vivid_language_name((VividLanguage)99),
        "Plain text"));
    CHECK(!strcmp(vv_comment_prefix(VV_LANGUAGE_SQL), "--") && !vv_comment_prefix(VV_LANGUAGE_JSON));
}

static void tables(void) {
    const VvWords *all[] = {&vv_words_rust, &vv_words_sql, &vv_words_python, &vv_words_javascript,
        &vv_words_typescript, &vv_words_go, &vv_words_c, &vv_words_shell};
    for (size_t i = 0; i < sizeof(all) / sizeof(*all); ++i) {
        for (unsigned k = 1; k < all[i]->keyword_count; ++k)
            CHECK(strcmp(all[i]->keywords[k - 1], all[i]->keywords[k]) < 0);
        for (unsigned k = 1; k < all[i]->type_count; ++k)
            CHECK(strcmp(all[i]->types[k - 1], all[i]->types[k]) < 0);
    }
    static const char *const words[] = {"no", "off"};
    CHECK(vv_word_in(words, 2, "no", 2, false) && vv_word_in(words, 2, "Off", 3, true) &&
        !vv_word_in(words, 2, "no\0x", 4, false));
    unsigned count = 0;
    free(vv_code_scan(VV_LANGUAGE_YAML, "no\0", 3, &count));
    CHECK(count < 4);
}

static void incremental(void) {
    static const char *const bits[] = {"/*", "*/", "\"", "`", "${", "}", "\n", "a", "'", "```rust\n", "> ", "EOF\n", "<<EOF", "\"\"\"", " ", "|\n", "  x: ", "---\n"};
    enum { BITS = sizeof(bits) / sizeof(*bits) };
    unsigned wrong = 0;
    srand(7);
    for (int l = 1; l < VV_LANGUAGES * 6; ++l) {
        const VividLanguage language = (VividLanguage)(l % VV_LANGUAGES);
        VividEditor *e = vivid_editor((VividEditorOptions){.multiline = true});
        VvStates s = {0};
        for (int step = 0; step < 80; ++step) {
            for (int edits = rand() % 20; edits >= 0; --edits) {
                char text[32];
                snprintf(text, sizeof(text), "%s%s", bits[rand() % BITS], bits[rand() % BITS]);
                const size_t bytes = vivid_editor_length(e), at = (size_t)rand() % (bytes + 1),
                    to = at + (size_t)rand() % 6;
                vivid_editor_replace(e, at, to < bytes && rand() % 3 == 0 ? to : at, text);
            }
            if (rand() % 4 == 0) vivid_editor_undo(e);
            while (vv_states_run(&s, e, language, rand() % 2 ? 100 : 1 << 20) && rand() % 4) {}
            if (s.from < s.lines) continue;
            VvScan state = {0};
            for (size_t i = 0; i < vivid_editor_lines(e); ++i) {
                const VvScan kept = vv_states_at(&s, i);
                if (language && !vv_same_scan(&kept, &state)) { wrong++; break; }
                const size_t start = vivid_editor_line_start(e, i);
                VvSource line = {.text = vivid_editor_text(e) + start,
                    .bytes = vivid_editor_line_end(e, i) - start};
                vv_scan_line(language, &line, &state);
            }
        }
        vv_states_free(&s);
        vivid_editor_free(e);
    }
    CHECK(wrong == 0);
}
