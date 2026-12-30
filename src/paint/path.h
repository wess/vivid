#ifndef VIVID_PATH_H
#define VIVID_PATH_H
#include "../internal.h"

typedef enum { VV_MOVE_TO, VV_LINE_TO, VV_QUAD_TO, VV_CUBIC_TO, VV_CLOSE_PATH } VvVerb;
struct VividPath {
    uint8_t *verbs;
    float *values;
    unsigned verb_count, verb_capacity, value_count, value_capacity;
    float x, y, start_x, start_y;
    bool failed;
};

enum { VV_MAX_POINTS = 1 << 20 };

typedef VividMatrix VvMatrix;
#define VV_IDENTITY (VvMatrix){1, 0, 0, 1, 0, 0}
VvMatrix vv_matrix(VvMatrix m, VvMatrix n);
bool vv_matrix_invert(VvMatrix m, VvMatrix *out);
float vv_matrix_scale(VvMatrix m);
void vv_path_transform(VividPath *path, VvMatrix m);
bool vv_path_bounds(const VividPath *path, VividRect *out);
bool vv_path_data(VividPath *path, const char *text, const char *end);
bool vv_scan_to(const char **text, const char *end, float *out);

bool vv_outline_add(VvOutline *o, float x, float y, bool move, bool smooth);
void vv_outline_transform(VvOutline *o, VvMatrix m);
bool vv_outline_bounds(const VvOutline *o, VividRect *out);

typedef VividCap VvCap;
typedef VividJoin VvJoin;
typedef struct { float width, miter; VvCap cap; VvJoin join; } VvPen;
bool vv_stroke(const VvOutline *in, VvPen pen, VvOutline *out);
bool vv_dash(const VvOutline *in, const float *dashes, unsigned count, float offset, VvOutline *out);

/* Work goes down by about one per nanosecond, and it is false when that wasn't enough. */
bool vv_coverage_within(const VvOutline *o, bool even_odd, bool crisp, float dx, float dy, unsigned w,
                        unsigned h, uint8_t *mask, int64_t *work);

typedef struct {
    float scale, width, even_odd, x, y;
    float round, cap, join, miter, offset, dashes[VV_DASHES];
    unsigned count;
} VvMask;
typedef struct { uint32_t fill, end; const VvBrush *brush; VividRect area; } VvStamp;
void vv_mask_draw(Vivid *ui, const VividPath *path, VividPoint at, const VvMask *s, VvStamp look);
#endif
