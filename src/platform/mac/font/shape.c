#if defined(__APPLE__)
#include "font.h"

static double weight(CTFontRef font) {
    CFDictionaryRef at = CTFontCopyVariation(font);
    const int32_t tag = 'wght';
    double v = 0;
    CFNumberRef key = at ? CFNumberCreate(NULL, kCFNumberSInt32Type, &tag) : NULL;
    CFNumberRef value = key ? CFDictionaryGetValue(at, key) : NULL;
    if (value) CFNumberGetValue(value, kCFNumberDoubleType, &v);
    if (key) CFRelease(key);
    if (at) CFRelease(at);
    return v;
}

static unsigned fallback(VvFonts *f, CTFontRef font) {
    CFStringRef name = CTFontCopyPostScriptName(font);
    const struct { CFHashCode name, traits; double size, weight; } id = {
        name ? CFHash(name) : 0, CTFontGetSymbolicTraits(font), CTFontGetSize(font), weight(font)};
    if (name) CFRelease(name);
    const uint64_t key = vv_hash(29, &id, sizeof(id)) & ~UINT64_C(1);
    unsigned found;
    return font_find(f, key, &found) ? found : font_keep(f, key, CFRetain(font));
}

static unsigned face_of(VvFonts *f, CTFontRef font, const VvFontRun *runs, unsigned count) {
    for (unsigned i = 0; i < count && i < 8; ++i)
        if (runs[i].font < f->count && f->faces[runs[i].font].font == font) return runs[i].font;
    return fallback(f, font);
}

static CFIndex convert(VvFonts *f, const char *text, size_t bytes) {
    if (!vv_reserve((void **)&f->units, &f->unit_capacity, bytes + 2, sizeof(*f->units), UINT32_MAX / 2) ||
            !vv_reserve((void **)&f->map, &f->map_capacity, bytes + 2, sizeof(*f->map), UINT32_MAX / 2))
        return -1;
    CFIndex n = 0;
    for (const char *p = text, *end = text + bytes; p < end;) {
        const uint32_t at = (uint32_t)(p - text);
        uint32_t c = vv_utf8(&p);
        if (c > 0xffff) {
            c -= 0x10000;
            f->map[n] = at;
            f->units[n++] = (UniChar)(0xd800 | c >> 10);
            c = 0xdc00 | (c & 1023);
        }
        f->map[n] = at;
        f->units[n++] = (UniChar)c;
    }
    f->map[n] = (uint32_t)bytes;
    return n;
}

static bool collect(VvFonts *f, CTRunRef run, CFIndex units, const VvFontRun *runs, unsigned run_count,
                    double *pen, VvGlyphs *out) {
    const CFIndex count = CTRunGetGlyphCount(run);
    CTFontRef font = CFDictionaryGetValue(CTRunGetAttributes(run), kCTFontAttributeName);
    if (count <= 0 || !font) return true;
    const unsigned face = face_of(f, font, runs, run_count);
    const bool rtl = (CTRunGetStatus(run) & kCTRunStatusRightToLeft) != 0;
    const size_t each = sizeof(CGGlyph) + sizeof(CGPoint) + sizeof(CGSize) + sizeof(CFIndex);
    void *memory = malloc((size_t)count * each);
    if (!memory) return false;
    CGPoint *points = memory;
    CGSize *advances = (CGSize *)(points + count);
    CFIndex *indices = (CFIndex *)(advances + count);
    CGGlyph *glyphs = (CGGlyph *)(indices + count);
    const CFRange all = CFRangeMake(0, 0);
    CTRunGetPositions(run, all, points);
    CTRunGetAdvances(run, all, advances);
    CTRunGetStringIndices(run, all, indices);
    CTRunGetGlyphs(run, all, glyphs);
    bool ok = true;
    for (CFIndex i = 0; i < count && ok; ++i) {
        VvGlyph *g = vv_glyphs_push(out);
        if (!g) { ok = false; break; }
        const CFIndex at = indices[i] < 0 ? 0 : indices[i] < units ? indices[i] : units;
        *g = (VvGlyph){.glyph = glyphs[i], .cluster = f->map[at], .font = (uint16_t)face, .rtl = rtl,
                       .x = (float)(points[i].x - *pen), .y = (float)points[i].y,
                       .advance = (float)advances[i].width};
        *pen += advances[i].width;
    }
    out->mixed |= rtl;
    free(memory);
    return ok;
}

static bool shape(VvFonts *f, const char *text, size_t bytes, const VvFontRun *runs,
                  unsigned count, VvGlyphs *out) {
    const CFIndex units = convert(f, text, bytes);
    if (units < 0) return false;
    CFStringRef string = CFStringCreateWithCharactersNoCopy(NULL, f->units, units, kCFAllocatorNull);
    CFMutableAttributedStringRef styled = CFAttributedStringCreateMutable(NULL, units);
    bool ok = string && styled;
    if (ok) {
        CFAttributedStringReplaceString(styled, CFRangeMake(0, 0), string);
        size_t byte = 0;
        CFIndex from = 0;
        for (unsigned i = 0; i < count; ++i) {
            byte += runs[i].bytes;
            CFIndex to = from;
            while (to < units && f->map[to] < byte) to++;
            if (runs[i].font < f->count && to > from)
                CFAttributedStringSetAttribute(styled, CFRangeMake(from, to - from), kCTFontAttributeName,
                                               f->faces[runs[i].font].font);
            from = to;
        }
        CTLineRef line = CTLineCreateWithAttributedString(styled);
        CFArrayRef parts = line ? CTLineGetGlyphRuns(line) : NULL;
        double pen = 0;
        ok = parts != NULL;
        for (CFIndex i = 0; ok && i < CFArrayGetCount(parts); ++i)
            ok = collect(f, CFArrayGetValueAtIndex(parts, i), units, runs, count, &pen, out);
        if (line) CFRelease(line);
        out->rtl = out->mixed && vv_rtl(text, bytes);
    }
    if (styled) CFRelease(styled);
    if (string) CFRelease(string);
    return ok;
}

bool vv_font_shape(VvFonts *f, const char *text, size_t bytes, const VvFontRun *runs, unsigned count,
                   VvGlyphs *out) {
    void *drain = vv_drain_open();
    const bool ok = shape(f, text, bytes, runs, count, out);
    vv_drain_close(drain);
    return ok;
}

#else
typedef int vivid_shape_mac_unused;
#endif
