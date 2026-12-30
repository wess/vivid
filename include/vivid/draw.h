#ifndef VIVID_DRAW_H
#define VIVID_DRAW_H

#include <vivid/text.h>

/* Draws inside a node's bounds. Coordinates are window points. */
typedef void (*VividPaint)(Vivid *ui, VividRect bounds, void *context);
/* The size of what a node paints. Zero as the width asks for the least that the content needs, and
   the height is below zero when it follows. It can run several times in a frame. */
typedef VividSize (*VividMeasure)(Vivid *ui, VividSize room, void *context);

typedef struct {
    VividRect rect;
    VividColor fill, gradient, outline;
    VividCorners corners;
    VividEdges borders;
    float radius, border, gradient_angle, blur, hatch;
    bool use_gradient, dashed;
    /* As in VividLook. */
    bool oklab;
    float gradient_start, gradient_end, hatch_gap;
} VividQuad;

/* Call these from a VividPaint callback. */
void vivid_draw_quad(Vivid *ui, VividQuad quad);
void vivid_draw_rect(Vivid *ui, VividRect rect, VividColor color, float radius);
void vivid_draw_line(Vivid *ui, VividPoint from, VividPoint to, float width, VividColor color);
void vivid_draw_dashes(Vivid *ui, VividPoint from, VividPoint to, float width, float dash,
                       VividColor color);
void vivid_draw_polyline(Vivid *ui, const VividPoint *points, size_t count, float width,
                         VividColor color);
void vivid_draw_circle(Vivid *ui, VividPoint center, float radius, VividColor color);
/* Angles in degrees, clockwise from twelve o'clock. A width of zero fills a pie slice. */
void vivid_draw_arc(Vivid *ui, VividPoint center, float radius, float width, float start,
                    float sweep, VividColor color);
void vivid_draw_text(Vivid *ui, VividPoint at, const VividText *text, float width,
                     VividColor color);
void vivid_draw_image(Vivid *ui, VividRect rect, VividImage image, VividRect source, float radius,
                      float alpha);
typedef struct {
    VividRect source; /* The part to show, in pixels. All of it when empty. */
    VividCorners corners;
    float radius;         /* Adds to the corners. */
    float fade;           /* From zero, opaque, to one, invisible. */
    float turn;           /* In degrees, around the middle. */
    VividPoint zoom;      /* Resizes it around the middle, and mirrors it below zero. Zero is one. */
    bool gray;
    bool tint; /* Uses the image as a mask for the ink. Vivid's icons are masks already. */
    VividColor ink;
} VividImageStyle;
void vivid_draw_picture(Vivid *ui, VividRect rect, VividImage image, VividImageStyle style);
void vivid_draw_clip(Vivid *ui, VividRect rect); /* Lasts until vivid_draw_unclip. */
void vivid_draw_unclip(Vivid *ui);

/* Vector paths. Vivid caches the coverage of a path that is drawn again unchanged. */
typedef struct VividPath VividPath;
VividPath *vivid_path(void);
void vivid_path_free(VividPath *path);
void vivid_path_clear(VividPath *path);
void vivid_path_move(VividPath *path, float x, float y);
void vivid_path_line(VividPath *path, float x, float y);
void vivid_path_quad(VividPath *path, float cx, float cy, float x, float y);
void vivid_path_cubic(VividPath *path, float ax, float ay, float bx, float by, float x, float y);
void vivid_path_arc(VividPath *path, float rx, float ry, float turn, bool large, bool sweep,
                    float x, float y);
void vivid_path_close(VividPath *path);
void vivid_path_polygon(VividPath *path, const VividPoint *points, size_t count, bool closed);
/* Reads SVG path data such as "M4 6h16". Returns false when the data is malformed. */
bool vivid_path_svg(VividPath *path, const char *data);

/* These change what the path has so far. Later parts are not moved. */
void vivid_path_translate(VividPath *path, float x, float y);
void vivid_path_scale(VividPath *path, float x, float y);
void vivid_path_rotate(VividPath *path, float degrees); /* Clockwise around zero. */
typedef struct { float a, b, c, d, e, f; } VividMatrix; /* x' = ax + cy + e, y' = bx + dy + f. */
void vivid_path_transform(VividPath *path, VividMatrix matrix);
/* What the path covers without a stroke. False when it has no points. */
bool vivid_path_bounds(const VividPath *path, VividRect *bounds);

typedef enum { VV_CAP_BUTT, VV_CAP_ROUND, VV_CAP_SQUARE } VividCap;
/* A miter goes back to a bevel at the limit. Clip cuts it there instead. */
typedef enum { VV_JOIN_MITER, VV_JOIN_ROUND, VV_JOIN_BEVEL, VV_JOIN_CLIP } VividJoin;
enum { VV_DASHES = 32 };
/* How vivid_draw_path draws. Lengths are in units of the path. */
typedef struct {
    VividPoint at;
    float scale; /* Zero is one. */
    bool even_odd;
    float width; /* Of a stroke. Zero fills the path. */
    VividCap cap;
    VividJoin join;
    float miter; /* The longest miter in line widths. Zero is 4. */
    /* The lengths of a dash, a gap, a dash and so on, over and over. At most VV_DASHES of them. */
    const float *dashes;
    size_t dash_count;
    float dash_offset; /* Where in the pattern the path starts. */
    VividColor fill, gradient;
    float gradient_angle, gradient_start, gradient_end, hatch, hatch_gap; /* As for a VividQuad. */
    bool use_gradient, oklab;
    VividRect area;       /* What the gradient spans, in window points. The path and half the stroke
                             around it when empty. */
} VividPathStyle;
void vivid_draw_path(Vivid *ui, const VividPath *path, VividPathStyle style);
/* A single color. The stroke has round ends and corners. */
void vivid_draw_fill(Vivid *ui, const VividPath *path, VividPoint at, float scale, bool even_odd,
                     VividColor color);
void vivid_draw_stroke(Vivid *ui, const VividPath *path, VividPoint at, float scale, float width,
                       VividColor color);

/* Rasterizes an SVG document at a pixel size. Monochrome icons can be tinted. */
VividImage vivid_svg(Vivid *ui, VividKey key, const char *svg, size_t bytes, unsigned width,
                     unsigned height);
/* Decodes on the UI thread, which Picture and vivid_asset don't. Zero when the data can't be read.
   */
VividImage vivid_picture_data(Vivid *ui, VividKey key, const void *data, size_t bytes);
VividImage vivid_picture_file(Vivid *ui, const char *path);

#endif
