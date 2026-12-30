#ifndef VV_MARKDOWN_WRITER_H
#define VV_MARKDOWN_WRITER_H

#include "../code/highlight.h"
#include "../code/lines.h"
#include "../code/states.h"
#include "view.h"

typedef struct {
    VividKey key;
    VvWire wire;
    VividEditor *editor;
    VvStates states;
    VvMarkStyle style;
    VividColor quote;
    VividColor colors[VV_TOKENS];
    unsigned tab;
    bool readonly, menu;
    bool shows;
    size_t first, last;
    bool leaving;
    bool holding;
    bool points;
} VvWriter;

typedef struct { VvMarkLine is; const char *text; uint32_t bytes; } VvWritten;
VvWritten vv_writer_line(const VvWriter *w, size_t line);

static inline bool vv_written_item(const VvMarkLine *l) {
    return l->kind == VV_LINE_BULLET || l->kind == VV_LINE_ORDERED;
}

static inline bool vv_written_code(const VvMarkLine *l) {
    return l->kind == VV_LINE_CODE || l->kind == VV_LINE_FENCE;
}

static inline bool vv_writer_shows(const VvWriter *w, size_t line) {
    return w->shows && line >= w->first && line <= w->last;
}

void vv_writer_look(Vivid *ui, const VividEditor *e, size_t line, bool measure, VvLook *look, void *context);
void vv_writer_under(Vivid *ui, VividRect bounds, void *context);

typedef struct { size_t line, offset; bool box; unsigned link; } VvAt;
bool vv_writer_at(Vivid *ui, const VvWriter *w, float x, float y, VvAt *place);
bool vv_writer_open(Vivid *ui, const VvWriter *w, const VvAt *place);

bool vv_writer_key(Vivid *ui, VvWriter *w, const VividEvent *event);
void vv_writer_touch(Vivid *ui, VvWriter *w, uint64_t revision);

#endif
