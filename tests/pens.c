#include "check.h"
#include "../src/internal.h"

static void blank(Vivid *ui, const void *state) { (void)ui; (void)state; }

static float walked(const Vivid *ui, const VvLine *line, size_t index) {
    const VvShape *s = line->shape;
    const size_t local = index > line->base ? index - line->base : 0;
    double x = 0;
    if (s->mixed) {
        double left = 0, width = 0;
        uint32_t cluster = 0;
        bool found = false, rtl = false;
        for (unsigned g = line->first; g < line->last; ++g) {
            const VvGlyph *glyph = &s->glyphs[g];
            if (glyph->cluster <= local && (!found || glyph->cluster > cluster)) {
                found = true;
                cluster = glyph->cluster;
                left = x;
                width = 0;
                rtl = glyph->rtl;
            }
            if (found && glyph->cluster == cluster) width += (double)glyph->advance;
            x += (double)glyph->advance;
        }
        if (index >= line->end || !found) return (float)(s->rtl ? 0 : x) / ui->scale;
        return (float)(rtl ? left + width : left) / ui->scale;
    }
    for (unsigned g = line->first; g < line->last; ++g) {
        const size_t cluster = s->glyphs[g].cluster, end = g + 1 < s->count ? s->glyphs[g + 1].cluster :
            s->bytes;
        if (cluster >= local) break;
        if (local < end) {
            unsigned parts = 0, before = 0;
            for (size_t at = cluster; at < end; at = vv_grapheme_next(s->text, s->bytes, at)) {
                before += at < local;
                parts++;
            }
            return (float)(x + (double)s->glyphs[g].advance * before / parts) / ui->scale;
        }
        x += (double)s->glyphs[g].advance;
    }
    return (float)x / ui->scale;
}

static size_t searched(const Vivid *ui, const VvLine *line, float x) {
    const VvShape *s = line->shape;
    float gap = INFINITY;
    size_t best = line->start;
    for (size_t at = line->start - line->base;; at = vv_grapheme_next(s->text, s->bytes, at)) {
        const float distance = fabsf(walked(ui, line, line->base + at) - x);
        if (distance <= gap) { gap = distance; best = line->base + at; }
        if (at >= line->end - line->base) return best;
    }
}

static void agree(Vivid *ui, const char *unit, unsigned times, float width) {
    const size_t bytes = strlen(unit);
    char *text = malloc(bytes * times + 1);
    for (unsigned i = 0; i < times; ++i) memcpy(text + i * bytes, unit, bytes);
    text[bytes * times] = 0;
    vivid_frame(ui, 400, 300, 2, 1);
    VvText *t = vv_text(ui, &(VividText){.text = text, .size = 14, .wrap = width > 0});
    vv_text_wrap(ui, t, width);
    unsigned wrong = 0, missed = 0;
    CHECK(vv_pens(ui, t->shapes[0]) != NULL);
    for (unsigned i = 0; i < t->count; ++i) {
        const VvLine *line = &t->lines[i];
        for (size_t at = line->start; at <= line->end; ++at)
            wrong += fabsf(vv_line_offset(ui, line, at) - walked(ui, line, at)) > 0.02f;
        for (float x = -5; x < line->width + 5; x += 3.7f) {
            const size_t at = vv_text_at(ui, t, line->width, (VividPoint){x, ((float)i + 0.5f) * t->line}),
                want = searched(ui, line, x);
            missed += at != want && fabsf(walked(ui, line, at) - walked(ui, line, want)) > 0.02f &&
                want != line->end;
        }
    }
    CHECK(!wrong && !missed);
    if (wrong || missed) printf("%s: %u offsets, %u places\n", unit, wrong, missed);
    free(text);
}

static void quick(Vivid *ui) {
    enum { BYTES = 400 * 1024 };
    char *text = malloc(BYTES + 1);
    for (int i = 0; i < BYTES; ++i) text[i] = "{\"name\":1},"[i % 11];
    text[BYTES] = 0;
    vivid_frame(ui, 400, 300, 2, 1);
    VvText *t = vv_text(ui, &(VividText){.text = text, .size = 14});
    vv_text_wrap(ui, t, -1);
    const double from = vv_now();
    size_t sum = 0;
    for (int i = 0; i < 2000; ++i) sum += vv_text_at(ui, t, t->width, (VividPoint){t->width - (float)i, 5});
    CHECK(sum > (size_t)2000 * (BYTES - 1000));
    CHECK(vv_now() - from < 1);
    free(text);
}

int main(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = blank}, NULL);
    static const char *const units[] = {"plain words ", "office fluffy ", ("e\xcc\x81" "a\xcc\x80\xcc\xa3 "),
        "\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x9a\x80 go ", "\xe6\xbc\xa2\xe5\xad\x97",
        "\xe0\xa4\x95\xe0\xa5\x8d\xe0\xa4\xb7\xe0\xa4\xbf ", "\t|a"};
    for (size_t i = 0; i < sizeof(units) / sizeof(*units); ++i) {
        agree(ui, units[i], 40, -1);
        agree(ui, units[i], 200, 300);
    }
    agree(ui, "abc \xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d 12 ", 40, -1);
    agree(ui, "\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d abc ", 40, -1);
    agree(ui, "\xd8\xa7\xd9\x84\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85 ", 40, -1);
    quick(ui);
    vivid_destroy(ui);
    return REPORT("pens");
}
