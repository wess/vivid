#include "../../../src/kit/code/highlight.h"
#include "../../../src/kit/code/store.h"

static void agree(const VividCodeLines *kept) {
    VividCodeLines *fresh = vivid_code_lines();
    CHECK(vivid_code_lines_set(fresh, kept->language, kept->text, kept->bytes) &&
        fresh->count == kept->count);
    for (size_t i = 0; i < kept->count; ++i)
        CHECK(kept->lines[i].start == fresh->lines[i].start &&
            vv_same_scan(&kept->lines[i].state, &fresh->lines[i].state));
    vivid_code_lines_free(fresh);
}

static bool store_c(VividCodeLines *l, const char *text) {
    return vivid_code_lines_set(l, VV_LANGUAGE_C, text, strlen(text));
}

static void store(void) {
    VividCodeToken tokens[32];
    VividCodeLines *l = vivid_code_lines();
    size_t bytes = 9;
    CHECK(vivid_code_lines_count(l) == 1 && *vivid_code_lines_at(l, 0, &bytes) == 0 && !bytes &&
        !vivid_code_lines_at(l, 1, &bytes));
    CHECK(store_c(l, "int a;\r\n/* b\nc */ int d;\nint e;") && l->count == 4 && l->scanned == 4);
    CHECK(!strncmp(vivid_code_lines_at(l, 0, &bytes), "int a;", 6) && bytes == 6);
    CHECK(vivid_code_lines_tokens(l, 2, tokens, 32) == 4 && tokens[0].kind == VV_TOKEN_COMMENT &&
        tokens[0].end == 4 && tokens[1].kind == VV_TOKEN_TYPE);
    CHECK(vivid_code_lines_tokens(l, 2, tokens, 1) == 1 && !vivid_code_lines_tokens(l, 9, tokens, 32) &&
        !vivid_code_lines_tokens(l, 2, NULL, 32));
    CHECK(store_c(l, "int a;\r\n/* b\nc */ int d;\nint e;") && !l->scanned);
    CHECK(store_c(l, "int a;\r\n/* b\nc */ long d;\nint e;") && l->scanned == 1);
    CHECK(store_c(l, "int a;\r\n/* b\n\n\nc */ long d;\nint e;") && l->count == 6 && l->scanned <= 3);
    agree(l);
    CHECK(store_c(l, "int a;\r\n// b\n\n\nc */ long d;\nint e;") && l->scanned == 4);
    agree(l);
    CHECK(store_c(l, "") && l->count == 1 && store_c(l, "\n") && l->count == 2);
    CHECK(!vivid_code_lines_set(l, VV_LANGUAGE_C, "x", (size_t)VV_STORE_MOST + 1) &&
        !vivid_code_lines_set(l, VV_LANGUAGE_C, NULL, 2) && l->count == 2);
    CHECK(vivid_code_lines_set(l, (VividLanguage)99, "int", 3) && !vivid_code_lines_tokens(l, 0, tokens, 32));

    static const char *const pieces[] = {"/*", "*/", "\n", "\"", "int x;", "`", "'''", "```\n", "\\\n", "{", "<<E\n", "E\n"};
    static const VividLanguage languages[] = {VV_LANGUAGE_C, VV_LANGUAGE_JAVASCRIPT, VV_LANGUAGE_PYTHON,
        VV_LANGUAGE_MARKDOWN, VV_LANGUAGE_SHELL};
    for (unsigned k = 0; k < 5; ++k) {
        char text[4096] = "";
        size_t used = 0, scanned = 0;
        unsigned seed = 7 + k;
        for (int i = 0; i < 600; ++i) {
            seed = seed * 1103515245u + 12345u;
            const char *piece = pieces[(seed >> 16) % 12];
            const size_t at = used ? (seed >> 8) % (used + 1) : 0, size = strlen(piece),
                gone = i % 3 ? 0 : (used - at < 5 ? used - at : 5);
            if (used - gone + size >= sizeof(text)) break;
            memmove(text + at + size, text + at + gone, used - at - gone + 1);
            memcpy(text + at, piece, size);
            used += size - gone;
            CHECK(vivid_code_lines_set(l, languages[k], text, used));
            scanned += l->scanned;
            if (i % 10 == 0) agree(l);
        }
        agree(l);
        CHECK(l->count > 60 && scanned < 600 * 8);
    }
    vivid_code_lines_free(l);
    vivid_code_lines_free(NULL);

    static const char line[] = "a `b` ${c} \"d\" /* e */ r#\"f\"# <<G # - > ``` ''' {}";
    unsigned seed = 3;
    for (int i = 0; i < 20000; ++i) {
        VividCodeState state;
        for (size_t j = 0; j < sizeof(state); ++j) {
            seed = seed * 1103515245u + 12345u;
            ((unsigned char *)&state)[j] = (unsigned char)(seed >> 16);
        }
        const size_t count = vivid_code_scan((VividLanguage)(i % (VV_LANGUAGES + 2)), line,
            sizeof(line) - 1 - (size_t)i % 20, &state, tokens, 32);
        CHECK(count <= 32);
        for (size_t j = 0; j < count; ++j)
            CHECK(tokens[j].start < tokens[j].end && tokens[j].end < sizeof(line) &&
                tokens[j].kind < VV_TOKENS);
    }
    CHECK(vivid_code_scan(VV_LANGUAGE_C, "int", 3, NULL, tokens, 32) == 1 &&
        !vivid_code_scan(VV_LANGUAGE_C, NULL, 3, NULL, tokens, 32));
}

static void coded(Vivid *ui, const void *data) {
    const VividCodeLines *l = data;
    char long_text[2000];
    for (size_t i = 0; i < sizeof(long_text); ++i) long_text[i] = "int a = 1;\n"[i % 11];
    long_text[sizeof(long_text) - 1] = 0;
    Column(.width = 500) {
        Code("return 1;", .key = "inline", .language = VV_LANGUAGE_C);
        Code("return 1;", .key = "plain");
        Code("int a;\n/* b\nc */", .key = "block", .block = true, .language = VV_LANGUAGE_C, .color = VV_RED);
        Code("", .key = "empty", .block = true, .language = VV_LANGUAGE_C);
        Code(long_text, .key = "long", .block = true, .wrap = true, .language = VV_LANGUAGE_C);
    }
    size_t count, all;
    const VividColor word = vivid_token_color(ui, VV_TOKEN_KEYWORD);
    const VividSpan *spans = vivid_code_lines_spans(ui, l, 1, &count);
    CHECK(count == 1 && spans[0].start == 0 && spans[0].end == 6 &&
        !memcmp(&spans[0].ink, &word, sizeof(word)));
    CHECK(!vivid_code_lines_spans(ui, l, 7, &count) && !count);
    spans = vivid_code_lines_spans(ui, l, 2, &all);
    CHECK(all == 400 && spans[399].start == 798);
    CHECK(vivid_code_spans(ui, VV_LANGUAGE_C, "return", 6, &count) && count == 1 &&
        !vivid_code_spans(ui, (VividLanguage)77, "return", 6, &count));
}

static size_t spanned(const Vivid *ui, const char *key) {
    const VividId top = vv_lookup(ui, vivid_key(key));
    size_t count = 0;
    for (VividId id = top; top && id <= ui->count &&
            (id == top || ui->nodes[id].depth > ui->nodes[top].depth); ++id)
        count += ui->nodes[id].desc.span_count;
    return count;
}

static void legible(Vivid *ui) {
    static const char *const names[] = {"light", "dark", "catppuccin", "nord", "tokyonight", "gruvbox",
        "dracula", "solarizedlight"};
    for (unsigned i = 0; i < 8; ++i) {
        VividTheme theme = i ? vivid_theme_dark() : vivid_theme_light();
        CHECK(i < 2 || vivid_theme_preset(names[i], &theme));
        vivid_theme_use(ui, &theme, &theme);
        vivid_frame(ui, 600, 900, 1, 2 + i);
        static const char *const blocks[] = {"inline", "block"};
        for (unsigned b = 0; b < 2; ++b) {
            const VividColor fill = ui->nodes[vv_lookup(ui, vivid_key(blocks[b]))].desc.fill;
            for (int k = 0; k < VV_TOKENS; ++k) {
                const float contrast = vivid_contrast(vivid_token_color(ui, (VividToken)k), fill);
                if (contrast < 4.49f)
                    fprintf(stderr, "%s: token %d on the %s box is %.2f\n", names[i], k, blocks[b], contrast);
                CHECK(contrast >= 4.49f);
            }
        }
    }
}

static void colored(void) {
    char text[900] = "int a;\nreturn;\n";
    for (int i = 0; i < 400; ++i) memcpy(text + 15 + i * 2, "1 ", 3);
    VividCodeLines *l = vivid_code_lines();
    CHECK(vivid_code_lines_set(l, VV_LANGUAGE_C, text, strlen(text)));
    Vivid *ui = vivid_create(&(VividApp){.view = coded}, l);
    vivid_frame(ui, 600, 900, 1, 1);
    CHECK(spanned(ui, "inline") == 2 && !spanned(ui, "plain") && spanned(ui, "block") >= 3 &&
        !spanned(ui, "empty") && spanned(ui, "long") > 300);
    legible(ui);
    vivid_destroy(ui);
    vivid_code_lines_free(l);
}
