#if defined(_WIN32)
#include "font.h"

#include <d2d1.h>

typedef struct { ID2D1SimplifiedGeometrySink base; VividPath *path; } Sink;

#define SELF ID2D1SimplifiedGeometrySink *self
static VividPath *path(SELF) { return ((Sink *)self)->path; }

static HRESULT STDMETHODCALLTYPE query(IUnknown *self, REFIID id, void **out) {
    if (IsEqualIID(id, &IID_IUnknown) || IsEqualIID(id, &IID_ID2D1SimplifiedGeometrySink)) {
        *out = self;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

/* The sink lives on the stack for one call. */
static ULONG STDMETHODCALLTYPE hold(IUnknown *self) { (void)self; return 1; }
static void STDMETHODCALLTYPE mode(SELF, D2D1_FILL_MODE fill) { (void)self; (void)fill; }
static void STDMETHODCALLTYPE flags(SELF, D2D1_PATH_SEGMENT segment) { (void)self; (void)segment; }
static void STDMETHODCALLTYPE start(SELF, D2D1_POINT_2F at, D2D1_FIGURE_BEGIN begin) {
    (void)begin;
    vivid_path_move(path(self), at.x, at.y);
}

static void STDMETHODCALLTYPE lines(SELF, const D2D1_POINT_2F *p, UINT count) {
    for (UINT i = 0; i < count; ++i) vivid_path_line(path(self), p[i].x, p[i].y);
}

static void STDMETHODCALLTYPE curves(SELF, const D2D1_BEZIER_SEGMENT *b, UINT count) {
    for (UINT i = 0; i < count; ++i)
        vivid_path_cubic(path(self), b[i].point1.x, b[i].point1.y, b[i].point2.x, b[i].point2.y,
            b[i].point3.x, b[i].point3.y);
}

static void STDMETHODCALLTYPE finish(SELF, D2D1_FIGURE_END end) { (void)end; vivid_path_close(path(self)); }
static HRESULT STDMETHODCALLTYPE done(SELF) { (void)self; return S_OK; }

static const ID2D1SimplifiedGeometrySinkVtbl methods = {
    {query, hold, hold}, mode, flags, start, lines, curves, finish, done
};

bool vv_font_outline(VvFonts *f, unsigned id, uint32_t glyph, VividPath *to) {
    if (id >= f->count) return false;
    const WinFace *face = &f->faces[id];
    if (win_colored(f, face, glyph)) return false;
    const UINT16 index = (UINT16)glyph;
    const FLOAT advance = 0;
    const DWRITE_GLYPH_OFFSET offset = {0, 0};
    Sink sink = {{&methods}, to};
    return SUCCEEDED(IDWriteFontFace_GetGlyphRunOutline(face->face, face->pixels, &index, &advance, &offset,
        1, FALSE, FALSE, (IDWriteGeometrySink *)&sink.base));
}
#else
typedef int vivid_outline_win_unused;
#endif
