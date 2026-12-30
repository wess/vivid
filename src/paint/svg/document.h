#ifndef VIVID_SVG_DOCUMENT_H
#define VIVID_SVG_DOCUMENT_H
#include "../../internal.h"

enum {
    VV_SVG_NODES = 200000, VV_SVG_ATTRIBUTES = 1 << 20, VV_SVG_MATCHES = 1 << 20,
    VV_SVG_DEPTH = 96,
    VV_SVG_HOPS = 16,
    VV_SVG_DASHES = 64,
    VV_SVG_SPARES = 16,
    VV_SVG_RUN = 256,
};
#define VV_SVG_WORK INT64_C(100000000)
#define VV_SVG_MEMORY ((size_t)256 << 20)

/* No terminator. A missing one has no address, so its end comes from vv_end. */
typedef struct { const char *s; unsigned n; } VvSlice;
static inline const char *vv_end(VvSlice t) { return t.n ? t.s + t.n : t.s; }

typedef enum {
    VV_SVG_OTHER, VV_SVG_A, VV_SVG_CIRCLE, VV_SVG_CLIP, VV_SVG_DEFS, VV_SVG_ELLIPSE, VV_SVG_G, VV_SVG_IMAGE,
    VV_SVG_LINE, VV_SVG_LINEAR, VV_SVG_MASK, VV_SVG_PATH, VV_SVG_PATTERN, VV_SVG_POLYGON, VV_SVG_POLYLINE,
    VV_SVG_RADIAL, VV_SVG_RECT, VV_SVG_STOP, VV_SVG_STYLE, VV_SVG_SVG, VV_SVG_SWITCH, VV_SVG_SYMBOL,
    VV_SVG_USE, VV_FE_BLEND, VV_FE_MATRIX, VV_FE_TRANSFER, VV_FE_COMPOSITE, VV_FE_CONVOLVE, VV_FE_DIFFUSE,
    VV_FE_DISPLACE, VV_FE_DISTANT, VV_FE_SHADOW, VV_FE_FLOOD, VV_FE_FUNC_A, VV_FE_FUNC_B, VV_FE_FUNC_G,
    VV_FE_FUNC_R, VV_FE_BLUR, VV_FE_IMAGE, VV_FE_MERGE, VV_FE_MERGE_NODE, VV_FE_MORPHOLOGY, VV_FE_OFFSET,
    VV_FE_POINT, VV_FE_SPECULAR, VV_FE_SPOT, VV_FE_TILE, VV_FE_TURBULENCE, VV_SVG_FILTER, VV_SVG_MARKER,
    VV_SVG_TEXT, VV_SVG_TSPAN, VV_SVG_TREF, VV_SVG_TEXT_PATH, VV_SVG_LETTERS
} VvSvgTag;

typedef enum {
    VV_AT_NONE, VV_AT_CLASS, VV_AT_CLIP_UNITS, VV_AT_CX, VV_AT_CY, VV_AT_D, VV_AT_FR, VV_AT_FX, VV_AT_FY,
    VV_AT_GRADIENT_TRANSFORM, VV_AT_GRADIENT_UNITS, VV_AT_HEIGHT, VV_AT_HREF, VV_AT_ID,
    VV_AT_MASK_CONTENT_UNITS, VV_AT_MASK_UNITS, VV_AT_OFFSET, VV_AT_PATTERN_CONTENT_UNITS,
    VV_AT_PATTERN_TRANSFORM, VV_AT_PATTERN_UNITS, VV_AT_POINTS, VV_AT_ASPECT, VV_AT_R, VV_AT_EXTENSIONS,
    VV_AT_RX, VV_AT_RY, VV_AT_SPREAD, VV_AT_STYLE, VV_AT_LANGUAGE, VV_AT_TYPE, VV_AT_VIEW_BOX, VV_AT_WIDTH,
    VV_AT_X, VV_AT_X1, VV_AT_X2, VV_AT_Y, VV_AT_Y1, VV_AT_Y2, VV_AT_AMPLITUDE, VV_AT_AZIMUTH, VV_AT_FREQUENCY,
    VV_AT_BIAS, VV_AT_DIFFUSE, VV_AT_DIVISOR, VV_AT_DX, VV_AT_DY, VV_AT_EDGE_MODE, VV_AT_ELEVATION,
    VV_AT_EXPONENT, VV_AT_FILTER_UNITS, VV_AT_IN, VV_AT_IN2, VV_AT_INTERCEPT, VV_AT_K1, VV_AT_K2, VV_AT_K3,
    VV_AT_K4, VV_AT_KERNEL, VV_AT_CONE, VV_AT_MARKER_HEIGHT, VV_AT_MARKER_UNITS, VV_AT_MARKER_WIDTH,
    VV_AT_MODE, VV_AT_OCTAVES, VV_AT_OPERATOR, VV_AT_ORDER, VV_AT_ORIENT, VV_AT_POINTS_X, VV_AT_POINTS_Y,
    VV_AT_POINTS_Z, VV_AT_PRESERVE_ALPHA, VV_AT_PRIMITIVE_UNITS, VV_AT_RADIUS, VV_AT_REF_X, VV_AT_REF_Y,
    VV_AT_FEATURES, VV_AT_RESULT, VV_AT_SCALE, VV_AT_SEED, VV_AT_SLOPE, VV_AT_SPECULAR,
    VV_AT_SPECULAR_EXPONENT, VV_AT_DEVIATION, VV_AT_STITCH, VV_AT_SURFACE_SCALE, VV_AT_TABLE, VV_AT_TARGET_X,
    VV_AT_TARGET_Y, VV_AT_VALUES, VV_AT_X_CHANNEL, VV_AT_Y_CHANNEL, VV_AT_Z, VV_AT_LENGTH_ADJUST,
    VV_AT_ROTATE, VV_AT_SPACE, VV_AT_START_OFFSET, VV_AT_TEXT_LENGTH, VV_AT_LETTERS, VV_AT_CLIP_PATH,
    VV_AT_CLIP_RULE, VV_AT_COLOR, VV_AT_DISPLAY, VV_AT_FILL, VV_AT_FILL_OPACITY, VV_AT_FILL_RULE,
    VV_AT_FONT_SIZE, VV_AT_IMAGE_RENDERING, VV_AT_MASK, VV_AT_MASK_TYPE, VV_AT_OPACITY, VV_AT_OVERFLOW,
    VV_AT_PAINT_ORDER, VV_AT_STOP_COLOR, VV_AT_STOP_OPACITY, VV_AT_STROKE, VV_AT_DASHES, VV_AT_DASH_OFFSET,
    VV_AT_CAP, VV_AT_JOIN, VV_AT_MITER, VV_AT_STROKE_OPACITY, VV_AT_STROKE_WIDTH, VV_AT_TRANSFORM,
    VV_AT_VISIBILITY, VV_AT_BACKGROUND, VV_AT_FILTER_COLORS, VV_AT_FILTER, VV_AT_FLOOD_COLOR,
    VV_AT_FLOOD_OPACITY, VV_AT_ISOLATION, VV_AT_LIGHTING_COLOR, VV_AT_MARKER, VV_AT_MARKER_END,
    VV_AT_MARKER_MID, VV_AT_MARKER_START, VV_AT_BLEND, VV_AT_SHAPE_RENDERING, VV_AT_ORIGIN, VV_AT_FONT,
    VV_AT_FAMILY, VV_AT_WEIGHT, VV_AT_FONT_STYLE, VV_AT_VARIANT, VV_AT_FONT_KERNING, VV_AT_KERNING,
    VV_AT_LETTER_SPACING, VV_AT_WORD_SPACING, VV_AT_ANCHOR, VV_AT_BASELINE, VV_AT_ALIGNMENT, VV_AT_WRITING,
    VV_AT_DIRECTION, VV_AT_WHITE_SPACE, VV_AT_SHIFT, VV_AT_DECORATION
} VvSvgName;

typedef struct { VvSlice value; uint8_t name; bool important; } VvSvgAttribute;

/* Node zero is the document. Zero also means none in the links. */
typedef struct {
    uint8_t tag;
    bool busy;
    bool tests;
    bool wordy;
    unsigned parent, first, last, next, before;
    unsigned at;
    unsigned attributes, plain, count;
    unsigned rules, rule_count;
} VvSvgNode;

typedef struct { unsigned parts, part_count, attributes, count, weight, order; } VvSvgRule;
typedef struct {
    VvSlice name, value;
    char kind;
    char how;
    char before;
    uint8_t tag;
} VvSvgPart;

/* All of its bytes are zero. */
typedef struct { uint32_t *pixels; size_t room; } VvSpare;

typedef struct VvSvgPicture {
    struct VvSvgPicture *next;
    unsigned node, width, height;
    uint32_t *pixels; /* Premultiplied, with red in the lowest byte. NULL when it can't be read. */
} VvSvgPicture;

typedef struct {
    const char *text;
    size_t bytes;
    char *unpacked;
    char *expanded;
    size_t held;
    char *room;
    size_t used;
    VvSvgNode *nodes;
    VvSvgAttribute *attributes;
    VvSvgRule *rules;
    VvSvgPart *parts;
    unsigned *matches, *ids;
    unsigned node_count, node_capacity, attribute_count, attribute_capacity, rule_count, rule_capacity;
    unsigned part_count, part_capacity, match_count, match_capacity, id_count, id_slots;
    bool origins;
    bool contexts;
    VvSvgPicture *pictures;
    VvSpare spares[VV_SVG_SPARES];
    uint8_t *shades;
    size_t *memory;
    int64_t *work;
} VvSvgDoc;

VvSvgTag vv_svg_tag(VvSlice name);
VvSvgName vv_svg_name(VvSlice name);
bool vv_is(VvSlice text, const char *word);
VvSlice vv_trim(VvSlice text);
VvSlice vv_word(VvSlice *text);
VvSlice vv_reference(VvSlice text);
VvSlice vv_svg_decode(VvSvgDoc *doc, VvSlice text);

/* False when they grow without end. */
bool vv_svg_expand(VvSvgDoc *doc, const char *from, const char *to);
bool vv_svg_unpack(VvSvgDoc *doc);

bool vv_svg_parse(VvSvgDoc *doc);
void vv_svg_free(VvSvgDoc *doc);
VvSlice vv_svg_get(const VvSvgDoc *doc, unsigned node, VvSvgName name);
unsigned vv_svg_find(const VvSvgDoc *doc, VvSlice id);
bool vv_svg_attribute(VvSvgDoc *doc, VvSvgName name, VvSlice value, bool important);
void vv_svg_declarations(VvSvgDoc *doc, VvSlice text);
void vv_svg_sheet(VvSvgDoc *doc, VvSlice text);
void vv_svg_match(VvSvgDoc *doc);

static inline bool vv_spend(const VvSvgDoc *doc, int64_t work) { return (*doc->work -= work) > 0; }
#endif
