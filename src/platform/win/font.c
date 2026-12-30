#if defined(_WIN32)
#include "font.h"

enum { FACES = 65535 };

VvFonts *vv_fonts_create(void) {
    VvFonts *f = calloc(1, sizeof(*f));
    if (!f) return NULL;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, &IID_IDWriteFactory5,
            (IUnknown **)&f->factory)) ||
            FAILED(IDWriteFactory_GetSystemFontCollection((IDWriteFactory *)f->factory, &f->system, FALSE))) {
        fputs("DirectWrite is missing or too old\n", stderr);
        vv_fonts_destroy(f);
        return NULL;
    }
    if (!GetUserDefaultLocaleName(f->locale, LOCALE_NAME_MAX_LENGTH)) lstrcpynW(f->locale, L"en-us", 8);
    return f;
}

static void drop(WinFace *face) {
    RELEASE(IDWriteFontFace, face->face);
    RELEASE(IDWriteFontFace4, face->images);
    RELEASE(IDWriteTextFormat, face->format);
    RELEASE(IDWriteTypography, face->features);
    RELEASE(IDWriteFontCollection, face->collection);
    free(face->family);
}

void vv_fonts_destroy(VvFonts *f) {
    if (!f) return;
    for (unsigned i = 0; i < f->count; ++i) drop(&f->faces[i]);
    for (unsigned i = 0; i < f->file_count; ++i) IDWriteFontFile_Release(f->files[i]);
    RELEASE(IDWriteFontCollection, f->added);
    RELEASE(IDWriteFontCollection, f->system);
    if (f->loader) {
        IDWriteFactory5_UnregisterFontFileLoader(f->factory, (IDWriteFontFileLoader *)f->loader);
        IDWriteInMemoryFontFileLoader_Release(f->loader);
    }
    RELEASE(IDWriteFactory5, f->factory);
    free(f->files);
    free(f->faces);
    free(f->slots);
    free(f->units);
    free(f->map);
    free(f->pixels);
    free(f->layer);
    free(f);
}

static unsigned *slot(const VvFonts *f, uint64_t key) {
    const unsigned mask = f->slot_capacity - 1;
    for (unsigned i = (unsigned)vv_mix(key) & mask;; i = (i + 1) & mask)
        if (!f->slots[i] || f->faces[f->slots[i] - 1].key == key) return &f->slots[i];
}

static bool find(const VvFonts *f, uint64_t key, unsigned *id) {
    const unsigned found = f->slot_capacity ? *slot(f, key) : 0;
    if (found) *id = found - 1;
    return found != 0;
}

static bool add(VvFonts *f, WinFace face, unsigned *id) {
    if ((f->count + 1) * 2 > f->slot_capacity) {
        const unsigned capacity = f->slot_capacity ? f->slot_capacity * 2 : 64;
        unsigned *slots = calloc(capacity, sizeof(*slots));
        if (!slots) { drop(&face); return false; }
        free(f->slots);
        f->slots = slots;
        f->slot_capacity = capacity;
        for (unsigned i = 0; i < f->count; ++i) *slot(f, f->faces[i].key) = i + 1;
    }
    if (!vv_reserve((void **)&f->faces, &f->capacity, (size_t)f->count + 1, sizeof(*f->faces), FACES)) {
        drop(&face);
        return false;
    }
    IDWriteFontFace2 *two = NULL;
    if (SUCCEEDED(IDWriteFontFace_QueryInterface(face.face, &IID_IDWriteFontFace2, (void **)&two))) {
        face.color = IDWriteFontFace2_IsColorFont(two);
        IDWriteFontFace2_Release(two);
    }
    if (FAILED(IDWriteFontFace_QueryInterface(face.face, &IID_IDWriteFontFace4, (void **)&face.images)))
        face.images = NULL;
    f->faces[f->count] = face;
    *slot(f, face.key) = ++f->count;
    *id = f->count - 1;
    return true;
}

static uint64_t identity(IDWriteFontFace *face, float pixels) {
    const struct { float pixels; unsigned index, simulations; } style = {
        pixels, IDWriteFontFace_GetIndex(face), (unsigned)IDWriteFontFace_GetSimulations(face)};
    uint64_t key = vv_hash(29, &style, sizeof(style));
    IDWriteFontFile *file = NULL;
    UINT32 count = 1, size = 0;
    const void *name = NULL;
    if (SUCCEEDED(IDWriteFontFace_GetFiles(face, &count, &file)) && file) {
        if (SUCCEEDED(IDWriteFontFile_GetReferenceKey(file, &name, &size)) && name)
            key = vv_hash(key, name, size);
        IDWriteFontFile_Release(file);
    } else key = vv_hash(key, &face, sizeof(face));
    IDWriteFontFace5 *five = NULL;
    if (SUCCEEDED(IDWriteFontFace_QueryInterface(face, &IID_IDWriteFontFace5, (void **)&five))) {
        DWRITE_FONT_AXIS_VALUE axes[16];
        const UINT32 used = IDWriteFontFace5_GetFontAxisValueCount(five);
        if (used && used <= 16 && SUCCEEDED(IDWriteFontFace5_GetFontAxisValues(five, axes, used)))
            key = vv_hash(key, axes, used * sizeof(*axes));
        IDWriteFontFace5_Release(five);
    }
    return key & ~UINT64_C(1);
}

bool win_face_of(VvFonts *f, IDWriteFontFace *face, float pixels, unsigned *id) {
    WinSeen *seen = &f->seen[vv_mix((uint64_t)(uintptr_t)face) % 64];
    if (seen->face == face && seen->pixels == pixels) { *id = seen->id; return true; }
    const uint64_t key = identity(face, pixels);
    if (!find(f, key, id)) {
        IDWriteFontFace_AddRef(face);
        if (!add(f, (WinFace){.key = key, .face = face, .pixels = pixels}, id)) return false;
    }
    /* Only an address that the table keeps alive can't come back as another font. */
    if (f->faces[*id].face == face) *seen = (WinSeen){face, pixels, *id};
    return true;
}

unsigned vv_font_open(VvFonts *f, const VvWish *w) {
    const uint64_t key = vv_font_key(w);
    unsigned id = 0;
    if (find(f, key, &id)) return id;
    WinFace face = {.key = key, .weight = w->weight < 1 ? 400 : w->weight > 950 ? 950 : w->weight,
        .italic = w->italic, .pixels = vv_font_pixels(w)};
    if (win_choose(f, w, &face)) return add(f, face, &id) ? id : 0;
    drop(&face);
    return 0;
}

void vv_font_metrics(VvFonts *f, unsigned id, VvFontMetrics *m) {
    *m = (VvFontMetrics){0};
    if (id >= f->count) return;
    DWRITE_FONT_METRICS d;
    IDWriteFontFace_GetMetrics(f->faces[id].face, &d);
    const float unit = d.designUnitsPerEm ? f->faces[id].pixels / d.designUnitsPerEm : 0;
    *m = (VvFontMetrics){d.ascent * unit, d.descent * unit, (float)-d.underlinePosition * unit,
                         d.underlineThickness * unit, d.xHeight * unit};
}

static float table(const uint8_t *os2, UINT32 size, UINT32 at, float unit, float missing) {
    const int v = os2 && size >= at + 2 ? (int16_t)(os2[at] << 8 | os2[at + 1]) : 0;
    return v ? (float)v * unit : missing;
}

void vv_font_detail(VvFonts *f, unsigned id, VvFontDetail *out) {
    *out = (VvFontDetail){0};
    if (id >= f->count) return;
    IDWriteFontFace *face = f->faces[id].face;
    DWRITE_FONT_METRICS d;
    IDWriteFontFace_GetMetrics(face, &d);
    const float px = f->faces[id].pixels, unit = d.designUnitsPerEm ? px / d.designUnitsPerEm : 0;
    const void *data = NULL;
    void *context = NULL;
    UINT32 size = 0;
    BOOL exists = FALSE;
    if (FAILED(IDWriteFontFace_TryGetFontTable(face, DWRITE_MAKE_OPENTYPE_TAG('O', 'S', '/', '2'), &data,
            &size, &context, &exists)))
        exists = FALSE;
    const uint8_t *const os2 = exists ? data : NULL;
    *out = (VvFontDetail){.strike = d.strikethroughPosition ? d.strikethroughPosition * unit : d.xHeight *
        unit / 2, .below = table(os2, size, 16, unit, px * 0.2f),
        .above = table(os2, size, 24, unit, px * 0.4f), .cap = d.capHeight * unit, .gap = d.lineGap * unit};
    if (exists) IDWriteFontFace_ReleaseFontTable(face, context);
}

static bool collect(VvFonts *f) {
    IDWriteFontSetBuilder1 *builder = NULL;
    IDWriteFontSet *set = NULL;
    IDWriteFontCollection1 *next = NULL;
    HRESULT hr = IDWriteFactory5_CreateFontSetBuilder(f->factory, &builder);
    for (unsigned i = 0; SUCCEEDED(hr) && i < f->file_count; ++i)
        hr = IDWriteFontSetBuilder1_AddFontFile(builder, f->files[i]);
    if (SUCCEEDED(hr)) hr = IDWriteFontSetBuilder1_CreateFontSet(builder, &set);
    if (SUCCEEDED(hr)) hr = IDWriteFactory5_CreateFontCollectionFromFontSet(f->factory, set, &next);
    RELEASE(IDWriteFontSet, set);
    RELEASE(IDWriteFontSetBuilder1, builder);
    if (FAILED(hr)) return false;
    RELEASE(IDWriteFontCollection, f->added);
    f->added = (IDWriteFontCollection *)next;
    return true;
}

bool vv_font_add(VvFonts *f, const void *data, size_t bytes) {
    if (bytes > UINT32_MAX) return false;
    if (!f->loader) {
        if (FAILED(IDWriteFactory5_CreateInMemoryFontFileLoader(f->factory, &f->loader))) return false;
        if (FAILED(IDWriteFactory5_RegisterFontFileLoader(f->factory, (IDWriteFontFileLoader *)f->loader))) {
            RELEASE(IDWriteInMemoryFontFileLoader, f->loader);
            return false;
        }
    }
    IDWriteFontFile *file = NULL;
    BOOL supported = FALSE;
    DWRITE_FONT_FILE_TYPE kind;
    DWRITE_FONT_FACE_TYPE face;
    UINT32 faces = 0;
    /* Without an owner, the loader copies the data. */
    if (FAILED(IDWriteInMemoryFontFileLoader_CreateInMemoryFontFileReference(f->loader,
        (IDWriteFactory *)f->factory, data, (UINT32)bytes, NULL, &file)))
        return false;
    if (FAILED(IDWriteFontFile_Analyze(file, &supported, &kind, &face, &faces)) || !supported || !faces ||
            !vv_reserve((void **)&f->files, &f->file_capacity, (size_t)f->file_count + 1,
            sizeof(*f->files), 4096)) {
        IDWriteFontFile_Release(file);
        return false;
    }
    f->files[f->file_count++] = file;
    if (collect(f)) return true;
    f->file_count--;
    IDWriteFontFile_Release(file);
    return false;
}

void vv_font_names(VvFonts *f, VividFontName each, void *context) {
    const UINT32 count = IDWriteFontCollection_GetFontFamilyCount(f->system);
    for (UINT32 i = 0; i < count; ++i) {
        IDWriteFontFamily *group = NULL;
        IDWriteLocalizedStrings *names = NULL;
        UINT32 index = 0, length = 0;
        BOOL exists = FALSE;
        if (SUCCEEDED(IDWriteFontCollection_GetFontFamily(f->system, i, &group)) &&
            SUCCEEDED(IDWriteFontFamily_GetFamilyNames(group, &names))) {
            if (FAILED(IDWriteLocalizedStrings_FindLocaleName(names, L"en-us", &index, &exists)) || !exists)
                index = 0;
            WCHAR wide[256];
            char *name = SUCCEEDED(IDWriteLocalizedStrings_GetStringLength(names, index, &length)) &&
                length < 256 && SUCCEEDED(IDWriteLocalizedStrings_GetString(names, index, wide, 256)) ?
                win_utf8(wide, -1) : NULL;
            if (name) each(name, context);
            free(name);
        }
        RELEASE(IDWriteLocalizedStrings, names);
        RELEASE(IDWriteFontFamily, group);
    }
}
#else
typedef int vivid_font_win_unused;
#endif
