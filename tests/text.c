#include "check.h"
#include "../src/internal.h"

static void view(Vivid *ui, const void *state) { (void)ui; (void)state; }

static uint32_t seed = 0x2545f491;
static unsigned roll(unsigned limit) {
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return limit ? seed % limit : 0;
}

static size_t invent(char *out, size_t room) {
    static const char *const parts[] = {"word", " ", "  ", "\n", "\t", "a", "-", "long\xe2\x80\x91word",
        "\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d", "\xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7",
        "\xe4\xb8\x96\xe7\x95\x8c", "\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x9a\x80", "e\xcc\x81\xcc\xa7",
        "\xe0\xa4\xa8\xe0\xa4\xae\xe0\xa4\xb8\xe0\xa5\x8d\xe0\xa4\xa4\xe0\xa5\x87",
        "\xf0\x9f\x87\xb3\xf0\x9f\x87\xb1", "\xe2\x80\x8f", "\xe2\x80\xae", "\xe2\x80\x8b", "\xff", "\xc3",
        "\xe2\x82", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\x01", "123", "(", ")", "fi", "\r\n",
        "\xc2\xa0", "\xef\xbf\xbd"};
    size_t n = 0;
    for (unsigned i = roll(24); i--;) {
        const char *part = parts[roll(sizeof(parts) / sizeof(*parts))];
        const size_t size = strlen(part);
        if (n + size + 1 >= room) break;
        memcpy(out + n, part, size);
        n += size;
    }
    out[n] = 0;
    return n;
}

static void noise(Vivid *ui, unsigned rounds) {
    char text[512];
    for (unsigned i = 0; i < rounds; ++i) {
        const size_t bytes = invent(text, sizeof(text));
        VividSpan spans[3];
        for (unsigned k = 0; k < 3; ++k)
            spans[k] = (VividSpan){.start = roll((unsigned)bytes + 3), .end = roll((unsigned)bytes + 9),
                .weight = roll(2) ? 700 : 0, .underline = roll(2)};
        const float width = roll(5) ? (float)roll(300) : (float)roll(3);
        const VividText t = {.text = text, .size = 8 + (float)roll(20), .wrap = roll(3) != 0,
            .ellipsis = roll(2), .max_lines = roll(4), .spans = spans, .span_count = roll(4),
            .align = (VividTextAlign)roll(3)};
        const VividSize size = vivid_measure(ui, &t, width);
        if (!isfinite(size.w) || !isfinite(size.h) || size.w < 0 || size.h < 0) { CHECK(!"size"); return; }
        VvText *laid = vv_text(ui, &t);
        vv_text_wrap(ui, laid, width > 0 ? width : -1);
        size_t last = 0;
        for (unsigned l = 0; l < laid->count; ++l) {
            const VvLine *line = &laid->lines[l];
            if (line->start < last || line->end < line->start || line->end > bytes ||
                    line->first > line->last || line->last > line->shape->count) {
                CHECK(!"line");
                return;
            }
            last = line->end;
        }
        const size_t at = vivid_text_index(ui, &t, width, (VividPoint){(float)roll(400) - 50,
            (float)roll(200) - 50});
        const VividRect caret = vivid_text_caret(ui, &t, width, roll((unsigned)bytes + 2));
        if (at > bytes || !isfinite(caret.x) || !isfinite(caret.y)) { CHECK(!"caret"); return; }
        if (!(i % 64)) vivid_frame(ui, 100, 100, roll(2) ? 2.0f : 1.0f, i);
    }
    CHECK(true);
}

static const VvLine *cut(Vivid *ui, const char *text, float width) {
    const VividText t = {.text = text, .size = 16, .ellipsis = true};
    VvText *laid = vv_text(ui, &t);
    vv_text_wrap(ui, laid, width);
    return laid && laid->count == 1 ? laid->lines : NULL;
}

static void directions(Vivid *ui) {
    static const char hebrew[] =
        "\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d \xd7\xa2\xd7\x95\xd7\x9c\xd7\x9d \xd7\x96\xd7\x94 \xd7\x9e\xd7\xa9\xd7\xa4\xd7\x98 \xd7\x90\xd7\xa8\xd7\x95\xd7\x9a";
    static const char both[] =
        "Hello \xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d \xd7\xa2\xd7\x95\xd7\x9c\xd7\x9d and more words";
    const VvLine *line = cut(ui, hebrew, 90);
    CHECK(line && line->cut && line->start == 0 && line->end < sizeof(hebrew) - 1 && line->width <= 90.01f);
    CHECK(line && line->lead > 0);
    if (line) {
        const float start = vv_line_offset(ui, line, 0), end = vv_line_offset(ui, line, line->end);
        CHECK(start > end && fabsf(end - line->lead / ui->scale) < 0.01f);
    }
    line = cut(ui, both, 120);
    CHECK(line && line->cut && line->start == 0 && line->lead == 0 && line->width <= 120.01f);
    CHECK(line && vv_line_offset(ui, line, 0) == 0);
    line = cut(ui, "Plain words in a row", 80);
    CHECK(line && line->cut && line->lead == 0 && line->width <= 80.01f && line->end < 20);
    line = cut(ui, hebrew, 1);
    CHECK(line && line->cut && line->end == 0);
    line = cut(ui, "\xe2\x80\x8b" "123\xe2\x80\x8f\xe2\x80\x8f" "123", 58);
    CHECK(line && line->end >= line->start);
    bool backwards = false;
    for (unsigned i = 1; line && i < line->shape->count; ++i)
        backwards |= line->shape->glyphs[i].cluster < line->shape->glyphs[i - 1].cluster;
    CHECK(line && line->shape->mixed >= backwards);
    line = cut(ui, hebrew, 4000);
    CHECK(line && !line->cut);
}

static void styles(Vivid *ui) {
    enum { MANY = 600 };
    static char text[MANY * 4 + 1];
    static VividSpan spans[MANY];
    for (unsigned i = 0; i < MANY; ++i) {
        memcpy(text + i * 4, i % 50 == 49 ? "WiW\n" : "WiW ", 4);
        spans[i] = (VividSpan){.start = i * 4, .end = i * 4 + 3, .code = true};
    }
    const VividText code = {.text = text, .size = 14, .spans = spans, .span_count = MANY},
        mono = {.text = text, .size = 14, .font = VV_MONO};
    VvText *t = vv_text(ui, &code);
    const VvText *all = vv_text(ui, &mono);
    CHECK(t && t->paragraphs == MANY / 50 + 1);
    for (unsigned p = 0; t && p + 1 < t->paragraphs; ++p) {
        const VvShape *s = t->shapes[p], *m = all->shapes[p];
        if (s->count != m->count || s->glyphs[s->count - 1].advance != m->glyphs[m->count - 1].advance) {
            CHECK(!"last run");
            break;
        }
    }
    for (unsigned i = 0; i < MANY; ++i) text[i * 4 + 3] = ' ';
    for (unsigned pass = 0; pass < 2; ++pass) {
        t = vv_text(ui, &code);
        const VvShape *s = t->shapes[0], *m = vv_text(ui, &mono)->shapes[0];
        const float last = s->glyphs[s->count - 2].advance, wide = m->glyphs[m->count - 2].advance;
        CHECK(pass || last == wide);
        for (unsigned i = 0; i < MANY / 2; ++i) {
            const VividSpan swap = spans[i];
            spans[i] = spans[MANY - 1 - i];
            spans[MANY - 1 - i] = swap;
        }
    }
}

int main(int count, char **arguments) {
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    vivid_frame(ui, 100, 100, 1, 0);
    directions(ui);
    vivid_frame(ui, 100, 100, 2, 1);
    directions(ui);
    styles(ui);
    noise(ui, count > 1 ? (unsigned)atoi(arguments[1]) : 20000);
    vivid_destroy(ui);
    return REPORT("Text");
}
