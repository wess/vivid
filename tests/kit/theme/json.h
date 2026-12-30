static VvJson reader(const char *text) {
    VvJson j;
    vv_json_open(&j, text, strlen(text));
    return j;
}

static const char *mistake(const char *text, size_t bytes) {
    static char out[200];
    VvJson j;
    vv_json_open(&j, text, bytes);
    unsigned limit = 100000;
    while (vv_json_next(&j) != VV_JSON_END && j.kind != VV_JSON_ERROR && --limit) {}
    CHECK(limit);
    vv_json_explain(&j, out, sizeof(out));
    return out;
}
#define GOOD(text) CHECK(!*mistake(text, strlen(text)))
#define BAD(text, message) CHECK(!strcmp(mistake(text, strlen(text)), message))

static void grammar(void) {
    GOOD("{}");
    GOOD(" [ ] ");
    GOOD("\xef\xbb\xbf{\"a\": [1, -2.5e3, true, false, null, \"x\"], \"b\": {\"c\": {}}}");
    GOOD("\"\\u00e9 \\ud83d\\ude00 \\\"\\\\\\/\\b\\f\\n\\r\\t\"");
    GOOD("0");
    GOOD("-0.0E+1");
    GOOD("\"\xc3\xa9\"");
    BAD("", "Line 1, column 1: The text ends too early.");
    BAD("{\"a\": 1,}", "Line 1, column 9: Expected a key in quotes.");
    BAD("[1, 2,]", "Line 1, column 7: Expected a value.");
    BAD("{\n  \"a\": 1\n  \"b\": 2\n}", "Line 3, column 3: Expected ',' or '}'.");
    BAD("{\r\n\"\xc3\xa9\" 1}", "Line 2, column 5: Expected ':'.");
    BAD("[1 2]", "Line 1, column 4: Expected ',' or ']'.");
    BAD("[1}", "Line 1, column 3: Expected ',' or ']'.");
    BAD("{} {}", "Line 1, column 4: Expected the end of the text.");
    BAD("[01]", "Line 1, column 2: A number can't begin with zero.");
    BAD("[-]", "Line 1, column 3: Expected a digit."); BAD("[1.]", "Line 1, column 4: Expected a digit.");
    BAD("[1e]", "Line 1, column 4: Expected a digit.");
    BAD("[1e999]", "Line 1, column 2: The number is out of range.");
    BAD("[+1]", "Line 1, column 2: Expected a value."); BAD("[.5]", "Line 1, column 2: Expected a value.");
    BAD("[nul]", "Line 1, column 2: Expected a value."); BAD("[NaN]", "Line 1, column 2: Expected a value.");
    BAD("tru", "Line 1, column 1: Expected a value.");
    BAD("\"abc", "Line 1, column 5: The text ends too early.");
    BAD("\"a\\", "Line 1, column 4: The text ends too early.");
    BAD("\"\\x\"", "Line 1, column 2: Unknown escape.");
    BAD("\"\\u12g4\"", "Line 1, column 2: Bad \\u escape.");
    BAD("\"\\ud83d\"", "Line 1, column 2: Bad \\u escape.");
    BAD("\"\\ud83d\\u0041\"", "Line 1, column 2: Bad \\u escape.");
    BAD("\"\\udc00\"", "Line 1, column 2: Bad \\u escape.");
    BAD("\"\\ud83d\\ud", "Line 1, column 2: Bad \\u escape.");
    BAD("\"a\tb\"", "Line 1, column 3: Line breaks and control characters need an escape.");
    static const char *const broken[] = {"\"\xff\"", "\"\xc0\x80\"", "\"\xed\xa0\x80\"",
        "\"\xf4\x90\x80\x80\"", "\"\xe0\x9f\xbf\"", "\"\xc3\""};
    for (unsigned i = 0; i < 6; ++i) BAD(broken[i], "Line 1, column 2: The text isn't valid UTF-8.");
    CHECK(*mistake("[1\0]", 4) && *mistake("\"a\0b\"", 5) && *mistake("nul", 3) && *mistake(NULL, 5));
    char deep[200];
    memset(deep, '[', sizeof(deep));
    CHECK(!strcmp(mistake(deep, sizeof(deep)), "Line 1, column 65: Too many nested values."));
    memset(deep + VV_JSON_DEPTH, ']', VV_JSON_DEPTH);
    CHECK(!*mistake(deep, VV_JSON_DEPTH * 2));
    const char *text = "{\"a\\u00e9\": [1.5e3, \"\\ud83d\\ude00\xc3\xa9\", {\"b\": null}], \"c\": true}";
    for (size_t n = 0; n < strlen(text); ++n) {
        char *cut = malloc(n + 1);
        memcpy(cut, text, n);
        cut = realloc(cut, n ? n : 1);
        CHECK(*mistake(cut, n));
        free(cut);
    }
}

static void values(void) {
    VvJson j =
        reader("{\"n\\u0061me\": \"\\ud83d\\ude00 \\\"hi\\\" \\u0000\", \"skip\": [1, {\"x\": []}], \"big\": 9223372036854775807}");
    char out[32];
    size_t n = 0;
    CHECK(vv_json_next(&j) == VV_JSON_OBJECT && vv_json_next(&j) == VV_JSON_KEY && vv_json_is(&j, "name"));
    CHECK(!vv_json_is(&j, "nam") && !vv_json_is(&j, "names") && !vv_json_is(&j, ""));
    CHECK(vv_json_next(&j) == VV_JSON_STRING && vv_json_text(&j, out, sizeof(out)) == 11 &&
        !strcmp(out, "\xf0\x9f\x98\x80 \"hi\" "));
    CHECK(vv_json_text(&j, out, 4) == 11 && !*out && vv_json_text(&j, out, 6) == 11 &&
        !strcmp(out, "\xf0\x9f\x98\x80 "));
    CHECK(vv_json_text(&j, NULL, 0) == 11);
    char *copy = vv_json_copy(&j, &n);
    CHECK(copy && n == 11 && copy[10] == 0);
    free(copy);
    CHECK(vv_json_next(&j) == VV_JSON_KEY && vv_json_is(&j, "skip") && vv_json_skip(&j) &&
        j.kind == VV_JSON_CLOSE);
    int64_t whole = 0;
    CHECK(vv_json_next(&j) == VV_JSON_KEY && vv_json_next(&j) == VV_JSON_NUMBER &&
        vv_json_integer(&j, &whole) && whole == INT64_MAX);
    CHECK(vv_json_next(&j) == VV_JSON_CLOSE && vv_json_next(&j) == VV_JSON_END &&
        vv_json_next(&j) == VV_JSON_END);

    static const struct { const char *text; double value; } numbers[] = {
        {"0", 0}, {"-0", 0}, {"12", 12}, {"0.1", 0.1}, {"-2.5e-3", -2.5e-3}, {"1E2", 100}, {"100000", 100000},
        {"0.000001", 1e-6}, {"123456789012345678901234567890", 1.2345678901234568e29},
        {"3.141592653589793238462643383279502884197169399375105", 3.141592653589793},
        {"1000000000000000000000000000000000000000000000000000", 1e51}, {"1e-400", 0}, {"5e-324", 5e-324},
        {"1.7976931348623157e308", 1.7976931348623157e308},
        {"0.00000000000000000000000000000000000000000000000123", 1.23e-48},
    };
    static const char *const places[] = {"C", "de_DE.UTF-8", "fr_FR.UTF-8"};
    for (unsigned p = 0; p < 3; ++p) {
        setlocale(LC_ALL, places[p]);
        for (unsigned i = 0; i < sizeof(numbers) / sizeof(*numbers); ++i) {
            j = reader(numbers[i].text);
            CHECK(vv_json_next(&j) == VV_JSON_NUMBER && j.number == numbers[i].value);
        }
        VvJsonOut to = {.out = out, .room = sizeof(out)};
        vv_json_put_number(&to, -1.55f);
        CHECK(!strcmp(out, "-1.55"));
        VividColor c;
        CHECK(vivid_css("rgb(10%, 0.5, 255 / 50.5%)", &c) && fabsf(c.r - 0.1f) < 1e-6f &&
            fabsf(c.g - 0.5f / 255) < 1e-6f && fabsf(c.a - 0.505f) < 1e-6f);
    }
    setlocale(LC_ALL, "C");
    static const char *const uneven[] = {"1.0", "1e2", "9223372036854775808", "-9223372036854775809"};
    for (unsigned i = 0; i < 4; ++i) {
        j = reader(uneven[i]);
        vv_json_next(&j);
        CHECK(!vv_json_integer(&j, &whole));
    }
    j = reader("-9223372036854775808");
    vv_json_next(&j);
    CHECK(vv_json_integer(&j, &whole) && whole == INT64_MIN);

    VvJsonOut to = {.out = out, .room = 12};
    vv_json_quote(&to, "a\"\\\n\x01\xc3\xa9", 7);
    CHECK(to.used == 17 && strlen(out) == 11 && !strcmp(out, "\"a\\\"\\\\\\n\\u0"));
}
