#if defined(__APPLE__)
#include "font.h"

enum { FACES = 65535 };

VvFonts *vv_fonts_create(void) {
    VvFonts *f = calloc(1, sizeof(*f));
    if (!f) return NULL;
    f->gray = CGColorSpaceCreateDeviceGray();
    f->rgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    f->added = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    if (!f->gray || !f->rgb || !f->added) { vv_fonts_destroy(f); return NULL; }
    return f;
}

void vv_fonts_destroy(VvFonts *f) {
    if (!f) return;
    for (unsigned i = 0; i < f->count; ++i) CFRelease(f->faces[i].font);
    if (f->added) CFRelease(f->added);
    CGColorSpaceRelease(f->gray);
    CGColorSpaceRelease(f->rgb);
    free(f->faces);
    free(f->slots);
    free(f->pixels);
    free(f->units);
    free(f->map);
    free(f);
}

static unsigned *slot(const VvFonts *f, uint64_t key) {
    const unsigned mask = f->slot_capacity - 1;
    for (unsigned i = (unsigned)vv_mix(key) & mask;; i = (i + 1) & mask)
        if (!f->slots[i] || f->faces[f->slots[i] - 1].key == key) return &f->slots[i];
}

bool font_find(const VvFonts *f, uint64_t key, unsigned *id) {
    const unsigned found = f->slot_capacity ? *slot(f, key) : 0;
    if (found) *id = found - 1;
    return found != 0;
}

unsigned font_keep(VvFonts *f, uint64_t key, CTFontRef font) {
    if ((f->count + 1) * 2 > f->slot_capacity) {
        const unsigned capacity = f->slot_capacity ? f->slot_capacity * 2 : 64;
        unsigned *slots = calloc(capacity, sizeof(*slots));
        if (!slots) { CFRelease(font); return 0; }
        free(f->slots);
        f->slots = slots;
        f->slot_capacity = capacity;
        for (unsigned i = 0; i < f->count; ++i) *slot(f, f->faces[i].key) = i + 1;
    }
    if (!vv_reserve((void **)&f->faces, &f->capacity, (size_t)f->count + 1, sizeof(*f->faces), FACES)) {
        CFRelease(font);
        return 0;
    }
    f->faces[f->count] = (Face){key, font, (CTFontGetSymbolicTraits(font) & kCTFontTraitColorGlyphs) != 0};
    *slot(f, key) = ++f->count;
    return f->count - 1;
}

unsigned vv_font_open(VvFonts *f, const VvWish *wish) {
    const uint64_t key = vv_font_key(wish);
    unsigned id;
    if (font_find(f, key, &id)) return id;
    void *drain = vv_drain_open();
    CTFontRef font = font_choose(f, wish);
    vv_drain_close(drain);
    return font ? font_keep(f, key, font) : 0;
}

void vv_font_metrics(VvFonts *f, unsigned id, VvFontMetrics *m) {
    *m = (VvFontMetrics){0};
    if (id >= f->count) return;
    CTFontRef font = f->faces[id].font;
    *m = (VvFontMetrics){(float)CTFontGetAscent(font), (float)CTFontGetDescent(font),
                         (float)-CTFontGetUnderlinePosition(font), (float)CTFontGetUnderlineThickness(font),
                         (float)CTFontGetXHeight(font)};
}

static float table(CTFontRef font, const uint8_t *os2, CFIndex size, CFIndex at, float missing) {
    const int v = os2 && size >= at + 2 ? (int16_t)(os2[at] << 8 | os2[at + 1]) : 0;
    return v ? (float)(v * CTFontGetSize(font) / CTFontGetUnitsPerEm(font)) : missing;
}

void vv_font_detail(VvFonts *f, unsigned id, VvFontDetail *d) {
    *d = (VvFontDetail){0};
    if (id >= f->count) return;
    CTFontRef font = f->faces[id].font;
    CFDataRef data = CTFontCopyTable(font, kCTFontTableOS2, kCTFontTableOptionNoOptions);
    const uint8_t *os2 = data ? CFDataGetBytePtr(data) : NULL;
    const CFIndex size = data ? CFDataGetLength(data) : 0;
    const float px = (float)CTFontGetSize(font);
    *d = (VvFontDetail){.strike = table(font, os2, size, 28, (float)CTFontGetXHeight(font) / 2),
        .below = table(font, os2, size, 16, px * 0.2f), .above = table(font, os2, size, 24, px * 0.4f),
        .cap = (float)CTFontGetCapHeight(font), .gap = (float)CTFontGetLeading(font)};
    if (data) CFRelease(data);
}

bool vv_font_add(VvFonts *f, const void *data, size_t bytes) {
    CFDataRef copy = CFDataCreate(NULL, data, (CFIndex)bytes);
    CFArrayRef found = copy ? CTFontManagerCreateFontDescriptorsFromData(copy) : NULL;
    const CFIndex count = found ? CFArrayGetCount(found) : 0;
    for (CFIndex i = 0; i < count; ++i) CFArrayAppendValue(f->added, CFArrayGetValueAtIndex(found, i));
    if (found) CFRelease(found);
    if (copy) CFRelease(copy);
    return count > 0;
}

void vv_font_names(VvFonts *f, VividFontName each, void *context) {
    (void)f;
    CFArrayRef names = CTFontManagerCopyAvailableFontFamilyNames();
    for (CFIndex i = 0; names && i < CFArrayGetCount(names); ++i) {
        char name[256];
        CFStringRef string = CFArrayGetValueAtIndex(names, i);
        if (CFStringGetCharacterAtIndex(string, 0) != '.' &&
            CFStringGetCString(string, name, sizeof(name), kCFStringEncodingUTF8)) each(name, context);
    }
    if (names) CFRelease(names);
}
#else
typedef int vivid_font_mac_unused;
#endif
