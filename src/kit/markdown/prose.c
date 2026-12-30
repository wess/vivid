#include "block.h"

enum { LENGTH = 1 << 30, BLOCKS = 1 << 21 };

bool vv_mark_append(VvParse *p, const char *text, size_t bytes) {
    if (!vv_reserve((void **)&p->words, &p->room, (size_t)p->length + bytes, 1, LENGTH)) return false;
    if (bytes) memcpy(p->words + p->length, text, bytes);
    p->length += (unsigned)bytes;
    return true;
}

VvProse vv_mark_prose(VvArena *arena, const char *text, size_t bytes) {
    char *copy = vv_string(arena, text, bytes);
    if (!copy) return (VvProse){.text = "", .line = vv_mark_inline(arena, "", 0)};
    return (VvProse){copy, (uint32_t)bytes, vv_mark_inline(arena, copy, bytes)};
}

static const VvNest *nest(const VvParse *p) {
    const VvBlock *last = p->doc->count ? &p->doc->blocks[p->doc->count - 1] : NULL;
    const size_t bytes = p->depth * sizeof(VvNest);
    if (!bytes) return NULL;
    if (last && last->depth == p->depth && !memcmp(last->nest, p->nest, bytes)) return last->nest;
    VvNest *copy = vv_alloc(&p->doc->arena, bytes);
    if (copy) memcpy(copy, p->nest, bytes);
    return copy;
}

void vv_mark_begin(VvParse *p, VvBlockKind kind) {
    vv_mark_finish(p);
    const VvNest *around = nest(p);
    const unsigned depth = around ? p->depth : 0;
    p->now = (VvBlock){
        .kind = (uint8_t)kind, .start = p->line, .safe = p->safe, .spaced = p->spaced, .nest = around,
        .depth = (uint8_t)depth, .shared = (uint8_t)(p->shared < depth ? p->shared : depth),
    };
    p->shared = p->depth;
    p->spaced = p->hard = false;
    p->length = p->cell_count = 0;
    p->open = true;
}

void vv_mark_finish(VvParse *p) {
    if (!p->open) return;
    p->open = false;
    VvMarkDoc *doc = p->doc;
    if (!vv_reserve((void **)&doc->blocks, &doc->capacity, (size_t)doc->count + 1, sizeof(VvBlock), BLOCKS))
        return;
    if (p->now.kind == VV_BLOCK_TABLE) {
        VvProse *cells = p->cell_count ? vv_alloc(&doc->arena, p->cell_count * sizeof(*cells)) : NULL;
        uint8_t *aligns = vv_alloc(&doc->arena, p->now.columns);
        if (!cells || !aligns) return;
        memcpy(cells, p->cells, p->cell_count * sizeof(*cells));
        memcpy(aligns, p->aligns, p->now.columns);
        p->now.cells = cells;
        p->now.aligns = aligns;
        p->now.rows = p->cell_count / p->now.columns;
        doc->cells += p->cell_count;
    } else if (p->now.kind == VV_BLOCK_CODE) {
        const char *code = vv_string(&doc->arena, p->words ? p->words : "", p->length);
        if (!code) return;
        p->now.prose = (VvProse){.text = code, .bytes = p->length};
    } else p->now.prose = vv_mark_prose(&doc->arena, p->words ? p->words : "", p->length);
    doc->blocks[doc->count++] = p->now;
}
