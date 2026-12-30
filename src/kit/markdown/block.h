#ifndef VV_MARKDOWN_BLOCK_H
#define VV_MARKDOWN_BLOCK_H

#include "inline.h"

enum { VV_NEST = 16, VV_TABLE_COLUMNS = 64 };

typedef VividMarkdownNest VvNest;
typedef VividMarkdownProse VvProse;
typedef VividMarkdownBlockKind VvBlockKind;
typedef VividMarkdownBlock VvBlock;

typedef struct {
    VvBlock *blocks;
    unsigned count, capacity;
    char *source;
    size_t bytes, room;
    size_t front;
    size_t settled;
    VvArena arena;
    unsigned cells;
    unsigned parsed;
    bool breaks, filled;
} VvMarkDoc;
bool vv_mark_doc(VvMarkDoc *doc, const char *text, size_t bytes, bool breaks);
void vv_mark_doc_free(VvMarkDoc *doc);

typedef struct {
    VvMarkDoc *doc;
    const char *text;
    uint32_t bytes;
    VvNest nest[VV_NEST];
    unsigned depth, shared;
    bool spaced, open, safe;
    VvBlock now;
    char *words;
    unsigned length, room;
    bool hard;
    uint32_t line;
    uint8_t fence, fence_length;
    uint32_t fence_indent;
    VvProse *cells;
    unsigned cell_count, cell_room;
    uint8_t aligns[VV_TABLE_COLUMNS];
} VvParse;

void vv_mark_step(VvParse *p, uint32_t start, uint32_t end);
void vv_mark_begin(VvParse *p, VvBlockKind kind);
void vv_mark_finish(VvParse *p);
bool vv_mark_append(VvParse *p, const char *text, size_t bytes);
VvProse vv_mark_prose(VvArena *arena, const char *text, size_t bytes);
unsigned vv_mark_match(const VvParse *p, const char *text, uint32_t bytes, uint32_t *at);
uint32_t vv_mark_end(const VvParse *p, uint32_t start);
bool vv_mark_table(VvParse *p, const char *text, uint32_t bytes, uint32_t next);
bool vv_mark_row(VvParse *p, const char *text, uint32_t bytes);

#endif
