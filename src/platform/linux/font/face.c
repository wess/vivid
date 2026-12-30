#if defined(__linux__)
#include "font.h"

#include FT_MULTIPLE_MASTERS_H
#include <hb-ft.h>

enum { FACES = 65535, SOURCES = 65535 };

static unsigned *slot(const VvFonts *f, uint64_t key) {
    const unsigned mask = f->slot_capacity - 1;
    for (unsigned i = (unsigned)vv_mix(key) & mask;; i = (i + 1) & mask)
        if (!f->slots[i] || f->faces[f->slots[i] - 1].key == key) return &f->slots[i];
}

unsigned font_find(const VvFonts *f, uint64_t key) {
    const unsigned found = f->slot_capacity ? *slot(f, key) : 0;
    return found ? found - 1 : FONT_NONE;
}

static bool grow(VvFonts *f) {
    if ((f->face_count + 1) * 2 > f->slot_capacity) {
        const unsigned capacity = f->slot_capacity ? f->slot_capacity * 2 : 64;
        unsigned *slots = calloc(capacity, sizeof(*slots));
        if (!slots) return false;
        free(f->slots);
        f->slots = slots;
        f->slot_capacity = capacity;
        for (unsigned i = 0; i < f->face_count; ++i) *slot(f, f->faces[i].key) = i + 1;
    }
    return vv_reserve((void **)&f->faces, &f->face_capacity, (size_t)f->face_count + 1, sizeof(Face), FACES);
}

static unsigned parse(const char *axes, hb_variation_t out[16]) {
    unsigned count = 0;
    while (axes && *axes && count < 16) {
        const size_t n = strcspn(axes, ",");
        if (n < 128 && hb_variation_from_string(axes, (int)n, &out[count])) count++;
        axes += n + (axes[n] == ',');
    }
    return count;
}

static void vary(FT_Library library, FT_Face face, const char *axes) {
    hb_variation_t wanted[16];
    const unsigned count = parse(axes, wanted);
    FT_MM_Var *all = NULL;
    if (!count || FT_Get_MM_Var(face, &all)) return;
    FT_Fixed at[16] = {0};
    const unsigned n = all->num_axis < 16 ? all->num_axis : 16;
    for (unsigned i = 0; i < n; ++i) {
        at[i] = all->axis[i].def;
        for (unsigned k = 0; k < count; ++k) if (wanted[k].tag == all->axis[i].tag) {
            const FT_Fixed v = (FT_Fixed)(wanted[k].value * 65536);
            at[i] = v < all->axis[i].minimum ? all->axis[i].minimum :
                v > all->axis[i].maximum ? all->axis[i].maximum : v;
        }
    }
    FT_Set_Var_Design_Coordinates(face, n, at);
    FT_Done_MM_Var(library, all);
}

static const Added *owner(const VvFonts *f, const FcPattern *pattern) {
    for (unsigned i = 0; i < f->added_count; ++i) if (f->added[i].pattern == pattern) return &f->added[i];
    return NULL;
}

static unsigned source(VvFonts *f, const FcPattern *pattern, const char *axes) {
    FcChar8 *file = NULL;
    int index = 0;
    const Added *added = owner(f, pattern);
    FcPatternGetInteger(pattern, FC_INDEX, 0, &index);
    if (!added && FcPatternGetString(pattern, FC_FILE, 0, &file) != FcResultMatch) return FONT_NONE;
    if (!axes && FcPatternGetString(pattern, FC_FONT_VARIATIONS, 0, (FcChar8 **)&axes) != FcResultMatch)
        axes = NULL;
    const char *name = added ? "" : (const char *)file;
    uint64_t key = vv_hash(vv_hash((uint64_t)(unsigned)index, name, strlen(name)), axes ? axes : "",
        axes ? strlen(axes) : 0);
    if (added) key = vv_mix(key ^ (uint64_t)(uintptr_t)added->data);
    for (unsigned i = 0; i < f->source_count; ++i) if (f->sources[i].key == key) return i;
    if (!vv_reserve((void **)&f->sources, &f->source_capacity, (size_t)f->source_count + 1,
        sizeof(Source), SOURCES))
        return FONT_NONE;
    Source s = {.key = key};
    size_t bytes = 0;
    if (added) memcpy(&bytes, added->data, sizeof(bytes));
    if (added ? FT_New_Memory_Face(f->library, (const FT_Byte *)added->data + sizeof(max_align_t),
            (FT_Long)bytes, index, &s.face) : FT_New_Face(f->library, name, index, &s.face)) return FONT_NONE;
    if (axes && FT_HAS_MULTIPLE_MASTERS(s.face)) {
        const size_t n = strlen(axes) + 1;
        s.axes = malloc(n);
        if (s.axes) memcpy(s.axes, axes, n);
        vary(f->library, s.face, axes);
    }
    s.shaper = hb_ft_face_create_referenced(s.face);
    f->sources[f->source_count] = s;
    return f->source_count++;
}

static bool resize(const FT_Face face, float px, float *ratio) {
    *ratio = 1;
    if (FT_IS_SCALABLE(face)) return !FT_Set_Char_Size(face, 0, (FT_F26Dot6)lroundf(px * 64), 72, 72);
    int best = -1;
    for (int i = 0; i < face->num_fixed_sizes; ++i) {
        const FT_Pos at = face->available_sizes[i].y_ppem,
            old = best < 0 ? 0 : face->available_sizes[best].y_ppem;
        if (best < 0 || (old < px * 64 ? at > old : at >= px * 64 && at < old)) best = i;
    }
    if (best < 0 || face->available_sizes[best].y_ppem <= 0 || FT_Select_Size(face, best)) return false;
    *ratio = px * 64 / (float)face->available_sizes[best].y_ppem;
    return true;
}

static Synthetic synthetic(const FcPattern *pattern) {
    Synthetic s = {.slant = {0x10000, 0, 0, 0x10000}};
    FcBool on = FcFalse;
    FcMatrix *m = NULL;
    int hint = FC_HINT_SLIGHT;
    if (FcPatternGetBool(pattern, FC_EMBOLDEN, 0, &on) == FcResultMatch) s.bold = on;
    if (FcPatternGetMatrix(pattern, FC_MATRIX, 0, &m) == FcResultMatch && m) {
        s.slant = (FT_Matrix){(FT_Fixed)(m->xx * 65536), (FT_Fixed)(m->xy * 65536),
                              (FT_Fixed)(m->yx * 65536), (FT_Fixed)(m->yy * 65536)};
        s.slanted = m->xy != 0 || m->yx != 0 || m->xx != 1 || m->yy != 1;
    }
    FcPatternGetInteger(pattern, FC_HINT_STYLE, 0, &hint);
    if (FcPatternGetBool(pattern, FC_HINTING, 0, &on) == FcResultMatch && !on) hint = FC_HINT_NONE;
    s.unhinted = hint == FC_HINT_NONE;
    return s;
}

unsigned font_face(VvFonts *f, uint64_t key, const FcPattern *pattern, const char *axes,
                   unsigned style, float px) {
    const unsigned at = source(f, pattern, axes);
    if (at == FONT_NONE) return FONT_NONE;
    const Synthetic look = synthetic(pattern);
    if (!key) {
        const struct { float px; unsigned source, bold, slanted; } id = {px, at, look.bold, look.slanted};
        key = vv_hash(29, &id, sizeof(id)) & ~UINT64_C(1);
        const unsigned found = font_find(f, key);
        if (found != FONT_NONE) return found;
    }
    if (!grow(f)) return FONT_NONE;
    const Source *s = &f->sources[at];
    Face face = {.key = key, .source = at, .style = style, .px = px, .synthetic = look};
    if (FT_New_Size(s->face, &face.size)) return FONT_NONE;
    if (FT_Activate_Size(face.size) || !resize(s->face, px, &face.ratio)) {
        FT_Done_Size(face.size);
        return FONT_NONE;
    }
    face.font = hb_font_create(s->shaper);
    const int scale = (int)lroundf(px * 64);
    hb_font_set_scale(face.font, scale, scale);
    hb_variation_t axis[16];
    const unsigned instance = (unsigned)s->face->face_index >> 16 & 0x7fff, count = parse(s->axes, axis);
    if (instance) hb_font_set_var_named_instance(face.font, instance - 1);
    if (count) hb_font_set_variations(face.font, axis, count);
    f->faces[f->face_count] = face;
    *slot(f, key) = ++f->face_count;
    return f->face_count - 1;
}

bool font_has(const VvFonts *f, unsigned face, uint32_t code) {
    hb_codepoint_t glyph;
    return hb_font_get_nominal_glyph(f->faces[face].font, code, &glyph);
}

void font_faces_free(VvFonts *f) {
    for (unsigned i = 0; i < f->face_count; ++i) {
        hb_font_destroy(f->faces[i].font);
        FT_Done_Size(f->faces[i].size);
        free(f->faces[i].features);
    }
    for (unsigned i = 0; i < f->source_count; ++i) {
        hb_face_destroy(f->sources[i].shaper);
        FT_Done_Face(f->sources[i].face);
        free(f->sources[i].axes);
    }
    free(f->faces);
    free(f->sources);
    free(f->slots);
}
#else
typedef int vivid_face_linux_unused;
#endif
