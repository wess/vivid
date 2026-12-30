#ifndef VV_MARKDOWN_VIEW_H
#define VV_MARKDOWN_VIEW_H

#include "block.h"
#include <vivid/kit/markdown.h>

typedef struct {
    VividColor ink, dimmed, border, accent, link, code, marked, marked_ink;
    const char *font, *mono;
    float em;
} VvMarkStyle;
VvMarkStyle vv_mark_style(const Vivid *ui, float em, VividColor accent, VividColor ink);
typedef struct { float size, line, above, below; } VvMarkSize;
VvMarkSize vv_mark_size(unsigned level);
VividSpan vv_mark_span(const VvMarkStyle *style, const VvRun *run, size_t start, size_t end);
void vv_mark_box(Vivid *ui, VividRect box, bool checked, const VvMarkStyle *style);

float vv_mark_number(uint32_t number, float em);
void vv_mark_bullet(Vivid *ui, VividPoint center, const VvMarkStyle *style);

typedef struct {
    VvMarkDoc doc;
    VvWire wire;
    VvMarkStyle style;
    VividMarkdownImage image;
    void *image_context;
    bool live, copies;
    bool whole;
    VividKey hovered;
    unsigned over;
    unsigned at;
    unsigned rows;
} VvReader;

bool vv_reader_skip(Vivid *ui, VividId parent, VvReader *r, VividKey key, float rows);
const char *vv_reader_plain(Vivid *ui, const VvProse *p);
void vv_reader_words(Vivid *ui, VividId parent, VvReader *r, VividKey key,
                     const VvProse *prose, VividNode node);
void vv_reader_table(Vivid *ui, VividId parent, VvReader *r, VividKey key, const VvBlock *b);
void vv_reader_code(Vivid *ui, VividId parent, VvReader *r, VividKey key, const VvBlock *b);

#endif
