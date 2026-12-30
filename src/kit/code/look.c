#include "code.h"

static bool stops(Vivid *ui, const char *text, size_t bytes, unsigned tab, VvLook *look) {
    size_t tabs = 0, n = 0;
    for (const char *p = text; (p = memchr(p, '\t', bytes - (size_t)(p - text))); ++p) tabs++;
    if (!tabs || bytes > UINT32_MAX / 32) return tabs == 0;
    char *shown = vv_alloc(&ui->arena, bytes + tabs * (tab - 1) + 1);
    VvPart *parts = vv_alloc(&ui->arena, (tabs * 2 + 1) * sizeof(*parts));
    if (!shown || !parts) return false;
    size_t count = 0, column = 0;
    for (size_t at = 0; at < bytes;) {
        const char *next = memchr(text + at, '\t', bytes - at);
        const size_t end = next ? (size_t)(next - text) : bytes;
        if (end > at) {
            parts[count++] = (VvPart){(uint32_t)at, (uint32_t)n, (uint32_t)(end - at), (uint32_t)(end - at)};
            memcpy(shown + n, text + at, end - at);
            for (size_t i = at; i < end; ++i) column += ((unsigned char)text[i] & 0xc0) != 0x80;
            n += end - at;
        }
        if (!next) break;
        const unsigned wide = tab - (unsigned)(column % tab);
        parts[count++] = (VvPart){(uint32_t)end, (uint32_t)n, 1, wide};
        memset(shown + n, ' ', wide);
        n += wide;
        column += wide;
        at = end + 1;
    }
    shown[n] = 0;
    look->text = shown;
    look->parts = parts;
    look->part_count = count;
    return true;
}

typedef struct { Vivid *ui; VividSpan *items; size_t count, room, start, end; } Sink;

static void collect(void *context, VividSpan span) {
    Sink *s = context;
    if (span.end <= s->start || span.start >= s->end || span.end <= span.start || s->count == s->room) return;
    span.start = span.start > s->start ? span.start - s->start : 0;
    span.end = (span.end < s->end ? span.end : s->end) - s->start;
    s->items[s->count++] = span;
}

static bool same(VividColor a, VividColor b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

static void dress(VvLook *look, size_t bytes, VividSpan *spans, size_t count) {
    const VvShown map = {.look = *look, .bytes = bytes};
    if (look->parts) for (size_t i = 0; i < count; ++i) {
        spans[i].start = vv_row_shown(&map, spans[i].start);
        spans[i].end = vv_row_shown(&map, spans[i].end);
    }
    look->spans = spans;
    look->span_count = count;
}

void vv_code_line(Vivid *ui, VvLook *look, const char *text, size_t bytes, unsigned tab,
                  VividLanguage language, VvScan state, const VividColor *colors, bool measure) {
    if (!bytes || !stops(ui, text, bytes, tab, look) || measure || bytes > VV_LONG_LINE ||
            language == VV_LANGUAGE_NONE) return;
    VvSource s = {.text = text, .bytes = bytes, .room = (unsigned)bytes};
    s.tokens = vv_alloc(&ui->arena, bytes * sizeof(*s.tokens));
    if (!s.tokens) return;
    vv_scan_line(language, &s, &state);
    VividSpan *spans = vv_alloc(&ui->arena, (s.count + 1) * sizeof(*spans));
    if (!spans) return;
    size_t count = 0;
    for (unsigned i = 0; i < s.count; ++i) {
        const VividColor ink = colors[s.tokens[i].kind];
        if (!same(ink, colors[VV_TOKEN_TEXT]))
            spans[count++] = (VividSpan){.start = s.tokens[i].start, .end = s.tokens[i].end, .ink = ink};
    }
    dress(look, bytes, spans, count);
}

void vv_code_look(Vivid *ui, const VividEditor *e, size_t line, bool measure, VvLook *look, void *context) {
    const VvCode *c = context;
    const size_t start = vivid_editor_line_start(e, line), bytes = vivid_editor_line_end(e, line) - start;
    const char *text = e->text + start;
    if (!c->highlight) {
        vv_code_line(ui, look, text, bytes, c->tab, c->language,
            vv_states_at(&c->states, line), c->colors, measure);
        return;
    }
    if (!bytes || !stops(ui, text, bytes, c->tab, look) || measure || bytes > VV_LONG_LINE) return;
    Sink s = {.ui = ui, .room = bytes < 4096 ? bytes : 4096, .start = start, .end = start + bytes};
    s.items = vv_alloc(&ui->arena, s.room * sizeof(*s.items));
    if (!s.items) return;
    c->highlight(e, start, start + bytes, collect, &s, c->highlight_context);
    dress(look, bytes, s.items, s.count);
}
