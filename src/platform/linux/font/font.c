#if defined(__linux__)
#include "font.h"

#include FT_MULTIPLE_MASTERS_H
#include <fontconfig/fcfreetype.h>
#include <hb-ot.h>

VvFonts *vv_fonts_create(void) {
    VvFonts *f = calloc(1, sizeof(*f));
    if (!f) return NULL;
    f->config = FcConfigReference(NULL);
    f->buffer = hb_buffer_create();
    if (FT_Init_FreeType(&f->library) || !f->config || !hb_buffer_allocation_successful(f->buffer)) {
        vv_fonts_destroy(f);
        return NULL;
    }
    return f;
}

void vv_fonts_destroy(VvFonts *f) {
    if (!f) return;
    font_faces_free(f);
    font_match_free(f);
    for (unsigned i = 0; i < f->added_count; ++i) {
        FcPatternDestroy(f->added[i].pattern);
        if (!i || f->added[i].data != f->added[i - 1].data) free(f->added[i].data);
    }
    if (f->library) FT_Done_FreeType(f->library);
    hb_buffer_destroy(f->buffer);
    if (f->config) FcConfigDestroy(f->config);
    free(f->added);
    free(f->pixels);
    free(f->letters);
    free(f->spans);
    free(f);
}

static void equip(Face *face, const char *text) {
    VvFeature wanted[VV_FEATURES];
    const unsigned count = vv_font_features(text, wanted);
    if (!count || !(face->features = malloc(count * sizeof(*face->features)))) return;
    for (unsigned i = 0; i < count; ++i)
        face->features[i] = (hb_feature_t){wanted[i].tag, wanted[i].value, HB_FEATURE_GLOBAL_START,
            HB_FEATURE_GLOBAL_END};
    face->feature_count = count;
}

unsigned vv_font_open(VvFonts *f, const VvWish *wish) {
    const uint64_t key = vv_font_key(wish);
    const unsigned found = font_find(f, key);
    if (found != FONT_NONE) return found;
    const unsigned style = font_style(f, wish);
    char axes[32];
    FcPattern *match = font_match(f, style, axes);
    if (!match) return 0;
    const unsigned face = font_face(f, key, match, *axes ? axes : NULL, style, vv_font_pixels(wish));
    if (!*axes) FcPatternDestroy(match);
    if (face == FONT_NONE) return 0;
    equip(&f->faces[face], wish->features);
    return face;
}

static float metric(const Face *face, hb_ot_metrics_tag_t tag, float missing) {
    hb_position_t v;
    return hb_ot_metrics_get_position(face->font, tag, &v) && v ? (float)v / 64 : missing;
}

void vv_font_metrics(VvFonts *f, unsigned id, VvFontMetrics *m) {
    *m = (VvFontMetrics){0};
    if (id >= f->face_count) return;
    const Face *face = &f->faces[id];
    hb_font_extents_t e = {0};
    hb_font_get_h_extents(face->font, &e);
    *m = (VvFontMetrics){(float)e.ascender / 64, (float)-e.descender / 64,
                         -metric(face, HB_OT_METRICS_TAG_UNDERLINE_OFFSET, -face->px / 10),
                         metric(face, HB_OT_METRICS_TAG_UNDERLINE_SIZE, face->px / 20),
                         metric(face, HB_OT_METRICS_TAG_X_HEIGHT, face->px / 2)};
}

void vv_font_detail(VvFonts *f, unsigned id, VvFontDetail *d) {
    *d = (VvFontDetail){0};
    if (id >= f->face_count) return;
    const Face *face = &f->faces[id];
    hb_font_extents_t e = {0};
    hb_font_get_h_extents(face->font, &e);
    *d = (VvFontDetail){.strike = metric(face, HB_OT_METRICS_TAG_STRIKEOUT_OFFSET, face->px / 4),
                        .below = metric(face, HB_OT_METRICS_TAG_SUBSCRIPT_EM_Y_OFFSET, face->px * 0.2f),
                        .above = metric(face, HB_OT_METRICS_TAG_SUPERSCRIPT_EM_Y_OFFSET, face->px * 0.4f),
                        .cap = metric(face, HB_OT_METRICS_TAG_CAP_HEIGHT, face->px * 0.7f),
                        .gap = (float)e.line_gap / 64};
}

static void *copy(const void *data, size_t bytes) {
    uint8_t *out = bytes && bytes <= INT32_MAX ? malloc(sizeof(max_align_t) + bytes) : NULL;
    if (!out) return NULL;
    memcpy(out, &bytes, sizeof(bytes));
    memcpy(out + sizeof(max_align_t), data, bytes);
    return out;
}

bool vv_font_add(VvFonts *f, const void *data, size_t bytes) {
    uint8_t *own = data ? copy(data, bytes) : NULL;
    unsigned count = 0;
    for (int i = 0, faces = 1; own && i < faces && i < 256; ++i) {
        FT_Face face;
        if (FT_New_Memory_Face(f->library, own + sizeof(max_align_t), (FT_Long)bytes, i, &face)) break;
        faces = (int)face->num_faces;
        FcPattern *pattern = FcFreeTypeQueryFace(face, (const FcChar8 *)"", (unsigned)i, NULL);
        FT_Done_Face(face);
        if (!pattern) continue;
        if (!vv_reserve((void **)&f->added, &f->added_capacity, (size_t)f->added_count + 1,
                sizeof(Added), 4096)) {
            FcPatternDestroy(pattern);
            break;
        }
        f->added[f->added_count++] = (Added){own, pattern};
        count++;
    }
    if (!count) free(own);
    return count > 0;
}

static int alphabetical(const void *a, const void *b) {
    return FcStrCmpIgnoreCase(*(const FcChar8 *const *)a, *(const FcChar8 *const *)b);
}

void vv_font_names(VvFonts *f, VividFontName each, void *context) {
    FcPattern *any = FcPatternCreate();
    FcObjectSet *want = FcObjectSetBuild(FC_FAMILY, (char *)NULL);
    FcFontSet *set = any && want ? FcFontList(f->config, any, want) : NULL;
    const FcChar8 **names = set && set->nfont ? calloc((size_t)set->nfont, sizeof(*names)) : NULL;
    size_t count = 0;
    for (int i = 0; names && i < set->nfont; ++i) {
        FcChar8 *name;
        if (FcPatternGetString(set->fonts[i], FC_FAMILY, 0, &name) == FcResultMatch) names[count++] = name;
    }
    if (count) qsort(names, count, sizeof(*names), alphabetical);
    for (size_t i = 0; i < count; ++i)
        if (!i || FcStrCmpIgnoreCase(names[i], names[i - 1])) each((const char *)names[i], context);
    free(names);
    if (set) FcFontSetDestroy(set);
    if (want) FcObjectSetDestroy(want);
    if (any) FcPatternDestroy(any);
}
#else
typedef int vivid_font_linux_unused;
#endif
