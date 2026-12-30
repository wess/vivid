#include "../internal.h"

typedef struct { bool sorted; size_t first; } Cursor;

static VividText near(const VividText *style, Cursor *c, size_t start, size_t end) {
    VividText part = *style;
    if (!c->sorted) return part;
    while (c->first < style->span_count && style->spans[c->first].end <= start) c->first++;
    size_t last = c->first;
    while (last < style->span_count && style->spans[last].start < end) last++;
    part.spans = style->spans + c->first;
    part.span_count = last - c->first;
    return part;
}

VvText *vv_text(Vivid *ui, const VividText *style) {
    VvText *t = vv_alloc(&ui->arena, sizeof(*t));
    if (!t) { ui->overflow = true; return NULL; }
    *t = (VvText){.style = *style, .text = style->text ? style->text : "", .wrapped = -1};
    if (t->style.size <= 0) t->style.size = 14;
    if (!t->style.weight) t->style.weight = 400;
    t->style.wrap |= t->style.max_lines > 1;
    t->bytes = strlen(t->text);
    t->paragraphs = 1;
    for (size_t i = 0; i < t->bytes; ++i) t->paragraphs += t->text[i] == '\n';
    t->shapes = vv_alloc(&ui->arena, t->paragraphs * sizeof(*t->shapes));
    t->offsets = vv_alloc(&ui->arena, t->paragraphs * sizeof(*t->offsets));
    if (!t->shapes || !t->offsets) { ui->overflow = true; return NULL; }
    size_t at = 0;
    Cursor cursor = {.sorted = t->style.span_count > 0 && vv_spans_sorted(&t->style)};
    for (unsigned i = 0; i < t->paragraphs; ++i) {
        const char *end = memchr(t->text + at, '\n', t->bytes - at);
        size_t bytes = end ? (size_t)(end - t->text) - at : t->bytes - at;
        const VividText part = near(&t->style, &cursor, at, at + bytes);
        const VvShape *s = vv_shape(ui, t->text + at, bytes, &part, at);
        t->shapes[i] = s;
        t->offsets[i] = at;
        if (s) {
            t->natural = fmaxf(t->natural, s->width / ui->scale);
            t->ascent = fmaxf(t->ascent, s->ascent / ui->scale);
            t->descent = fmaxf(t->descent, s->descent / ui->scale);
        }
        at += bytes + 1;
    }
    t->line = t->style.size * (t->style.line_height > 0 ? t->style.line_height : 1.25f);
    if (!t->style.wrap) return t;
    for (unsigned i = 0; i < t->paragraphs; ++i) {
        const VvShape *s = t->shapes[i];
        float word = 0;
        uint32_t before = ' ';
        for (unsigned g = 0; s && g < s->count; ++g) {
            const char *p = s->text + s->glyphs[g].cluster;
            const uint32_t c = vv_utf8(&p);
            if (g && s->glyphs[g].cluster != s->glyphs[g - 1].cluster && vv_can_break(before, c)) word = 0;
            if (!s->glyphs[g].space) word += s->glyphs[g].advance;
            t->narrow = fmaxf(t->narrow, word / ui->scale);
            before = c;
        }
    }
    return t;
}

typedef struct { Vivid *ui; VvText *text; unsigned capacity; bool full; } Lines;

static bool add(Lines *l, VvLine line) {
    VvText *t = l->text;
    if (t->style.max_lines && t->count >= t->style.max_lines) { l->full = true; return false; }
    if (t->count == l->capacity) {
        const unsigned capacity = l->capacity ? l->capacity * 2 : 4;
        VvLine *lines = vv_alloc(&l->ui->arena, capacity * sizeof(*lines));
        if (!lines) { l->ui->overflow = true; return false; }
        if (t->count) memcpy(lines, t->lines, t->count * sizeof(*lines));
        t->lines = lines;
        l->capacity = capacity;
    }
    t->lines[t->count++] = line;
    t->width = fmaxf(t->width, line.width);
    return true;
}

static uint32_t character(const VvShape *s, unsigned g) {
    const char *p = s->text + s->glyphs[g].cluster;
    return vv_utf8(&p);
}

static void wrap_mixed(Lines *l, const VvShape *s, size_t base, float limit) {
    const float scale = l->ui->scale;
    float *widths = vv_alloc(&l->ui->arena, (s->bytes + 1) * sizeof(*widths));
    if (!widths) return;
    memset(widths, 0, (s->bytes + 1) * sizeof(*widths));
    for (unsigned g = 0; g < s->count; ++g) widths[s->glyphs[g].cluster] += s->glyphs[g].advance;
    size_t start = 0;
    while (start < s->bytes) {
        size_t at = start, fit = start;
        float used = 0;
        uint32_t before = 0;
        while (at < s->bytes) {
            const char *p = s->text + at;
            const uint32_t c = vv_utf8(&p);
            if (at > start && vv_can_break(before, c)) fit = at;
            if (used + widths[at] > limit * scale && vv_class(c) != VV_CLASS_SPACE && at > start) break;
            used += widths[at];
            before = c;
            at = (size_t)(p - s->text);
        }
        size_t end = at >= s->bytes ? s->bytes : fit > start ? fit : at;
        const VvShape *line = vv_shape(l->ui, s->text + start, end - start, &l->text->style, base + start);
        if (!line || !add(l, (VvLine){.start = base + start, .end = base + end, .shape = line,
                .base = base + start, .last = line->count, .width = line->width / scale})) return;
        start = end;
    }
}

static void wrap_ltr(Lines *l, const VvShape *s, size_t base, float limit) {
    const float scale = l->ui->scale;
    unsigned first = 0, stop = 0;
    float used = 0, trimmed = 0, at_stop = 0;
    for (unsigned g = 0; g <= s->count; ++g) {
        const bool end = g == s->count;
        const uint32_t c = end ? 0 : character(s, g);
        const bool cluster = end || !g || s->glyphs[g].cluster != s->glyphs[g - 1].cluster;
        if (!end && g > first && cluster && vv_can_break(character(s, g - 1), c)) {
            stop = g;
            at_stop = trimmed;
        }
        const bool over = !end && !s->glyphs[g].space &&
                          (used + s->glyphs[g].advance) / scale > limit + 0.01f;
        if (end || (over && cluster && g > first)) {
            const unsigned last = end ? g : stop > first ? stop : g;
            const float width = end || last == g ? trimmed : at_stop;
            const size_t from = first < s->count ? s->glyphs[first].cluster : s->bytes;
            const size_t to = last < s->count ? s->glyphs[last].cluster : s->bytes;
            if (!add(l, (VvLine){.start = base + from, .end = base + to, .shape = s, .base = base,
                                 .first = first, .last = last, .width = width / scale})) return;
            if (end) return;
            first = last;
            used = 0;
            for (unsigned i = first; i < g; ++i) used += s->glyphs[i].advance;
            trimmed = used;
            g--;
            continue;
        }
        used += s->glyphs[g].advance;
        if (!s->glyphs[g].space) trimmed = used;
    }
}

static void shorten_mixed(Vivid *ui, VvText *t, VvLine *line, float room) {
    const VvShape *s = line->shape;
    const size_t from = line->start - line->base, to = line->end - line->base;
    float *widths = vv_alloc(&ui->arena, (s->bytes + 1) * sizeof(*widths));
    if (!widths) return;
    memset(widths, 0, (s->bytes + 1) * sizeof(*widths));
    for (unsigned g = line->first; g < line->last; ++g) widths[s->glyphs[g].cluster] += s->glyphs[g].advance;
    size_t end = from, kept = from;
    for (float used = 0; end < to;) {
        const size_t next = vv_grapheme_next(s->text, s->bytes, end);
        for (size_t i = end; i < next; ++i) used += widths[i];
        if (used > room) break;
        const char *p = s->text + end;
        if (vv_class(vv_utf8(&p)) != VV_CLASS_SPACE) kept = next;
        end = next;
    }
    const VvShape *part = vv_shape(ui, s->text + from, kept - from, &t->style, line->start);
    if (!part) return;
    *line = (VvLine){.start = line->start, .end = line->start + kept - from, .shape = part,
        .base = line->start, .last = part->count, .width = (part->width + t->dots->width) / ui->scale,
        .cut = true, .lead = s->rtl ? t->dots->width : 0};
}

static void shorten(Vivid *ui, VvText *t, VvLine *line, float limit) {
    if (!t->dots) {
        VividText style = t->style;
        style.spans = NULL;
        style.span_count = 0;
        t->dots = vv_shape(ui, "\xe2\x80\xa6", 3, &style, 0);
        if (!t->dots) return;
    }
    const VvShape *s = line->shape;
    const float room = limit * ui->scale - t->dots->width;
    if (s->mixed) { shorten_mixed(ui, t, line, room); return; }
    float used = 0;
    unsigned last = line->first;
    while (last < line->last && used + s->glyphs[last].advance <= room) used += s->glyphs[last++].advance;
    while (last > line->first && (s->glyphs[last - 1].space ||
           (last < s->count && s->glyphs[last].cluster == s->glyphs[last - 1].cluster)))
        used -= s->glyphs[--last].advance;
    line->last = last;
    line->end = line->base + (last < s->count ? s->glyphs[last].cluster : s->bytes);
    line->width = (used + t->dots->width) / ui->scale;
    line->cut = true;
}

void vv_text_wrap(Vivid *ui, VvText *t, float width) {
    if (t->lines && t->wrapped == width) return;
    if (t->lines && !t->style.ellipsis && t->natural <= width + 0.01f &&
        (t->wrapped < 0 || t->natural <= t->wrapped + 0.01f)) return;
    Lines l = {.ui = ui, .text = t};
    t->lines = NULL;
    t->count = 0;
    t->width = 0;
    t->wrapped = width;
    const float limit = width >= 0 && t->style.wrap ? fmaxf(width, 1) : INFINITY;
    unsigned done = 0;
    for (; done < t->paragraphs && !l.full; ++done) {
        const VvShape *s = t->shapes[done];
        if (!s) continue;
        const size_t base = t->offsets[done];
        if (s->width / ui->scale <= limit + 0.01f)
            add(&l, (VvLine){.start = base, .end = base + s->bytes, .shape = s, .base = base,
                             .last = s->count, .width = s->width / ui->scale});
        else if (s->mixed) wrap_mixed(&l, s, base, limit);
        else wrap_ltr(&l, s, base, limit);
    }
    if (t->style.ellipsis && width >= 0 && t->count) {
        t->width = 0;
        for (unsigned i = 0; i < t->count; ++i) {
            VvLine *line = &t->lines[i];
            const bool rest = i + 1 == t->count && (l.full || done < t->paragraphs);
            if (line->width > width + 0.01f || rest) shorten(ui, t, line, width);
            t->width = fmaxf(t->width, line->width);
        }
    }
}

static float left_edge(const VvText *t, const VvLine *line, float width) {
    const float extra = fmaxf(0, width - line->width);
    const VividTextAlign align = t->style.align;
    const bool rtl = line->shape->rtl && align == VV_TEXT_START;
    return align == VV_TEXT_CENTER ? extra / 2 : align == VV_TEXT_END || rtl ? extra : 0;
}

static float mixed_offset(const Vivid *ui, const VvLine *line, size_t index) {
    const VvShape *s = line->shape;
    const size_t local = index > line->base ? index - line->base : 0;
    const double *pens = vv_pens(ui, s);
    if (pens)
        return (float)((double)line->lead + pens[index >= line->end || local > s->bytes ? s->bytes : local]) /
            ui->scale;
    float x = line->lead, width = 0, left = 0;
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
        if (found && glyph->cluster == cluster) width += glyph->advance;
        x += glyph->advance;
    }
    if (index >= line->end || !found) return (s->rtl ? line->lead : x) / ui->scale;
    return (rtl ? left + width : left) / ui->scale;
}

static unsigned glyph_before(const VvShape *s, unsigned first, unsigned last, size_t local) {
    unsigned low = first, high = last;
    while (low < high) {
        const unsigned middle = low + (high - low) / 2;
        if (s->glyphs[middle].cluster < local) low = middle + 1;
        else high = middle;
    }
    if (low == first) return first;
    for (--low; low > first && s->glyphs[low - 1].cluster == s->glyphs[low].cluster;) --low;
    return low;
}

float vv_line_offset(const Vivid *ui, const VvLine *line, size_t index) {
    const VvShape *s = line->shape;
    if (s->mixed) return mixed_offset(ui, line, index);
    const double *pens = vv_pens(ui, s);
    const unsigned near = pens && index > line->base ? glyph_before(s, line->first, line->last,
        index - line->base) : line->first;
    float x = pens ? (float)(pens[near] - pens[line->first]) : 0;
    for (unsigned g = near; g < line->last; ++g) {
        const size_t cluster = line->base + s->glyphs[g].cluster;
        if (cluster >= index) break;
        const size_t end = line->base + (g + 1 < s->count ? s->glyphs[g + 1].cluster : s->bytes);
        if (index < end) {
            float parts = 0, before = 0;
            for (size_t at = cluster - line->base; at < end - line->base;) {
                if (at < index - line->base) before++;
                parts++;
                at = vv_grapheme_next(s->text, s->bytes, at);
            }
            return (x + s->glyphs[g].advance * before / fmaxf(parts, 1)) / ui->scale;
        }
        x += s->glyphs[g].advance;
    }
    return x / ui->scale;
}

static size_t close_to(const Vivid *ui, const VvLine *line, float x) {
    const VvShape *s = line->shape;
    const size_t start = line->start - line->base;
    const double *pens = s->mixed ? NULL : vv_pens(ui, s);
    if (!pens) return start;
    const double target = pens[line->first] + (double)(x * ui->scale);
    unsigned low = line->first, high = line->last;
    while (low < high) {
        const unsigned middle = low + (high - low) / 2;
        if (pens[middle] < target) low = middle + 1;
        else high = middle;
    }
    low = low > line->first + 1 ? low - 2 : line->first;
    if (low >= s->count) return start;
    const size_t at = vv_grapheme_previous(s->text,
        vv_grapheme_next(s->text, s->bytes, s->glyphs[low].cluster));
    return at > start ? at : start;
}

static size_t nearest(const Vivid *ui, const VvLine *line, float x) {
    const VvShape *s = line->shape;
    size_t best = line->start, at = close_to(ui, line, x);
    float gap = INFINITY;
    const size_t end = line->end - line->base;
    for (;;) {
        const float distance = fabsf(vv_line_offset(ui, line, line->base + at) - x);
        if (distance <= gap) { gap = distance; best = line->base + at; }
        else if (!s->mixed) break;
        if (at >= end) break;
        at = vv_grapheme_next(s->text, s->bytes, at);
    }
    return best;
}

size_t vv_text_at(const Vivid *ui, const VvText *t, float width, VividPoint point) {
    if (!t->count) return 0;
    const unsigned row = point.y <= 0 ? 0 : (unsigned)fminf(point.y / t->line, (float)(t->count - 1));
    const VvLine *line = &t->lines[row];
    size_t at = nearest(ui, line, point.x - left_edge(t, line, width));
    if (row + 1 < t->count && at == line->end && line->end > line->start &&
        t->lines[row + 1].start == line->end) at = vv_grapheme_previous(t->text, at);
    return at;
}

VividRect vv_text_caret(const Vivid *ui, const VvText *t, float width, size_t index) {
    if (!t->count) return (VividRect){0, 0, 0, t->line};
    unsigned row = 0;
    for (unsigned high = t->count; high - row > 1;) {
        const unsigned middle = row + (high - row) / 2;
        if (t->lines[middle].start <= index) row = middle;
        else high = middle;
    }
    const VvLine *line = &t->lines[row];
    return (VividRect){left_edge(t, line, width) + vv_line_offset(ui, line, index),
                       (float)row * t->line, 0, t->line};
}

static VvText *measured(Vivid *ui, const VividText *text, float width) {
    if (!ui || !text) return NULL;
    VvText *t = vv_text(ui, text);
    if (t) vv_text_wrap(ui, t, width > 0 ? width : -1);
    return t;
}

VividSize vivid_measure(Vivid *ui, const VividText *text, float width) {
    if (!ui) return (VividSize){0, 0};
    const VvArenaMark mark = vv_mark(&ui->arena);
    const VvText *t = measured(ui, text, width);
    const VividSize size = t ? (VividSize){t->width, t->line * (float)t->count} : (VividSize){0, 0};
    vv_rewind(&ui->arena, mark);
    return size;
}

size_t vivid_text_index(Vivid *ui, const VividText *text, float width, VividPoint point) {
    if (!ui) return 0;
    const VvArenaMark mark = vv_mark(&ui->arena);
    const VvText *t = measured(ui, text, width);
    const size_t at = t ? vv_text_at(ui, t, fmaxf(width, t->width), point) : 0;
    vv_rewind(&ui->arena, mark);
    return at;
}

VividRect vivid_text_caret(Vivid *ui, const VividText *text, float width, size_t index) {
    if (!ui) return (VividRect){0};
    const VvArenaMark mark = vv_mark(&ui->arena);
    const VvText *t = measured(ui, text, width);
    const VividRect caret = t ? vv_text_caret(ui, t, fmaxf(width, t->width), index) : (VividRect){0};
    vv_rewind(&ui->arena, mark);
    return caret;
}

bool vivid_font(Vivid *ui, const void *data, size_t bytes) {
    if (!ui || !data || !bytes || !vv_font_add(ui->hub->fonts, data, bytes)) return false;
    vv_letter_forget(ui->hub);
    return true;
}

void vivid_font_names(Vivid *ui, VividFontName each, void *context) {
    if (ui && each) vv_font_names(ui->hub->fonts, each, context);
}
