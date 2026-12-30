static const char *blocks_of(const char *text) {
    static char out[2048];
    VvMarkDoc doc = {0};
    size_t n = 0;
    CHECK(vv_mark_doc(&doc, text, strlen(text), false) && !vv_mark_doc(&doc, text, strlen(text), false));
    for (unsigned i = 0; i < doc.count; ++i) {
        const VvBlock *b = &doc.blocks[i];
        if (i) out[n++] = ' ';
        for (unsigned k = 0; k < b->depth; ++k)
            n += (size_t)snprintf(out + n, sizeof(out) - n, k < b->shared ? "_" : "%c", b->nest[k].mark);
        if (b->task) out[n++] = b->checked ? 'x' : 'o';
        out[n++] = "THCGR"[b->kind];
        if (b->level) out[n++] = (char)('0' + b->level);
        if (b->kind == VV_BLOCK_TABLE) {
            n += (size_t)snprintf(out + n, sizeof(out) - n, "%ux%u", b->rows, b->columns);
            for (unsigned c = 0; c < b->rows * b->columns; ++c)
                n += (size_t)snprintf(out + n, sizeof(out) - n, ",%s", b->cells[c].text);
        } else if (b->prose.bytes) n += (size_t)snprintf(out + n, sizeof(out) - n, "(%s)", b->prose.text);
    }
    out[n] = 0;
    vv_mark_doc_free(&doc);
    return out;
}

static void blocks_are(const char *text, const char *expected) {
    const char *got = blocks_of(text);
    CHECK(!strcmp(got, expected));
    if (strcmp(got, expected)) fprintf(stderr, "  %s\n  gave %s\n  not  %s\n", text, got, expected);
}

static void blocks(void) {
    static const char *const cases[][2] = {
        {"# Title ##\nOne line\ngoes on  \nbroken\\\nagain", "H1(Title) T(One line goes on\nbroken\nagain)"},
        {"a\n\nb\r\n\r\nc", "T(a) T(b) T(c)"},
        {"- a\n- b\n  still\n  - c", "-T(a) -T(b still) _-T(c)"},
        {"1. a\n\n   second\n2. b", ".T(a) _T(second) .T(b)"},
        {"- [x] done\n- [ ] not", "-xT(done) -oT(not)"},
        {"> a\nlazy\n> > b\n\n> c", ">T(a lazy) _>T(b) >T(c)"},
        {"```js\nlet x;\n  y\n```\nafter", "C(let x;\n  y) T(after)"},
        {"~~~~\na\n~~~\n~~~~", "C(a\n~~~)"},
        {"```\nopen", "C(open)"},
        {"1. a\n   ```\n   in\n     x\n   ```", ".T(a) _C(in\n  x)"},
        {"| a | b |\n|:-|-:|\n| 1 \\| 2 | `x` | 3 |\n| 4", "G3x2,a,b,1 | 2,`x`,4,"},
        {"x | y\n- | -\n5 | 6\n\nafter", "G2x2,x,y,5,6 T(after)"},
        {"a | b\nno table", "T(a | b no table)"},
        {"a\n***\nb", "T(a) R T(b)"},
        {"---\ntitle: x\n---\ntext", "T(text)"},
        {"---\nnever closed", "R T(never closed)"},
        {"- # head\n- > q\n-", "-H1(head) ->T(q) -T"},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); ++i) blocks_are(cases[i][0], cases[i][1]);
    VvMarkDoc doc = {0};
    vv_mark_doc(&doc, "", 0, false);
    CHECK(!doc.count);
    vv_mark_doc(&doc, "a\nb", 3, true);
    CHECK(doc.count == 1 && !strcmp(doc.blocks[0].prose.text, "a\nb"));
    vv_mark_doc_free(&doc);
}

static bool same_prose(const VvProse *a, const VvProse *b) {
    return a->bytes == b->bytes && a->line.run_count == b->line.run_count &&
        a->line.link_count == b->line.link_count && (!a->bytes || !memcmp(a->text, b->text, a->bytes));
}

static bool same_doc(const VvMarkDoc *a, const VvMarkDoc *b) {
    if (a->count != b->count || a->cells != b->cells) return false;
    for (unsigned i = 0; i < a->count; ++i) {
        const VvBlock *x = &a->blocks[i], *y = &b->blocks[i];
        if (x->kind != y->kind || x->level != y->level || x->language != y->language ||
                x->depth != y->depth || x->shared != y->shared || x->spaced != y->spaced ||
                x->task != y->task || x->checked != y->checked || x->start != y->start || x->box != y->box ||
                x->rows != y->rows || x->columns != y->columns || !same_prose(&x->prose, &y->prose))
            return false;
        for (unsigned k = 0; k < x->depth; ++k)
            if (x->nest[k].mark != y->nest[k].mark || x->nest[k].number != y->nest[k].number ||
                    x->nest[k].width != y->nest[k].width) return false;
        for (unsigned c = 0; x->kind == VV_BLOCK_TABLE && c < x->rows * x->columns; ++c)
            if (!same_prose(&x->cells[c], &y->cells[c])) return false;
    }
    return true;
}

static void growing(void) {
    static const char *const bits[] = {"- ", "1. ", "> ", "\n", "\n\n", "  ", "text ", "```", "| a | b |\n",
        "|---|:-:|\n", "a|b\n", "-|-\n", "---\n", "# ", "**", "`", "[x] ", "\\", "\r\n", "\t",
        "[a](b)", "\xe6\x97\xa5"};
    unsigned seed = 7, wrong = 0;
    for (int round = 0; round < 200; ++round) {
        VvMarkDoc part = {0};
        char text[2048];
        size_t n = 0;
        for (int step = 0; step < 60; ++step) {
            seed = seed * 1103515245u + 12345u;
            const char *b = bits[(seed >> 16) % (sizeof(bits) / sizeof(*bits))];
            const size_t bytes = strlen(b), at = round % 2 ? n : (seed >> 8) % (n + 1);
            memmove(text + at + bytes, text + at, n - at);
            memcpy(text + at, b, bytes);
            n += bytes;
            VvMarkDoc whole = {0};
            vv_mark_doc(&part, text, n, round % 3 == 0);
            vv_mark_doc(&whole, text, n, round % 3 == 0);
            wrong += !same_doc(&part, &whole);
            vv_mark_doc_free(&whole);
        }
        vv_mark_doc_free(&part);
    }
    CHECK(!wrong);
    static const char deep[] = "> a\n\n>>>>>>>>>>>>>>>>>>>> b";
    VvMarkDoc whole = {0};
    vv_mark_doc(&whole, deep, sizeof(deep) - 1, false);
    CHECK(whole.count == 2 && whole.blocks[1].depth == VV_NEST &&
        !strcmp(whole.blocks[1].prose.text, ">>>> b"));
    vv_mark_doc(&whole, "> a\n>>>>>>>>>>>>>>>>>>>> b", 26, false);
    CHECK(whole.count == 2 && whole.blocks[1].depth == VV_NEST &&
        !strcmp(whole.blocks[1].prose.text, ">>>> b"));
    vv_mark_doc_free(&whole);
    VvMarkDoc doc = {0};
    char *text = malloc(200000);
    size_t n = 0;
    while (n < 190000) n += (size_t)snprintf(text + n, 64, "Some *words* here.\n\n- item\n\n");
    vv_mark_doc(&doc, text, n, false);
    const unsigned all = doc.parsed;
    memcpy(text + n, "more", 5);
    vv_mark_doc(&doc, text, n + 4, false);
    CHECK(all > 10000 && doc.parsed < 8);
    vv_mark_doc_free(&doc);
    free(text);
}

/* A careless parser takes far longer than a minute for these. */
static void hostile(void) {
    static const char *const bits[] = {"*", "**a", "*a_", "[", "[](", "![", "[[", "[a](b ", "`", "`a``b", "<",
        "http://", "_a*", "~~a==", "\\", ">", "> ", "- ", "-\n", "1. ", "|", "|\n", "```\n", "a\n", "- a\n  ",
        "> - ", "|a|\n|-|\n", "\t- ", "    "};
    enum { BYTES = 1 << 20 };
    char *text = malloc(BYTES);
    const clock_t start = clock();
    for (size_t i = 0; i < sizeof(bits) / sizeof(*bits); ++i) {
        const size_t bytes = strlen(bits[i]);
        for (size_t k = 0; k < BYTES; ++k) text[k] = bits[i][k % bytes];
        VvMarkDoc doc = {0};
        CHECK(vv_mark_doc(&doc, text, BYTES, false));
        for (unsigned k = 0; k < doc.count; ++k) if (doc.blocks[k].depth > VV_NEST) CHECK(false);
        vv_mark_doc_free(&doc);
    }
    CHECK((clock() - start) / CLOCKS_PER_SEC < 60);
    free(text);
}
