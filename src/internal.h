#ifndef VIVID_INTERNAL_H
#define VIVID_INTERNAL_H

#include <vivid.h>

#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

enum {
    VV_DEPTH = 128, VV_MAX_NODES = 65536, VV_MAX_INSTANCES = 262144,
    VV_ATLAS_MIN = 512, VV_ATLAS_MAX = 4096, VV_GLYPH_SIDE = 512, VV_MAX_SPRITES = 131072, VV_CLIPS = 16,
    VV_IMAGE_SIDE = 8192, VV_SMALL_IMAGE = 128, VV_CHORD = 4, VV_PATH_KEYS = 64
};

typedef enum { VV_KIND_BOX, VV_KIND_MASK, VV_KIND_IMAGE, VV_KIND_LINE, VV_KIND_ARC } VvKind;
enum { VV_DASHED = 4 };

typedef struct {
    VividRect rect, clip;
    float corners[4];
    float borders[4];
    float uv[4];
    float params[4];
    uint32_t fill, gradient, stroke; /* RGBA8, not premultiplied. */
    float offset;
} VvInstance;
_Static_assert(sizeof(VvInstance) == 7 * 16, "instance ABI");

#define VV_VECTORS(X) \
    X(0, rect) X(1, clip) X(2, corners) X(3, borders) X(4, uv) X(5, params)
#define VV_PACKED(X) X(6, fill) X(7, gradient) X(8, stroke)
#define VV_SINGLES(X) X(9, offset)

typedef struct {
    float angle, start, end, hatch, gap;
    bool gradient, oklab;
} VvBrush;

typedef struct { unsigned first, count; uint32_t texture; } VvBatch;

enum { VV_MASKS, VV_COLORS, VV_FIRST_IMAGE };
typedef struct {
    unsigned width, height, channels;
    uint8_t *pixels;
    uint64_t version;
    uint64_t revision;
    uint64_t *rows;
} VvTexture;

typedef struct VvChunk VvChunk;
/* While it holds a secret, storage is erased when it is given back. */
typedef struct { VvChunk *first, *current; size_t held, peak; unsigned quiet; bool secret; } VvArena;
typedef struct { VvChunk *chunk; size_t used; } VvArenaMark;
void *vv_alloc(VvArena *arena, size_t bytes);
char *vv_strdup(const char *text);
int vv_hexdigit(char c);
float vv_linear(float c);
float vv_luminance(VividColor c);
char *vv_string(VvArena *arena, const char *text, size_t bytes);
typedef struct VvGift { struct VvGift *next; VividId node; VividKey key; const void *value; } VvGift;
VvArenaMark vv_mark(const VvArena *arena);
void vv_rewind(VvArena *arena, VvArenaMark mark);
size_t vv_arena_used(const VvArena *arena);
void vv_arena_reset(VvArena *arena);
void vv_arena_free(VvArena *arena);
bool vv_reserve(void **items, unsigned *capacity, size_t count, size_t size, size_t limit);

typedef struct {
    uint32_t glyph, cluster;
    uint16_t font;
    uint8_t space, rtl;
    float x, y, advance; /* Pixels. x and y move the glyph from the pen, y up. */
    uint32_t sprite, epoch;
    uint8_t quarter;
} VvGlyph;
typedef struct { VvGlyph *items; unsigned count, capacity; bool rtl, mixed; } VvGlyphs;
typedef struct { uint32_t bytes, font; } VvFontRun;
typedef struct { float ascent, descent, underline, thickness, xheight; } VvFontMetrics;
typedef struct { float strike, below, above, cap, gap; } VvFontDetail;
typedef struct { const char *family, *features; unsigned weight; bool italic; float pixels; } VvWish;
typedef struct { uint32_t tag, value; } VvFeature;
typedef struct { char name[128]; } VvFamily;
enum { VV_FEATURES = 16, VV_FAMILIES = 8 };
typedef struct { int x, y, width, height; bool color; const uint8_t *pixels; } VvBitmap;
typedef struct VvFonts VvFonts;

typedef struct {
    uint64_t hash;
    char *text;
    VvGlyph *glyphs;
    unsigned bytes, count, spill;
    float width, ascent, descent;
    uint64_t used;
    double *pens;
    size_t pen_count;
    bool rtl, mixed;
} VvShape;
typedef struct {
    size_t start, end;
    const VvShape *shape;
    size_t base;
    unsigned first, last;
    float width;
    bool cut;
    float lead;
} VvLine;
typedef struct {
    VividText style;
    const char *text;
    size_t bytes;
    const VvShape **shapes;
    size_t *offsets;
    unsigned paragraphs;
    float natural, narrow, line, ascent, descent;
    float wrapped, width;
    VvLine *lines;
    unsigned count;
    const VvShape *dots;
} VvText;

typedef struct { float w, h, room; VividSize size; } VvSized;
typedef struct {
    VividNode desc;
    VividRect rect, clip;
    VividKey key;
    VividId parent, first, last, next;
    unsigned depth, order;
    unsigned scope; /* The nearest one at or above it, counted from one. */
    float scroll_x, scroll_y, limit_x, limit_y;
    const void *theme;
    VvText *text;
    VvSized cache[3];
    uint8_t cached, slot;
    bool shared;
    float narrow; /* Below zero before it is known. */
} VvNode;

typedef struct {
    VividKey key;
    VividId id;
    VividRect rect, clip;
    float scroll_x, scroll_y, limit_x, limit_y;
    unsigned scope : 31, types : 1;
} VvPlace;
typedef struct { VvPlace *items; unsigned capacity, count; } VvPlaces;

typedef struct {
    struct { unsigned up, text; } *items;
    char *text;
    unsigned count, capacity, bytes, room;
    unsigned page;
} VvKept;

typedef struct {
    VividKey key;
    void *data;
    size_t bytes;
    void (*drop)(void *);
    uint64_t seen;
} VvState;

typedef struct {
    VividKey key;
    float value, velocity, target, response, from;
    double time, start;
    uint64_t seen;
} VvSpring;

typedef struct {
    VividKey key;
    VividRect uv;
    int x, y, width, height;
    bool color, ready;
} VvSprite;

typedef struct {
    VividKey key;
    unsigned width, height;
    uint64_t generation, seen;
    uint32_t slot;
    uint64_t placed;
    VividRect uv;
    uint8_t *pixels; /* A premultiplied copy for images in the atlas. */
    bool mask;
    VividKey group;
    size_t bytes;
} VvPicture;

typedef struct { unsigned x, y, height; } VvShelf;

typedef struct { VividKeyboardKey key; unsigned modifiers; } VvStroke;
typedef struct {
    VvStroke strokes[VV_CHORD];
    unsigned count, action;
    char *scope;
    int64_t argument;
    bool position;
} VvBinding;
typedef struct {
    VividKeyboardKey key, base, typed, position;
    unsigned modifiers;
    bool repeat, stays;
    char text[32];
} VvPress;

typedef struct VvMessage VvMessage;
typedef struct VvPool VvPool;

typedef struct VvWebHost VvWebHost;
typedef struct VvCaptureHost VvCaptureHost;

/* Platform services. A NULL member is unavailable. */
typedef struct {
    void (*close)(void *host); /* Runs last, when no thread can call wake any more. */
    void (*wake)(void *host);
    bool (*clipboard_set)(void *host, const char *text, bool primary);
    bool (*clipboard_set_secret)(void *host, const char *text);
    char *(*clipboard)(void *host, bool primary); /* The caller frees it. */
    bool (*clipboard_set_image)(void *host, unsigned w, unsigned h, const uint8_t *rgba);
    uint8_t *(*clipboard_image)(void *host, unsigned *w, unsigned *h);
    bool (*open)(void *host, const char *target, int how);
    bool (*pick)(void *host, Vivid *ui, const VividPicker *picker, unsigned action);
    bool (*prompt)(void *host, Vivid *ui, const VividPrompt *prompt, unsigned action);
    bool (*menus)(void *host, Vivid *ui, const VividMenuItem *items, size_t count);
    bool (*dock_menu)(void *host, Vivid *ui, const VividMenuItem *items, size_t count);
    bool (*recent)(void *host, const char *path);
    bool (*tray)(void *host, Vivid *ui, const VividTray *tray);
    bool (*dock)(void *host, bool visible);
    bool (*secret_set)(void *host, const char *service, const char *account, const void *data, size_t n);
    void *(*secret)(void *host, const char *service, const char *account, size_t *n);
    bool (*secret_delete)(void *host, const char *service, const char *account);
    Vivid *(*window_open)(void *host, Vivid *parent, const VividApp *app, void *state);
    bool (*window)(void *host, Vivid *ui, VividCommand command);
    bool (*window_grip)(void *host, Vivid *ui, unsigned edges);
    bool (*window_frame)(void *host, Vivid *ui, const VividRect *frame, bool move, bool resize);
    bool (*title)(void *host, Vivid *ui, const char *title);
    bool (*edited)(void *host, Vivid *ui, bool edited);
    size_t (*displays)(void *host, VividDisplay *displays, size_t capacity);
    void (*cursor)(void *host, Vivid *ui, VividCursor cursor);
    void (*input_moved)(void *host, Vivid *ui, bool active, VividRect caret);
    char *(*app_path)(void *host);
    bool (*window_decorate)(void *host, Vivid *ui);
    bool (*window_inset)(void *host, Vivid *ui, float points);
    void (*window_decorations)(void *host, const Vivid *ui, VividDecorations *out);
    bool (*window_menu)(void *host, Vivid *ui, VividPoint at);
    bool (*window_backdrop)(void *host, Vivid *ui);
    bool (*window_native)(void *host, const Vivid *ui, VividNative *out);
    bool (*window_display)(void *host, const Vivid *ui, VividDisplay *out);
    size_t (*window_tabs)(void *host, Vivid *ui, VividWindowTab *tabs, size_t capacity);
    bool (*window_tab_group)(void *host, Vivid *ui, const char *name);
    size_t (*windows)(void *host, Vivid **windows, size_t capacity);
    Vivid *(*window_active)(void *host);
    bool (*window_app_id)(void *host, Vivid *ui, const char *id);
    bool (*clipboard_set_with)(void *host, const char *text, const void *metadata, size_t bytes);
    void *(*clipboard_metadata)(void *host, size_t *bytes);
    char *(*clipboard_files)(void *host);
    bool (*clipboard_set_picture)(void *host, VividFormat format, const void *data, size_t bytes);
    void *(*clipboard_picture)(void *host, VividFormat *format, size_t *bytes);
    bool (*url_scheme)(void *host, Vivid *ui, const char *scheme, unsigned action);
    char *(*helper)(void *host, const char *name);
    bool (*gpu)(void *host, VividGpu *out);
    bool (*keyboard)(void *host, VividKeyboardLayout *out);
    uint32_t (*key_at)(void *host, VividKeyboardKey us);
    const VvWebHost *web;
    const VvCaptureHost *capture;
} VvHost;

typedef struct VvProbe {
    void (*here)(struct VvProbe *probe, Vivid *ui, const char *name, const char *file, int line);
    void (*given)(struct VvProbe *probe, Vivid *ui, const char *type, const void *options);
    void (*view)(struct VvProbe *probe, Vivid *ui);
    void (*frame)(struct VvProbe *probe, Vivid *ui);
    void (*close)(struct VvProbe *probe);
} VvProbe;

typedef struct VvHub {
    struct VvThemes *themes;
    _Atomic(VvProbe *) probe; /* Any thread may read it. */
    bool icons;
    VvFonts *fonts;
    struct VvDrawnFonts *drawn_fonts;
    VvTexture *textures;
    unsigned texture_count, texture_capacity;
    VvShelf *shelves[2];
    unsigned shelf_count[2], shelf_capacity[2];
    VvSprite *sprites;
    unsigned sprite_count, sprite_capacity;
    uint64_t generation, revision, versions, image_generation;
    uint32_t epoch;
    uint64_t cleared;
    bool atlas_full, keep_pixels;
    VvPicture *pictures;
    unsigned picture_count, picture_capacity;
    size_t picture_bytes;
    unsigned *picture_index, picture_slots;
    VvShape **shapes;
    unsigned shape_count, shape_capacity;
    size_t shape_bytes;
    uint64_t frame;
    VvBinding *bindings;
    unsigned binding_count, binding_capacity;
    Vivid **windows;
    unsigned window_count, window_capacity;
    uint64_t opened;
    VvPool *pool;
    struct { VividFetcher fetch; void *context; } fetcher;
    const VvHost *host;
    void *host_data;
    char *restart;
    unsigned launch;
    char *path_buffer;
    size_t path_capacity;
    VividMenuCheck menu_check;
    bool dark, reduced_motion, scrollbars_hide, quit;
} VvHub;

typedef struct { unsigned action; double due, period; bool live; } VvTimer;
typedef bool (*VvPost)(Vivid *ui, const void *context, VividEvent event);
typedef struct VvLate {
    struct VvLate *next;
    VividKey key;
    bool bubbles;
    VvPost post;
    const void *context;
    const void *theme;
    VividEvent event;
} VvLate;

struct VividSender {
    atomic_uint references;
    _Atomic(VvMessage *) queue;
    atomic_bool closed, woken;
    atomic_uint busy;
    void (*wake)(void *);
    void *wake_data;
};

enum { VV_ASKED = 8 };
#define VV_TICKET 0xffffff00u
typedef struct { VividKey target; unsigned action; } VvAsked;

struct Vivid {
    uint64_t serial; /* Windows stay in the order they opened. */
    struct { VvAsked all[VV_ASKED]; unsigned next; } asked;
    VividApp app;
    void *state, *window;
    VvHub *hub;
    VvNode *nodes;
    VvInstance *instances;
    VvBatch *batches;
    VividId *layers;
    unsigned count, node_capacity, instance_count, instance_capacity;
    unsigned batch_count, batch_capacity, layer_count, layer_capacity;
    VvArena arena;
    size_t arena_built;
    struct VividWeb *webs;
    VividEditor **editors;
    unsigned editor_count, editor_capacity;
    struct VvLate *late, *latest;
    bool settling;
    VvGift *gifts;
    const void *theme; /* The kit's theme for this part of the view, or NULL. */
    VvPlaces places;
    VvState *states;
    unsigned state_count, state_capacity;
    VvSpring *springs;
    unsigned spring_count, spring_capacity;
    VvTimer *timers;
    unsigned timer_count, timer_capacity;
    VividSender *sender;
    float width, height, scale;
    double time, wake, build_time;
    unsigned loading;
    uint64_t frame;

    VividKey hover[VV_PATH_KEYS];
    unsigned hover_count;
    VividKey focus, capture, armed, press_path[VV_PATH_KEYS];
    struct { VividKey key; size_t span; } link;
    VividEvent dragged;
    bool orphaned;
    unsigned press_count;
    VividKey trap, trap_return;
    struct { VividKey key, back; } traps[8];
    unsigned trap_count;
    VividPoint pointer, press_at, last_click;
    double last_click_time;
    int clicks;
    VividButton last_button;
    unsigned modifiers, inputs;
    bool pointer_inside, focus_visible, primary_down, keep_open;
    VividCursor cursor;
    struct {
        const char *kind;
        char name[64];
        VividKey source, over;
        void *data;
        VividCursor cursor;
        bool live;
    } drag;
    struct { VividKey key; double since, last; bool shown; } tip;
    struct { VvPress keys[VV_CHORD]; unsigned count, told; double since; } waiting;
    struct { unsigned actions[16], count; } refused;
    struct { unsigned held; bool used; } lone;
    uint64_t listens, captures;
    struct { VividKey key; char *text; } marked;
    bool outdated;
    VvKept scopes;
    unsigned scoped;
    struct { VividKey key; VividPoint point; bool reveal; } pending[8];
    unsigned pending_count;
    VividRect caret;
    bool caret_live;
    double caret_time;
    VividRect paint_clip[VV_CLIPS + 1];
    unsigned paint_depth;
    float paint_fade;

    VividWindowState shown;
    bool dirty, active, overflow, building, painting, announced, asking, warned;
    unsigned handling;
    const VividEvent *cause;
    struct { VividId id; VividKey key; VividColor ink; } button;
};

/* Unlike fminf, a NaN in the first argument gives the second. */
static inline float vv_min(float a, float b) { return a < b ? a : b; }
static inline float vv_max(float a, float b) { return a > b ? a : b; }
static inline float vv_clamp(float x, float lo, float hi) { return vv_min(vv_max(x, lo), hi); }
static inline bool vv_inside(VividRect r, float x, float y) {
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

static inline float vv_font_size(const VividNode *d) { return d->font_size > 0 ? d->font_size : 14; }
static inline VividEdges vv_padding(const VividNode *d) {
    return (VividEdges){d->padding + d->pad.top, d->padding + d->pad.right,
                        d->padding + d->pad.bottom, d->padding + d->pad.left};
}

static inline uint64_t vv_mix(uint64_t x) {
    x ^= x >> 32; x *= UINT64_C(0xd6e8feb86659fd93);
    x ^= x >> 32; x *= UINT64_C(0xd6e8feb86659fd93);
    return x ^ (x >> 32);
}

static inline VividRect vv_intersect(VividRect a, VividRect b) {
    const float x = vv_max(a.x, b.x), y = vv_max(a.y, b.y);
    return (VividRect){x, y, vv_max(vv_min(a.x + a.w, b.x + b.w) - x, 0),
                       vv_max(vv_min(a.y + a.h, b.y + b.h) - y, 0)};
}

static inline bool vv_closed(const VividNode *d) {
    return d->clip || (d->clip_x && d->clip_y) || (d->role == VV_SCROLL && !d->clip_x && !d->clip_y);
}

static inline VividRect vv_inner_clip(const VvNode *n, VividRect outer) {
    const VividNode *d = &n->desc;
    if (!d->clip && !d->clip_x && !d->clip_y && d->role != VV_SCROLL) return outer;
    const VividRect r = vv_intersect(outer, n->rect);
    if (vv_closed(d)) return r;
    const bool row = d->flow == VV_ROW, scrolls = d->role == VV_SCROLL;
    const bool x = d->clip_x || (scrolls && (d->scroll_both || row != d->scroll_across));
    const bool y = d->clip_y || (scrolls && (d->scroll_both || row == d->scroll_across));
    return (VividRect){x ? r.x : outer.x, y ? r.y : outer.y, x ? r.w : outer.w, y ? r.h : outer.h};
}

uint64_t vv_hash(uint64_t seed, const void *data, size_t bytes);

Vivid *vv_window(VvHub *hub, const VividApp *app, void *state);
VvPlace *vv_place(const VvPlaces *places, VividKey key);
void vv_places_build(Vivid *ui);
VividId vv_lookup(const Vivid *ui, VividKey key);
void vv_state_sweep(Vivid *ui);
void vv_state_free(Vivid *ui);
bool vv_app_event(Vivid *ui, VividEvent event);
void vv_ready(Vivid *ui);
void vv_late(Vivid *ui);
/* Calls post once the frame is finished, with the bytes of context copied. */
void vv_after(Vivid *ui, VvPost post, const void *context, size_t bytes, VividEvent event);

enum { VV_DECIMAL = 40, VV_PLACES = 15 };
bool vv_decimal(const char *text, double *value);
/* Places below zero writes the fewest digits that read back as the same number. */
void vv_decimal_text(char out[VV_DECIMAL], double value, int places, bool padded);
int vv_decimal_places(const char *text);
bool vv_decimal_same(double a, double b);

float vv_spring_at(float stiffness, float damping, float seconds);
float vv_spring_length(float stiffness, float damping);
float vv_curved(VividCurve curve, VividEase ease, float progress);
float vv_curve_length(VividCurve curve, float duration);
float vv_tween(Vivid *ui, VividKey key, float target, float duration, VividCurve curve, VividEase ease);

void vv_layout(Vivid *ui);
/* Below zero isn't known yet. VV_WIDE as the height measures only the width. */
#define VV_WIDE -2.0f
VividSize vv_size(Vivid *ui, VividId id, float w, float h, float room);
float vv_narrow(Vivid *ui, VividId id);
void vv_arrange(Vivid *ui, VividId id, VividRect rect, VividRect clip);
VividSize vv_flex(Vivid *ui, VividId id, VividRect inner, float room, VividRect clip, bool place);
VividSize vv_grid(Vivid *ui, VividId id, VividRect inner, float room, VividRect clip, bool place);
VividSize vv_stack(Vivid *ui, VividId id, VividRect inner, float room, VividRect clip, bool place);
void vv_layers(Vivid *ui);
float vv_limit(float value, float low, float high);
float vv_width_request(const VividNode *d, float inner);
float vv_height_request(const VividNode *d, float inner);
float vv_aspect(const Vivid *ui, VividId id);
/* Turns the parts that a node asks for into points. Below zero isn't known yet. */
bool vv_share_keep(Vivid *ui, VividNode *desc);
float vv_shift(VividAlign align, float extra);
void vv_share_in(Vivid *ui, VividId id, float w, float h);
static inline void vv_share(Vivid *ui, VividId id, float w, float h) {
    if (ui->nodes[id].desc.share) vv_share_in(ui, id, w, h);
}

float vv_share_basis(const Vivid *ui, VividId id, bool row, float main);
VividPoint vv_gaps(const Vivid *ui, VividId id, float w, float h);

uint32_t vv_utf8(const char **text);
size_t vv_encode(uint32_t codepoint, char out[4]);
size_t vv_grapheme_next(const char *text, size_t bytes, size_t at);
size_t vv_grapheme_previous(const char *text, size_t at);
typedef enum { VV_CLASS_SPACE, VV_CLASS_WORD, VV_CLASS_PUNCTUATION, VV_CLASS_IDEOGRAPH } VvClass;
VvClass vv_class(uint32_t codepoint);
bool vv_can_break(uint32_t before, uint32_t after);
bool vv_rtl(const char *text, size_t bytes);
bool vv_spans_sorted(const VividText *text);
const VvShape *vv_shape(Vivid *ui, const char *text, size_t bytes, const VividText *style,
                        size_t offset);
void vv_shapes_sweep(Vivid *ui);
void vv_shapes_free(VvHub *hub);
VvText *vv_text(Vivid *ui, const VividText *style);
void vv_text_wrap(Vivid *ui, VvText *text, float width);
VvText *vv_node_text(Vivid *ui, VividId id);
size_t vv_text_at(const Vivid *ui, const VvText *text, float width, VividPoint point);
VividRect vv_text_caret(const Vivid *ui, const VvText *text, float width, size_t index);
float vv_line_offset(const Vivid *ui, const VvLine *line, size_t index);
/* NULL when the shape is short enough to do without. */
const double *vv_pens(const Vivid *ui, const VvShape *shape);
void vv_text_paint(Vivid *ui, const VvText *text, VividPoint at, float width, VividRect clip,
                   VividColor ink, const VividNode *node);
VividText vv_node_style(const VividNode *d);

VvFonts *vv_fonts_create(void);
void vv_fonts_destroy(VvFonts *fonts);
unsigned vv_font_open(VvFonts *fonts, const VvWish *wish);
bool vv_font_known(VvFonts *fonts, const char *family);
void vv_font_detail(VvFonts *fonts, unsigned font, VvFontDetail *detail);
/* In pixels with y down. False when it is a picture. */
bool vv_font_outline(VvFonts *fonts, unsigned font, uint32_t glyph, VividPath *path);
void vv_font_metrics(VvFonts *fonts, unsigned font, VvFontMetrics *metrics);
bool vv_font_shape(VvFonts *fonts, const char *text, size_t bytes, const VvFontRun *runs,
                   unsigned count, VvGlyphs *out);
bool vv_font_raster(VvFonts *fonts, unsigned font, uint32_t glyph, unsigned quarter, VvBitmap *out);
bool vv_font_add(VvFonts *fonts, const void *data, size_t bytes);
void vv_letter_forget(VvHub *hub);
void vv_font_names(VvFonts *fonts, VividFontName each, void *context);
VvGlyph *vv_glyphs_push(VvGlyphs *glyphs);
unsigned vv_font_features(const char *text, VvFeature out[VV_FEATURES]);
unsigned vv_font_families(const char *list, VvFamily out[VV_FAMILIES]);
bool vv_font_system(const char *family);
uint64_t vv_font_key(const VvWish *wish);
float vv_font_pixels(const VvWish *wish);

uint32_t vv_pack(VividColor color, float fade);
void vv_brush(VvInstance *in, const VvBrush *brush, VividRect area);
bool vv_look_keep(Vivid *ui, VividNode *desc);
void vv_paint(Vivid *ui);
void vv_instance(Vivid *ui, VvInstance instance, uint32_t texture);
/* NULL at the limit. */
VvInstance *vv_instance_add(Vivid *ui, uint32_t texture);
VividRect vv_paint_clip(const Vivid *ui);
bool vv_atlas_open(VvHub *hub);
void vv_atlas_reset(VvHub *hub);
bool vv_atlas_place(VvHub *hub, unsigned slot, unsigned w, unsigned h, unsigned *x, unsigned *y);
void vv_atlas_write(VvHub *hub, unsigned slot, unsigned x, unsigned y, unsigned w, unsigned h,
                    const uint8_t *pixels, size_t stride);
unsigned vv_texture_rows(const VvTexture *texture, uint64_t revision, unsigned *first);
void vv_texture_sent(VvHub *hub, unsigned slot);
VvSprite *vv_sprite(VvHub *hub, VividKey key, bool *fresh);
const VvSprite *vv_glyph(Vivid *ui, unsigned font, uint32_t glyph, unsigned quarter);
void vv_images_free(VvHub *hub);
void vv_images_trim(VvHub *hub);
VvPicture *vv_picture(const Vivid *ui, VividImage image);
bool vv_picture_place(Vivid *ui, VvPicture *picture);
void vv_picture_draw(Vivid *ui, VvPicture *picture, VividRect to, VividRect clip,
                     const VividImageStyle *style);
void vv_images_lost(VvHub *hub);
void vv_image_group(Vivid *ui, VividKey key, VividKey group);
/* A picture that can't be read has an entry too, so it isn't tried again in every frame. */
void vv_image_fail(Vivid *ui, VividKey key);
bool vv_image_failed(const Vivid *ui, VividKey key);
VividImage vv_image_adopt(Vivid *ui, VividKey key, unsigned w, unsigned h, uint8_t *pixels);
VividImage vv_mask_image(Vivid *ui, VividKey key, unsigned w, unsigned h, const uint8_t *mask);
/* Smooth points lie inside a curve. Closed is set on the last point of a closed contour. */
typedef struct { float x, y; bool move, smooth, closed; } VvPoint;
typedef struct { VvPoint *points; unsigned count, capacity; } VvOutline;
bool vv_flatten(const VividPath *path, float scale, VvOutline *out);
void vv_stroke_outline(const VvOutline *in, float width, VvOutline *out);
uint64_t vv_path_hash(const VividPath *path);
bool vv_scan(const char **text, float *out);
void vv_raster(const Vivid *ui, uint8_t *data, unsigned w, unsigned h);
/* Straight RGBA. The caller frees it. */
typedef struct {
    uint8_t *rgba;
    unsigned width, height, frames;
    float *delays;
    unsigned turn;
} VvDecoded;
bool vv_decode(const void *data, size_t bytes, unsigned max_frames, VvDecoded *out);
bool vv_decode_upright(const void *data, size_t bytes, unsigned max_frames, VvDecoded *out);
unsigned vv_orientation(const void *data, size_t bytes);
/* To and from may be the same. */
void vv_premultiply(uint8_t *to, const uint8_t *from, size_t pixels);
/* A whole regular file, on any thread. The caller frees it. */
#ifdef _WIN32
wchar_t *vv_widen(const char *text); /* NULL when it is not UTF-8. */
#endif
char *vv_read_file(const char *path, size_t most, size_t *bytes);

static inline const void *vv_theme_of(Vivid *ui, VividId id) {
    const void *before = ui->theme;
    ui->theme = ui->nodes[id].theme;
    return before;
}

bool vv_focusable(const VvNode *node);
VividId vv_hit(const Vivid *ui, float x, float y);
void vv_orphan(Vivid *ui);
VividId vv_hit_scroll(const Vivid *ui, float x, float y, float dx, float dy);
bool vv_dispatch(Vivid *ui, VividId id, VividEvent event);
bool vv_handle(Vivid *ui, VividId id, const VividEvent *event);
bool vv_update(Vivid *ui, VividEvent event);
static inline bool vv_busy(const Vivid *ui) { return ui->building || ui->settling || ui->handling; }
bool vv_deliver(Vivid *ui, VividId id, VividEvent event);
bool vv_focus(Vivid *ui, VividId id, bool visible);
VividId vv_tab_step(const Vivid *ui, VividId top, VividId current, bool backward);
VividId vv_named(const Vivid *ui, const char *name);
void vv_input_settle(Vivid *ui);
void vv_hover_update(Vivid *ui);
void vv_cursor_update(Vivid *ui);
void vv_scroll_apply(Vivid *ui);
void vv_app_later(Vivid *ui, VividEvent event);
bool vv_capture(Vivid *ui, VividId id, VividEvent event);
bool vv_bubble(Vivid *ui, VividId id, VividEvent event);
bool vv_broadcast(Vivid *ui, VividEvent event);
bool vv_watch(Vivid *ui, VividEventKind kind, const VvPress *key, unsigned action);
void vv_outside(Vivid *ui, VividId target, VividEvent event);
void vv_activate(Vivid *ui, bool active);
void vv_layout_set(VividKeyboardLayout *out, const char *id, const char *name);
void vv_keyboard_changed(VvHub *hub);

bool vv_key(Vivid *ui, const VvPress *key);
bool vv_shortcut(Vivid *ui, const VvPress *key);
bool vv_lone(Vivid *ui, unsigned modifiers);
bool vv_tap(Vivid *ui, VividKeyboardKey modifier);
bool vv_refused(const Vivid *ui, unsigned action);
void vv_chord_poll(Vivid *ui, double now);
void vv_chord_flush(Vivid *ui);
bool vv_menu_key(Vivid *ui, VividKeyboardKey key, unsigned modifiers);

typedef struct { unsigned action; int64_t argument; } VvOffer;
enum { VV_SCOPES = 64, VV_OFFERS = 16 };
typedef struct { const char *names[VV_SCOPES]; unsigned count; bool types; } VvScopes;
VvScopes vv_scopes(const Vivid *ui, VividId id);
void vv_scope_keep(Vivid *ui, const VvNode *node);
unsigned vv_scope_page(const Vivid *ui);
unsigned vv_offers(const Vivid *ui, const VvScopes *at, const VvPress *keys, unsigned count,
                   VvOffer out[VV_OFFERS]);
bool vv_continues(const Vivid *ui, const VvScopes *at, const VvPress *keys, unsigned count);
bool vv_starts(const VvBinding *binding, const VvPress *keys, unsigned count);
bool vv_binding_same(const VvBinding *a, const VvBinding *b);
/* Below zero where the binding doesn't apply. */
int vv_binding_depth(const VvBinding *binding, const VvScopes *at);
bool vv_binding_covered(const Vivid *ui, const VvScopes *at, unsigned index, bool other);
const VvBinding *vv_binding(const VvHub *hub, unsigned action);
bool vv_parse_stroke(const char **text, VvStroke *out);
unsigned vv_parse_strokes(const char *text, VvStroke out[VV_CHORD]);
VividKeyboardKey vv_character(uint32_t codepoint);
const char *vv_key_label(VividKeyboardKey key, char buffer[8]);
VvStroke vv_stroke_shown(const VvHub *hub, const VvBinding *binding, unsigned at);
const char *vv_strokes_text(Vivid *ui, const VvStroke *strokes, unsigned count);
const char *vv_strokes_label(Vivid *ui, const VvStroke *strokes, unsigned count);
VvPress vv_typed(const VividKeystroke *stroke);
VividKeyboardKey vv_scan_place(uint32_t scan);
uint32_t vv_place_scan(VividKeyboardKey us);
void vv_bindings_free(VvHub *hub);
static inline bool vv_types(VividKeyboardKey key, unsigned modifiers) {
#if defined(__APPLE__)
    const unsigned silent = VV_CONTROL | VV_SUPER;
#else
    const unsigned silent = VV_CONTROL | VV_ALT | VV_SUPER;
#endif
    return (key == VV_SPACE || (key > ' ' && key < 127) || key >= VV_CHARACTER) && !(modifiers & silent);
}

bool vv_scope_valid(const char *expression);
/* Below zero when the expression doesn't hold. */
int vv_scope_depth(const char *expression, const char *const *scopes, unsigned count);
bool vv_drag_move(Vivid *ui, float x, float y);
bool vv_drag_end(Vivid *ui, float x, float y);
void vv_tooltip(Vivid *ui);
VividArea vv_area(const Vivid *ui, float x, float y);

typedef struct {
    const char *text;
    size_t bytes;
    VividRange selection, marked;
    bool secret, marking;
} VvTextTarget;
bool vv_text_target(Vivid *ui, VvTextTarget *out);
bool vv_text_spot(Vivid *ui, VividRect *caret);
void vv_text_fresh(Vivid *ui);
char *vv_marked(Vivid *ui);
void vv_compose_finish(Vivid *ui);
/* The text can't be frame storage. */
bool vv_text_replace(Vivid *ui, const char *utf8, size_t start, size_t end);
bool vv_text_erase(Vivid *ui, size_t before, size_t after);
bool vv_input_keep(Vivid *ui, VividNode *desc);
VividRect vv_input_caret(const VvNode *n);

bool vv_editor_event(Vivid *ui, VividId id, const VividEvent *event);
VividSize vv_editor_size(Vivid *ui, VividId id, float width);
void vv_editor_paint(Vivid *ui, VividId id, VividRect clip);
VividEditor *vv_editor_focused(Vivid *ui);
bool vv_editor_hold(Vivid *ui, VividEditor *editor);
void vv_editors_drop(Vivid *ui, unsigned count);
bool vv_editor_secret(const VividEditor *editor);
bool vv_editor_masked(const VividEditor *editor);
/* Frame storage erases it later when the editor is a secret. */
const char *vv_pasted(Vivid *ui, const VividEditor *editor, bool primary);
VividRect vv_editor_caret(Vivid *ui, VividId id);
/* SIZE_MAX without one. Never for secret text. */
size_t vv_editor_under(Vivid *ui, VividPoint point);

VividSender *vv_sender_create(void (*wake)(void *), void *data);
void vv_sender_close(VividSender *sender);
bool vv_messages(Vivid *ui);

void vv_webs_settle(Vivid *ui);
void vv_webs_poll(Vivid *ui);
void vv_webs_close(Vivid *ui);
bool vv_timers(Vivid *ui, double now);
double vv_timers_next(const Vivid *ui);
void vv_pool_free(VvPool *pool);
bool vv_spawn(Vivid *ui, VividWork work, void *input, unsigned action, void (*drop)(void *result), bool slow);
VividAsset vv_asset(Vivid *ui, VividKey key, VividWork work, const void *input, size_t bytes,
                    void (*drop)(void *result), bool slow);
const atomic_bool *vv_asset_cancel(void);

extern const VvHost vv_test_host;
void *vv_test_create(void);
void vv_adopt(VvHub *hub, const VvHost *host, void *data);
double vv_now(void);
double vv_clock(const Vivid *ui);
void vv_pause(void);
void vv_sleep(unsigned ms);
int vv_native(Vivid *ui, unsigned frames);
void vv_dirty_all(VvHub *hub);
/* For loops that call the application, which may open and close windows meanwhile. */
Vivid *vv_window_after(const VvHub *hub, uint64_t *serial, uint64_t last);
void vv_relaunch(const char *path);
bool vv_close_window(Vivid *ui);
void vv_appearance(VvHub *hub, bool dark);
void vv_scrollbars(VvHub *hub, bool hide);
void vv_display_id(char out[40], const char *name);
bool vv_menu_enabled(Vivid *ui, unsigned action, bool disabled);
char *vv_keep(Vivid *ui, char *text);

enum { VV_METADATA_BYTES = 4 * 1024 * 1024 + 8, VV_PICTURE_BYTES = 64 * 1024 * 1024,
    VV_FORMATS = VV_FORMAT_TIFF + 1 };
extern const VividFormat vv_formats[VV_FORMATS];

#endif
