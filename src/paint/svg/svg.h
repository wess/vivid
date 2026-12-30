#ifndef VIVID_SVG_H
#define VIVID_SVG_H
#include "../path.h"
#include "document.h"

typedef enum {
    VV_INK_NONE, VV_INK_DEFAULT, VV_INK_COLOR, VV_INK_CURRENT, VV_INK_LINK,
    VV_INK_CONTEXT_FILL, VV_INK_CONTEXT_STROKE
} VvInkKind;
typedef struct {
    uint8_t kind, spare;
    VividColor color;
    VvSlice link;
} VvInk;

typedef enum {
    VV_BASE_AUTO, VV_BASE_TOP, VV_BASE_MIDDLE, VV_BASE_CENTRAL, VV_BASE_BOTTOM, VV_BASE_HANGING, VV_BASE_MATH
} VvBase;
enum { VV_LINE_UNDER = 1, VV_LINE_OVER = 2, VV_LINE_THROUGH = 4 };
typedef struct {
    VvSlice family, shift;
    float letter, word;
    uint16_t weight;
    uint8_t anchor, base, align, lines, drawn;
    bool italic, small, loose, down, rtl, keep;
} VvType;

typedef struct {
    VvMatrix matrix;
    VvInk fill, stroke;
    VividColor color, stop;
    VvSlice clip, mask, dashes;
    float width, miter, dash_offset, font, fill_alpha, stroke_alpha, alpha, stop_alpha;
    float across, down;
    uint8_t cap, join;
    bool even_odd, clip_even_odd, invisible, hidden, stroke_first, pixelated, overflow, alpha_mask;
    VvSlice move, origin, filter, starts, middles, ends;
    VividColor flood, light, back;
    float flood_alpha;
    uint8_t blend;
    uint8_t late;
    bool isolate, crisp, srgb, flooded;
    VvType type;
} VvStyle;

/* Premultiplied pixels, and the part of them that something has touched. */
typedef struct { int left, top, right, bottom; } VvBounds;
typedef struct { uint32_t *pixels; size_t room; VvBounds box, touched; } VvLayer;

typedef struct { float at; float color[4]; } VvStop;
typedef enum { VV_SOURCE_SOLID, VV_SOURCE_LINEAR, VV_SOURCE_RADIAL, VV_SOURCE_PIXELS } VvSourceKind;
typedef enum { VV_SPREAD_PAD, VV_SPREAD_REFLECT, VV_SPREAD_REPEAT } VvSpread;
typedef struct {
    VvSourceKind kind;
    VvSpread spread;
    uint32_t solid;
    VvMatrix from;
    VvStop *stops;
    unsigned stop_count;
    uint32_t *table;
    float cx, cy, r, fx, fy, fr;
    const uint32_t *pixels;
    unsigned width, height;
    uint32_t alpha;
    enum { VV_LINEAR_FILTER, VV_CUBIC_FILTER, VV_NEAREST_FILTER } filter;
    uint32_t *own;
    VvLayer tile;
} VvSource;

typedef struct {
    VividPath *path;
    VvOutline lines, dashes, stroke;
    uint8_t *mask;
    unsigned mask_capacity;
} VvScratch;

typedef struct {
    VvInk fill, stroke;
    VvMatrix matrix;
    float across, down;
    VividRect box;
    bool boxed;
} VvContext;

typedef struct {
    VvHub *hub;
    struct VvLetterBook **book;
    VvSvgDoc *doc;
    VvLayer *to;
    VvScratch *scratch;
    VividRect *measure;
    unsigned depth;
    const VvContext *context;
    unsigned referred;
    float wide, high;
    bool clipping;
    bool masking;
    bool colored;
    bool crisp;
    uint8_t nested;
} VvSvg;

unsigned vv_svg_numbers(VvSlice text, float *out, unsigned count);
VvMatrix vv_svg_transform(const VvSvgDoc *doc, VvSlice text);
typedef enum { VV_OF_WIDTH, VV_OF_HEIGHT, VV_OF_BOTH, VV_OF_ONE } VvAxis;
bool vv_svg_length(VvSlice text, const VvStyle *s, VvAxis axis, float *out);
bool vv_svg_share(VvSlice text, float *out);
bool vv_svg_angle(VvSlice text, float *out);

bool vv_svg_look(VvStyle *s, const VvStyle *parent, VvSvgName name, VvSlice value);
unsigned vv_svg_mode(VvSlice name);
VvMatrix vv_svg_about(const VvSvgDoc *doc, VvSlice transform, VvSlice origin, const VvStyle *s);
VvMatrix vv_svg_local(const VvSvgDoc *doc, unsigned node, VvSvgName name, const VvStyle *s);

bool vv_svg_type(VvStyle *s, const VvStyle *parent, VvSvgName name, VvSlice value);
VvSlice vv_svg_font_size(VvSlice font);
void vv_svg_text(VvSvg *c, unsigned node, const VvStyle *s);
void vv_letter_book_free(struct VvLetterBook *book);

extern const VvStyle vv_svg_initial;
VvInkKind vv_svg_color(VvSlice text, const VvStyle *s, VividColor *out);
VvStyle vv_svg_style(const VvSvgDoc *doc, unsigned node, const VvStyle *parent);
VvStyle vv_svg_inherited(const VvSvgDoc *doc, unsigned node);
float vv_svg_measure(const VvSvg *c, unsigned node, VvSvgName name, const VvStyle *s,
                     VvAxis axis, float otherwise);
bool vv_svg_box(VvSlice text, VividRect *out);
VvMatrix vv_svg_fit(VividRect box, VvSlice aspect, VividRect into);
VvMatrix vv_box_matrix(VividRect box);
VividRect vv_map_box(VvMatrix m, VividRect box);

bool vv_svg_fits(const VvSvgDoc *doc, unsigned node);
void vv_svg_draw(VvSvg *c, VvMatrix m, float w, float h);
void vv_svg_element(VvSvg *c, unsigned node, const VvStyle *parent);
void vv_svg_contents(VvSvg *c, unsigned node, const VvStyle *s);
void vv_svg_children(VvSvg *c, unsigned node, const VvStyle *s);
bool vv_svg_bounds(VvSvg *c, unsigned node, const VvStyle *s, VividRect *out);
void vv_svg_include(VividRect *all, VividRect r);
void vv_svg_port(VvSvg *c, unsigned node, const VvStyle *s);
bool vv_svg_outline(const VvSvg *c, unsigned node, const VvStyle *s, VividPath *path);
void vv_svg_shape(VvSvg *c, unsigned node, const VvStyle *s);
void vv_svg_ink(VvSvg *c, const VvStyle *s, const VividPath *path, const VividRect *whole);
void vv_svg_image(VvSvg *c, unsigned node, const VvStyle *s);
void vv_svg_picture_in(VvSvg *c, unsigned node, const VvStyle *s, const VividRect *port);
void vv_svg_pixels(VvSvg *c, const VvStyle *s, const uint32_t *pixels, unsigned w, unsigned h,
                   VvMatrix m, VividRect shown);
void vv_scratch_free(VvScratch *scratch);

void vv_svg_marked(VvSvg *c, const VvStyle *s, const VividPath *path);
static inline bool vv_has_markers(const VvStyle *s) { return s->starts.n || s->middles.n || s->ends.n; }
VvContext vv_svg_context(const VvSvg *c, const VvStyle *s, VvMatrix m, const VividRect *box);
bool vv_svg_borrowed(VvSvg *c, VvInkKind kind, const VvStyle *s, float alpha, VvSource *out);

bool vv_layer_open(VvSvg *c, VvBounds box, VvLayer *layer);
void vv_layer_close(VvSvg *c, VvLayer *layer);
void vv_layer_multiply(VvSvg *c, VvLayer *layer, const VvLayer *by, bool luminance);
void vv_layer_blend(VvSvg *c, const VvLayer *from, float alpha);
void vv_layer_mix(VvSvg *c, const VvLayer *from, float alpha, unsigned mode);
uint32_t vv_mode_pixel(unsigned mode, uint32_t over, uint32_t below);
static inline int64_t vv_mode_cost(unsigned mode) { return mode == 9 ? 22 : 11; }
bool vv_box_covers(VvMatrix m, VividRect rect, VvBounds box);
void vv_layer_trim(VvSvg *c, VvLayer *layer, VvMatrix m, VividRect rect);
void vv_layer_paint(VvSvg *c, const VvOutline *o, bool even_odd, VvSource *source);
void vv_blend_source(VvSvg *c, VvBounds box, const uint8_t *mask, const VvSource *source);
VvBounds vv_bounds_overlap(VvBounds a, VvBounds b);
VvBounds vv_bounds_join(VvBounds a, VvBounds b);
VvBounds vv_bounds_around(VividRect r);
void vv_svg_cut(VvSvg *c, VvLayer *layer, unsigned node, const VvStyle *s, VvSlice clip, VvSlice mask);

bool vv_svg_filter(VvSvg *c, unsigned node, const VvStyle *s, VvLayer *layer);

bool vv_svg_source(VvSvg *c, const VvInk *ink, const VvStyle *s, float alpha,
                   const VividRect *box, VvSource *out);
bool vv_svg_gradient(VvSvg *c, unsigned node, const VvStyle *s, const VividRect *box, VvSource *out);
bool vv_svg_pattern(VvSvg *c, unsigned node, const VvStyle *s, const VividRect *box, VvSource *out);
VvSlice vv_svg_linked(const VvSvgDoc *doc, unsigned node, VvSvgName name, unsigned *from);
void vv_source_free(VvSvg *c, VvSource *source);
void vv_source_solid(VvSource *out, VividColor color, float alpha);
int64_t vv_source_cost(const VvSource *source);
void vv_source_row(const VvSource *source, int x, int y, unsigned count, uint32_t *out);
bool vv_source_place(VvSource *out, VvMatrix to);
void vv_gradient_table(VvSource *source);
void vv_gradient_row(const VvSource *source, int x, int y, unsigned count, uint32_t *out);
void vv_pixels_row(const VvSource *source, int x, int y, unsigned count, uint32_t *out);
void vv_pixels_shrink(VvSvg *c, VvSource *source);
uint8_t *vv_data_uri(VvSvgDoc *doc, VvSlice text, size_t *bytes);
const VvSvgPicture *vv_svg_picture(VvSvgDoc *doc, unsigned node, const uint8_t *data, size_t bytes);
bool vv_sniff(const uint8_t *data, size_t bytes, unsigned *width, unsigned *height);

static inline float vv_floor(float x) {
#if defined(__aarch64__) || defined(__SSE4_1__)
    return floorf(x);
#else
    const bool whole = !(fabsf(x) < 8388608); /* Larger numbers have no fraction. NaN stays. */
    const float cut = (float)(int)(whole ? 0 : x);
    return whole ? x : cut - (cut > x ? 1.0f : 0.0f);
#endif
}

/* Multiplies all four bytes of a pixel by m / 255. */
static inline uint32_t vv_scale_pixel(uint32_t p, uint32_t m) {
    uint32_t a = (p & 0xff00ff) * m + 0x800080, b = (p >> 8 & 0xff00ff) * m + 0x800080;
    a = (a + (a >> 8 & 0xff00ff)) >> 8 & 0xff00ff;
    b = (b + (b >> 8 & 0xff00ff)) & 0xff00ff00;
    return a | b;
}

static inline uint32_t vv_pack_pixel(const uint8_t c[4]) {
    return c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | (uint32_t)c[3] << 24;
}

static inline uint32_t *vv_layer_at(const VvLayer *l, int x, int y) {
    return l->pixels + (size_t)(y - l->box.top) * (size_t)(l->box.right - l->box.left) + (x - l->box.left);
}
#endif
