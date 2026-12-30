#include "row.h"
#include "view.h"

typedef struct {
    const char *text;
    char *shown;
    VividMarkdownRun *runs;
    VividMarkdownPart *parts;
    VividMarkdownRow *row;
    size_t room;
} Build;

static bool start(VvArena *arena, Build *b, size_t runs) {
    b->room = runs + 4;
    b->shown = vv_alloc(arena, b->row->source_bytes + 1);
    b->runs = vv_alloc(arena, b->room * sizeof(*b->runs));
    b->parts = vv_alloc(arena, b->room * sizeof(*b->parts));
    return b->shown && b->runs && b->parts;
}

static void show(Build *b, uint32_t from, uint32_t to, uint8_t flags, uint32_t link) {
    VividMarkdownRow *r = b->row;
    if (from >= to || r->run_count == b->room) return;
    const uint32_t at = (uint32_t)r->bytes, bytes = to - from;
    VividMarkdownPart *last = r->part_count ? &b->parts[r->part_count - 1] : NULL;
    memcpy(b->shown + at, b->text + from, bytes);
    if (last && last->source + last->source_bytes == from) last->source_bytes = last->shown_bytes += bytes;
    else b->parts[r->part_count++] = (VividMarkdownPart){from, at, bytes, bytes};
    b->runs[r->run_count++] = (VividMarkdownRun){at, at + bytes, link, flags};
    r->bytes += bytes;
}

static void table(Build *b, uint32_t bytes) {
    bool rule = true;
    for (uint32_t i = 0; i < bytes && rule; ++i) rule = vv_blank(b->text[i]) || strchr("|:-", b->text[i]);
    for (uint32_t at = 0; at < bytes;) {
        const bool bar = b->text[at] == '|';
        uint32_t end = at + 1;
        while (end < bytes && (b->text[end] == '|') == bar) end++;
        show(b, at, end, bar || rule ? VV_IS_SYNTAX : 0, 0);
        at = end;
    }
}

static void words(Build *b, const VvInline *in, bool marks) {
    const VvMarkLine *is = &b->row->line;
    const bool item = is->kind == VV_LINE_BULLET || is->kind == VV_LINE_ORDERED;
    const uint32_t bytes = (uint32_t)b->row->source_bytes;
    if (!item && (marks || is->kind == VV_LINE_TEXT))
        show(b, marks ? 0 : is->inner, is->content, VV_IS_SYNTAX, 0);
    if (bytes > VV_LONG_LINE) show(b, is->content, is->end, 0, 0);
    for (unsigned i = 0; i < in->run_count; ++i) {
        const VvRun *run = &in->runs[i];
        if (marks || !(run->flags & VV_IS_SYNTAX))
            show(b, is->content + run->start, is->content + run->end, run->flags, run->link);
    }
    if (marks || is->kind != VV_LINE_HEADING)
        show(b, is->end, bytes, is->kind == VV_LINE_HEADING ? VV_IS_SYNTAX : 0, 0);
}

void vv_mark_sizes(const VvMarkLine *is, VividMarkdownRow *r) {
    *r = (VividMarkdownRow){.line = *is};
    const bool fence = is->kind == VV_LINE_FENCE;
    const bool fixed = fence || is->kind == VV_LINE_CODE || is->kind == VV_LINE_FRONT ||
        is->kind == VV_LINE_TABLE;
    const VvMarkSize m = fixed ? (VvMarkSize){0.88f, 1.55f, fence && is->fence ? 0.2f : 0,
        fence && !is->fence ? 0.2f : 0}
                               : vv_mark_size(is->kind == VV_LINE_HEADING ? is->level : 0);
    r->size = m.size;
    r->line_height = m.line;
    r->above = m.above;
    r->below = m.below;
}

static bool links(VvArena *arena, const VvInline *in, VividMarkdownRow *r) {
    VividMarkdownLink *all = in->link_count ? vv_alloc(arena, in->link_count * sizeof(*all)) : NULL;
    if (in->link_count && !all) return false;
    const uint32_t by = r->line.content;
    for (unsigned i = 0; i < in->link_count; ++i) {
        const VvLink *l = &in->links[i];
        all[i] = (VividMarkdownLink){l->start + by, l->end + by, l->words + by, l->words_end + by,
            l->target + by, l->target_end + by, l->kind};
    }
    r->links = all;
    r->link_count = in->link_count;
    return true;
}

bool vv_mark_show(VvArena *arena, const char *text, uint32_t bytes, const VvMarkLine *is, bool marks,
                  VividMarkdownRow *row) {
    vv_mark_sizes(is, row);
    row->source_bytes = bytes;
    Build b = {.text = text, .row = row};
    const bool cells = is->kind == VV_LINE_TABLE && bytes <= VV_LONG_LINE;
    const bool prose = is->kind <= VV_LINE_ORDERED && bytes <= VV_LONG_LINE;
    const VvInline in = prose ? vv_mark_inline(arena, text + is->content, is->end - is->content) :
        (VvInline){0};
    if (!start(arena, &b, cells ? bytes : in.run_count) || !links(arena, &in, row)) return false;
    switch (is->kind) {
        case VV_LINE_CODE: show(&b, 0, bytes, 0, 0); break;
        case VV_LINE_FENCE: show(&b, marks ? 0 : is->fence ? is->info : bytes, bytes, VV_IS_SYNTAX, 0); break;
        case VV_LINE_FRONT: show(&b, 0, bytes, VV_IS_SYNTAX, 0); break;
        case VV_LINE_RULE: if (marks) show(&b, 0, bytes, VV_IS_SYNTAX, 0); break;
        case VV_LINE_TABLE: if (cells) table(&b, bytes); else show(&b, 0, bytes, VV_IS_SYNTAX, 0); break;
        default: words(&b, &in, marks);
    }
    b.shown[row->bytes] = 0;
    row->text = b.shown;
    row->runs = b.runs;
    row->parts = b.parts;
    return true;
}

size_t vivid_markdown_shown(const VividMarkdownRow *r, size_t source) {
    for (unsigned i = 0; r && i < r->part_count; ++i) {
        const VividMarkdownPart *p = &r->parts[i];
        if (source < p->source) return p->shown;
        if (source - p->source <= p->source_bytes) return p->shown + (source - p->source);
    }
    return r ? r->bytes : 0;
}

size_t vivid_markdown_source(const VividMarkdownRow *r, size_t shown) {
    for (unsigned i = 0; r && i < r->part_count; ++i) {
        const VividMarkdownPart *p = &r->parts[i];
        if (shown >= p->shown && shown - p->shown < p->shown_bytes) return p->source + (shown - p->shown);
    }
    return r ? r->source_bytes : 0;
}
