#ifndef VIVID_EDITOR_VIEW_H
#define VIVID_EDITOR_VIEW_H
#include "editor.h"

/* Shown text that stands for source text, as offsets from the start of the line. */
typedef struct { uint32_t source, shown, source_bytes, shown_bytes; } VvPart;

typedef struct {
    const char *text;
    const VvPart *parts;
    const VividSpan *spans;
    size_t part_count, span_count;
    const char *font;
    unsigned weight;
    float size, line_height;
    float above, below, left, right;
} VvLook;

typedef struct {
    void (*line)(Vivid *ui, const VividEditor *e, size_t line, bool measure, VvLook *look, void *context);
    void *context; /* Has to last until the next frame. */
    uint64_t version;
    VividColor caret, placeholder;
    bool flat;
    bool no_caret, readonly;
} VvDress;

typedef struct {
    const VividEditor *editor;
    uint64_t source, revision, version, dressed;
    VvDress dress;
    float *heights; /* Below zero is a guess, and zero has to be measured. */
    double *tops;
    unsigned lines, capacity, top_capacity, known;
    unsigned loose;
    unsigned guess;
    float width, row, scroll_x, goal;
    bool holds_goal, measuring;
    VividUnit unit;
    VividRange origin;
    uint64_t wide_revision, wide_look;
    size_t wide_line;
    float wide_row;
    float wide;
    uint64_t turned, torn;
} VvView;

VvView *vv_view(Vivid *ui, VividId id);
void vv_view_again(Vivid *ui, const VvView *v);
void vv_view_dress(Vivid *ui, VividId id, VvDress dress);
bool vv_view_dressed(const Vivid *ui, const VvView *v);
void vv_view_forget(VvView *v, size_t first, size_t last);
bool vv_view_wraps(const Vivid *ui, VividId id);
float vv_view_height(const Vivid *ui, VividId id);
void vv_view_measured(Vivid *ui, VvView *v, size_t line, float height);
float vv_view_top(Vivid *ui, VividId id, size_t line, float width);
size_t vv_view_line_at(Vivid *ui, VividId id, float y, float width, float *top);
void vv_view_settle(Vivid *ui, VividId id, float width, size_t first);

typedef struct {
    VvText *text;
    VvLook look;
    size_t line, start, bytes;
    float room, height;
} VvShown;
bool vv_view_row(Vivid *ui, VividId id, size_t line, float width, VvShown *row);
size_t vv_row_shown(const VvShown *row, size_t offset);
size_t vv_row_source(const VvShown *row, size_t shown);
typedef void (*VvBand)(Vivid *ui, VividRect rect, void *context);
void vv_row_bands(Vivid *ui, const VvShown *row, VividPoint at, size_t from, size_t to,
                  VvBand each, void *context);

typedef bool (*VvEach)(Vivid *ui, const VvShown *row, VividPoint at, void *context);
void vv_view_each(Vivid *ui, VividId id, VividRect clip, VvEach each, void *context);
VividPoint vv_view_origin(Vivid *ui, VividId id);
VividRect vv_view_inner(const Vivid *ui, VividId id);
size_t vv_view_at(Vivid *ui, VividId id, float x, float y);
VividRect vv_view_caret(Vivid *ui, VividId id, size_t offset);
#endif
