#if defined(_WIN32)
#include "font.h"

typedef struct { unsigned at, level, first, count; } Run;

typedef struct {
    IDWriteTextRenderer renderer;
    VvFonts *fonts;
    UINT32 from, units;
    VvGlyphs glyphs;
    Run *runs;
    unsigned count, capacity;
    bool mixed;
} Sink;

static HRESULT STDMETHODCALLTYPE query(IDWriteTextRenderer *self, REFIID id, void **out) {
    if (IsEqualIID(id, &IID_IUnknown) || IsEqualIID(id, &IID_IDWritePixelSnapping) ||
        IsEqualIID(id, &IID_IDWriteTextRenderer)) { *out = self; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

/* The sink lives on the stack for one call. */
static ULONG STDMETHODCALLTYPE hold(IDWriteTextRenderer *self) { (void)self; return 1; }

static HRESULT STDMETHODCALLTYPE unsnapped(IDWriteTextRenderer *self, void *context, BOOL *disabled) {
    (void)self; (void)context;
    *disabled = TRUE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE transform(IDWriteTextRenderer *self, void *context, DWRITE_MATRIX *m) {
    (void)self; (void)context;
    *m = (DWRITE_MATRIX){1, 0, 0, 1, 0, 0};
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE density(IDWriteTextRenderer *self, void *context, FLOAT *pixels) {
    (void)self; (void)context;
    *pixels = 1;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE draw(IDWriteTextRenderer *self, void *context, FLOAT x, FLOAT y,
                                      DWRITE_MEASURING_MODE mode, const DWRITE_GLYPH_RUN *run,
                                      const DWRITE_GLYPH_RUN_DESCRIPTION *text, IUnknown *effect) {
    (void)self; (void)x; (void)y; (void)mode; (void)effect;
    Sink *s = context;
    unsigned font;
    if (!run->glyphCount) return S_OK;
    if (!win_face_of(s->fonts, run->fontFace, run->fontEmSize, &font) ||
        !vv_reserve((void **)&s->runs, &s->capacity, (size_t)s->count + 1, sizeof(*s->runs), 1u << 24)) {
        return E_OUTOFMEMORY;
    }
    const bool rtl = run->bidiLevel & 1;
    const unsigned first = s->glyphs.count;
    UINT32 unit = 0;
    for (UINT32 i = 0; i < run->glyphCount; ++i) {
        while (unit + 1 < text->stringLength && text->clusterMap[unit + 1] <= i) unit++;
        UINT32 start = unit;
        while (start && text->clusterMap[start - 1] == text->clusterMap[unit]) start--;
        start += text->textPosition;
        if (start >= s->units) continue;
        VvGlyph *g = vv_glyphs_push(&s->glyphs);
        if (!g) return E_OUTOFMEMORY;
        const DWRITE_GLYPH_OFFSET move = run->glyphOffsets ? run->glyphOffsets[i] : (DWRITE_GLYPH_OFFSET){0,
            0};
        *g = (VvGlyph){.glyph = run->glyphIndices[i], .cluster = s->fonts->map[s->from + start],
            .font = (uint16_t)font, .rtl = rtl, .x = rtl ? -move.advanceOffset : move.advanceOffset,
            .y = move.ascenderOffset, .advance = run->glyphAdvances[i]};
    }
    const unsigned count = s->glyphs.count - first;
    if (!count) return S_OK;
    if (rtl)
        for (unsigned a = first, b = s->glyphs.count - 1; a < b; ++a, --b) {
            const VvGlyph swap = s->glyphs.items[a];
            s->glyphs.items[a] = s->glyphs.items[b];
            s->glyphs.items[b] = swap;
        }
    s->mixed |= rtl;
    s->runs[s->count++] = (Run){s->from + text->textPosition, run->bidiLevel, first, count};
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE underline(IDWriteTextRenderer *self, void *context, FLOAT x, FLOAT y,
                                           const DWRITE_UNDERLINE *line, IUnknown *effect) {
    (void)self; (void)context; (void)x; (void)y; (void)line; (void)effect;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE strike(IDWriteTextRenderer *self, void *context, FLOAT x, FLOAT y,
                                        const DWRITE_STRIKETHROUGH *line, IUnknown *effect) {
    (void)self; (void)context; (void)x; (void)y; (void)line; (void)effect;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE object(IDWriteTextRenderer *self, void *context, FLOAT x, FLOAT y,
                                        IDWriteInlineObject *item, BOOL sideways,
                                        BOOL rtl, IUnknown *effect) {
    (void)self; (void)context; (void)x; (void)y; (void)item; (void)sideways; (void)rtl; (void)effect;
    return S_OK;
}

static IDWriteTextRendererVtbl methods = {
    query, hold, hold, unsnapped, transform, density, draw, underline, strike, object
};

static bool control(uint32_t c) { return c < 32 || (c >= 127 && c < 160) || c == 0x2028 || c == 0x2029; }

static bool convert(VvFonts *f, const char *text, size_t bytes, UINT32 *count) {
    if (!vv_reserve((void **)&f->units, &f->unit_capacity, bytes + 2, sizeof(*f->units), UINT32_MAX / 2) ||
            !vv_reserve((void **)&f->map, &f->map_capacity, bytes + 2, sizeof(*f->map), UINT32_MAX / 2))
        return false;
    UINT32 n = 0;
    for (const char *p = text, *end = text + bytes; p < end;) {
        const uint32_t at = (uint32_t)(p - text);
        uint32_t c = vv_utf8(&p);
        if (control(c)) c = ' ';
        if (c > 0xffff) {
            c -= 0x10000;
            f->map[n] = at;
            f->units[n++] = (WCHAR)(0xd800 | c >> 10);
            c = 0xdc00 | (c & 1023);
        }
        f->map[n] = at;
        f->units[n++] = (WCHAR)c;
    }
    f->map[n] = (uint32_t)bytes;
    *count = n;
    return true;
}

static HRESULT style(IDWriteTextLayout *layout, const VvFonts *f, const VvFontRun *runs, unsigned count,
                     UINT32 start, UINT32 units) {
    HRESULT hr = S_OK;
    size_t byte = 0;
    UINT32 from = 0;
    IDWriteTextLayout1 *one = NULL;
    if (FAILED(IDWriteTextLayout_QueryInterface(layout, &IID_IDWriteTextLayout1, (void **)&one))) one = NULL;
    for (unsigned i = 0; i < count && SUCCEEDED(hr); ++i) {
        byte += runs[i].bytes;
        UINT32 to = from;
        while (to < units && f->map[start + to] < byte) to++;
        const DWRITE_TEXT_RANGE range = {from, to - from};
        from = to;
        if (!range.length || runs[i].font >= f->count) continue;
        const WinFace *face = &f->faces[runs[i].font];
        if (face->features) hr = IDWriteTextLayout_SetTypography(layout, face->features, range);
        if (one) IDWriteTextLayout1_SetPairKerning(one, !face->loose, range);
        if (!face->format || runs[i].font == runs[0].font || FAILED(hr)) continue;
        hr = IDWriteTextLayout_SetFontCollection(layout, face->collection, range);
        if (SUCCEEDED(hr)) hr = IDWriteTextLayout_SetFontFamilyName(layout, face->family, range);
        if (SUCCEEDED(hr))
            hr = IDWriteTextLayout_SetFontWeight(layout, (DWRITE_FONT_WEIGHT)face->weight, range);
        if (SUCCEEDED(hr))
            hr = IDWriteTextLayout_SetFontStyle(layout, face->italic ? DWRITE_FONT_STYLE_ITALIC :
                DWRITE_FONT_STYLE_NORMAL, range);
        if (SUCCEEDED(hr)) hr = IDWriteTextLayout_SetFontSize(layout, face->pixels, range);
    }
    RELEASE(IDWriteTextLayout1, one);
    return hr;
}

static int order(const void *a, const void *b) {
    const Run *x = a, *y = b;
    return x->at < y->at ? -1 : x->at > y->at;
}

static void arrange(Run *runs, unsigned count) {
    unsigned deep = 0;
    qsort(runs, count, sizeof(*runs), order);
    for (unsigned i = 0; i < count; ++i) if (runs[i].level > deep) deep = runs[i].level;
    for (; deep; --deep)
        for (unsigned i = 0, end; i < count; i = end + 1) {
            for (end = i; end < count && runs[end].level >= deep; ++end) {}
            for (unsigned a = i, b = end; a + 1 < b; ++a) {
                const Run swap = runs[a];
                runs[a] = runs[--b];
                runs[b] = swap;
            }
        }
}

static bool emit(Sink *s, const char *text, VvGlyphs *out) {
    if (s->count) arrange(s->runs, s->count);
    for (unsigned i = 0; i < s->count; ++i)
        for (unsigned g = 0; g < s->runs[i].count; ++g) {
            const VvGlyph from = s->glyphs.items[s->runs[i].first + g];
            VvGlyph *to = vv_glyphs_push(out);
            if (!to) return false;
            *to = from;
            const char *at = text + to->cluster;
            if (control(vv_utf8(&at))) to->advance = 0;
        }
    return true;
}

/* Cluster maps hold 16 bits, so long text is shaped in pieces. */
enum { PIECE = 16384 };

static UINT32 cut(const VvFonts *f, const char *text, size_t bytes, UINT32 from, UINT32 units) {
    if (units - from <= PIECE) return units;
    const UINT32 end = from + PIECE;
    for (UINT32 i = end; i > from; --i) if (f->units[i - 1] == ' ') return i;
    const size_t at = f->map[end], previous = vv_grapheme_previous(text, at);
    const size_t edge = vv_grapheme_next(text, bytes, previous) == at ? at : previous;
    UINT32 fit = end;
    while (fit > from && (f->map[fit] > edge || f->map[fit - 1] == f->map[fit])) fit--;
    return fit > from ? fit : end;
}

static HRESULT shape(Sink *s, const VvFontRun *runs, unsigned count, UINT32 from, UINT32 to, bool rtl) {
    VvFonts *f = s->fonts;
    s->from = from;
    s->units = to - from;
    UINT32 units = s->units;
    const WCHAR next = f->units[to];
    if (units && f->units[to - 1] == ' ') {
        f->units[to] = rtl ? 0x5d0 : 'x';
        units++;
    }
    IDWriteTextLayout *layout = NULL;
    HRESULT hr = IDWriteFactory5_CreateTextLayout(f->factory, f->units + from, units,
                                                  f->faces[runs[0].font].format, 0, 0, &layout);
    f->units[to] = next;
    if (SUCCEEDED(hr)) hr = style(layout, f, runs, count, from, units);
    if (SUCCEEDED(hr) && rtl)
        hr = IDWriteTextLayout_SetReadingDirection(layout, DWRITE_READING_DIRECTION_RIGHT_TO_LEFT);
    if (SUCCEEDED(hr)) hr = IDWriteTextLayout_Draw(layout, s, &s->renderer, 0, 0);
    RELEASE(IDWriteTextLayout, layout);
    return hr;
}

bool vv_font_shape(VvFonts *f, const char *text, size_t bytes, const VvFontRun *runs, unsigned count,
                   VvGlyphs *out) {
    UINT32 units;
    if (!count || runs[0].font >= f->count || !f->faces[runs[0].font].format ||
        !convert(f, text, bytes, &units))
        return false;
    f->units[units] = 0;
    const bool rtl = vv_rtl(text, bytes);
    Sink sink = {.renderer = {&methods}, .fonts = f};
    HRESULT hr = S_OK;
    for (UINT32 from = 0, to; from < units && SUCCEEDED(hr); from = to) {
        to = cut(f, text, bytes, from, units);
        hr = shape(&sink, runs, count, from, to, rtl);
    }
    const bool ok = SUCCEEDED(hr) && emit(&sink, text, out);
    out->mixed |= sink.mixed;
    out->rtl = out->mixed && rtl;
    free(sink.glyphs.items);
    free(sink.runs);
    return ok;
}
#else
typedef int vivid_shape_win_unused;
#endif
