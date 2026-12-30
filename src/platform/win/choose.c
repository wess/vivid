#if defined(_WIN32)
#include "font.h"

static bool same(const char *a, const char *b) { return !strcmp(a, b); }

static IDWriteFontFamily *family(IDWriteFontCollection *from, const WCHAR *name) {
    UINT32 index = 0;
    BOOL exists = FALSE;
    IDWriteFontFamily *out = NULL;
    if (!from || FAILED(IDWriteFontCollection_FindFamilyName(from, name, &index, &exists)) || !exists)
        return NULL;
    return SUCCEEDED(IDWriteFontCollection_GetFontFamily(from, index, &out)) ? out : NULL;
}

/* The last names are for Wine, which has none of the others. */
static IDWriteFontFamily *named(const VvFonts *f, const char *wanted, WCHAR **name,
                                IDWriteFontCollection **from) {
    static const WCHAR *const sans[] = {L"Segoe UI", L"Tahoma", L"Arial",
        L"Liberation Sans", L"DejaVu Sans", NULL};
    static const WCHAR *const serif[] = {L"Times New Roman", L"Georgia", L"Liberation Serif",
        L"DejaVu Serif", NULL};
    static const WCHAR *const mono[] = {L"Cascadia Mono", L"Consolas", L"Courier New", L"Liberation Mono",
        L"DejaVu Sans Mono", NULL};
    const WCHAR *const *list = same(wanted, VV_MONO) ? mono : same(wanted, VV_SERIF) ? serif :
        vv_font_system(wanted) ? sans : NULL;
    IDWriteFontFamily *out = NULL;
    *from = f->system;
    *name = NULL;
    for (; list && *list; ++list) if ((out = family(f->system, *list))) { *name = _wcsdup(*list); break; }
    if (!list && (*name = win_wide(wanted))) {
        if ((out = family(f->added, *name))) *from = f->added;
        else out = family(f->system, *name);
    }
    if (out && *name) return out;
    RELEASE(IDWriteFontFamily, out);
    free(*name);
    *name = NULL;
    return NULL;
}

static IDWriteFontFamily *any(IDWriteFontCollection *from, WCHAR **name) {
    IDWriteFontFamily *out = NULL;
    IDWriteLocalizedStrings *names = NULL;
    UINT32 length = 0;
    if (!IDWriteFontCollection_GetFontFamilyCount(from) ||
        FAILED(IDWriteFontCollection_GetFontFamily(from, 0, &out)))
        return NULL;
    if (SUCCEEDED(IDWriteFontFamily_GetFamilyNames(out, &names)) &&
        SUCCEEDED(IDWriteLocalizedStrings_GetStringLength(names, 0, &length)) &&
        (*name = calloc((size_t)length + 1, sizeof(**name))))
        IDWriteLocalizedStrings_GetString(names, 0, *name, length + 1);
    RELEASE(IDWriteLocalizedStrings, names);
    if (!*name) RELEASE(IDWriteFontFamily, out);
    return out;
}

bool vv_font_known(VvFonts *f, const char *wanted) {
    WCHAR *name;
    IDWriteFontCollection *from;
    IDWriteFontFamily *found = named(f, wanted, &name, &from);
    free(name);
    if (!found) return false;
    IDWriteFontFamily_Release(found);
    return true;
}

static IDWriteFontFace *open(IDWriteFontFamily *group, const WinFace *face) {
    IDWriteFont *font = NULL;
    IDWriteFontFace *out = NULL;
    if (SUCCEEDED(IDWriteFontFamily_GetFirstMatchingFont(group, (DWRITE_FONT_WEIGHT)face->weight,
            DWRITE_FONT_STRETCH_NORMAL, face->italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL,
            &font)) && FAILED(IDWriteFont_CreateFontFace(font, &out)))
        out = NULL;
    RELEASE(IDWriteFont, font);
    return out;
}

static bool cover(IDWriteFontFallbackBuilder *builder, IDWriteFontFamily *group, const WinFace *face,
                  const WCHAR *name, IDWriteFontCollection *from) {
    IDWriteFontFace *plain = open(group, face);
    IDWriteFontFace1 *one = NULL;
    DWRITE_UNICODE_RANGE *ranges = NULL;
    UINT32 count = 0;
    bool ok = plain && SUCCEEDED(IDWriteFontFace_QueryInterface(plain, &IID_IDWriteFontFace1, (void **)&one));
    if (ok) IDWriteFontFace1_GetUnicodeRanges(one, 0, NULL, &count);
    ok = ok && count && count < 65536 && (ranges = malloc(count * sizeof(*ranges))) &&
        SUCCEEDED(IDWriteFontFace1_GetUnicodeRanges(one, count, ranges, &count)) &&
        SUCCEEDED(IDWriteFontFallbackBuilder_AddMapping(builder, ranges, count, &name,
        1, from, NULL, NULL, 1));
    free(ranges);
    RELEASE(IDWriteFontFace1, one);
    RELEASE(IDWriteFontFace, plain);
    return ok;
}

static void help(const VvFonts *f, const VvFamily *names, unsigned count, WinFace *face) {
    IDWriteFontFallbackBuilder *builder = NULL;
    IDWriteFontFallback *usual = NULL, *made = NULL;
    IDWriteTextFormat1 *format = NULL;
    bool any = false;
    if (!count || FAILED(IDWriteFactory5_CreateFontFallbackBuilder(f->factory, &builder))) return;
    for (unsigned i = 0; i < count; ++i) {
        WCHAR *name;
        IDWriteFontCollection *from;
        IDWriteFontFamily *group = named(f, names[i].name, &name, &from);
        if (group) any |= cover(builder, group, face, name, from);
        RELEASE(IDWriteFontFamily, group);
        free(name);
    }
    if (any && SUCCEEDED(IDWriteFactory5_GetSystemFontFallback(f->factory, &usual)) &&
        SUCCEEDED(IDWriteFontFallbackBuilder_AddMappings(builder, usual)) &&
        SUCCEEDED(IDWriteFontFallbackBuilder_CreateFontFallback(builder, &made)) &&
        SUCCEEDED(IDWriteTextFormat_QueryInterface(face->format, &IID_IDWriteTextFormat1, (void **)&format)))
        IDWriteTextFormat1_SetFontFallback(format, made);
    RELEASE(IDWriteTextFormat1, format);
    RELEASE(IDWriteFontFallback, made);
    RELEASE(IDWriteFontFallback, usual);
    RELEASE(IDWriteFontFallbackBuilder, builder);
}

static void equip(const VvFonts *f, const char *text, WinFace *face) {
    VvFeature wanted[VV_FEATURES];
    const unsigned count = vv_font_features(text, wanted);
    static const uint32_t usual[] = {0x6c696761, 0x636c6967, 0x63616c74};
    if (!count || FAILED(IDWriteFactory5_CreateTypography(f->factory, &face->features))) return;
    for (unsigned i = 0; i < 3; ++i) {
        bool given = false;
        for (unsigned k = 0; k < count; ++k) given |= wanted[k].tag == usual[i];
        const uint32_t t = usual[i];
        const DWRITE_FONT_FEATURE on = {DWRITE_MAKE_OPENTYPE_TAG(t >> 24, t >> 16 & 255,
            t >> 8 & 255, t & 255), 1};
        if (!given) IDWriteTypography_AddFontFeature(face->features, on);
    }
    for (unsigned i = 0; i < count; ++i) {
        const uint32_t t = wanted[i].tag;
        const DWRITE_FONT_FEATURE one = {DWRITE_MAKE_OPENTYPE_TAG(t >> 24, t >> 16 & 255, t >> 8 & 255,
            t & 255), wanted[i].value};
        IDWriteTypography_AddFontFeature(face->features, one);
        if (t == 0x6b65726e) face->loose = !wanted[i].value;
    }
}

bool win_choose(const VvFonts *f, const VvWish *w, WinFace *face) {
    VvFamily names[VV_FAMILIES];
    const unsigned count = vv_font_families(w->family, names);
    unsigned next = 0;
    IDWriteFontFamily *group = NULL;
    IDWriteFontCollection *from = NULL;
    while (!group && next < count) group = named(f, names[next++].name, &face->family, &from);
    if (!group) group = named(f, VV_SANS, &face->family, &from);
    if (!group) { from = f->system; group = any(from, &face->family); }
    if (!group) return false;
    face->collection = from;
    IDWriteFontCollection_AddRef(from);
    face->face = open(group, face);
    IDWriteFontFamily_Release(group);
    if (!face->face ||
            FAILED(IDWriteFactory5_CreateTextFormat(f->factory, face->family, from,
            (DWRITE_FONT_WEIGHT)face->weight, face->italic ? DWRITE_FONT_STYLE_ITALIC :
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, face->pixels, f->locale, &face->format)) ||
            FAILED(IDWriteTextFormat_SetWordWrapping(face->format, DWRITE_WORD_WRAPPING_NO_WRAP)))
        return false;
    help(f, names + next, count - next, face);
    equip(f, w->features, face);
    return true;
}
#else
typedef int vivid_choose_win_unused;
#endif
