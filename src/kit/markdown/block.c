#include "block.h"

enum { STEPS = 8 };

uint32_t vv_mark_end(const VvParse *p, uint32_t start) {
    const char *end = start < p->bytes ? memchr(p->text + start, '\n', p->bytes - start) : NULL;
    return end ? (uint32_t)(end - p->text) : p->bytes;
}

static bool blank(const char *text, uint32_t bytes, uint32_t at) {
    while (at < bytes && vv_blank(text[at])) at++;
    return at >= bytes;
}

static bool quote(const char *text, uint32_t bytes, uint32_t *at) {
    uint32_t to = *at;
    vv_mark_blank(text, bytes, &to, 0, UINT32_MAX);
    if (to >= bytes || text[to] != '>') return false;
    *at = to + 1;
    if (*at < bytes && text[*at] == ' ') ++*at;
    return true;
}

unsigned vv_mark_match(const VvParse *p, const char *text, uint32_t bytes, uint32_t *at) {
    for (unsigned i = 0; i < p->depth; ++i) {
        const VvNest *n = &p->nest[i];
        if (n->mark == '>') {
            if (!quote(text, bytes, at)) return i;
            continue;
        }
        if (blank(text, bytes, *at)) continue;
        uint32_t to = *at;
        const uint32_t wide = vv_mark_blank(text, bytes, &to, 0, n->width);
        if (wide < n->width) {
            VvMarkScan scan = {.before = 1};
            const VvMarkLine l = wide >= n->column + 2u ? vv_mark_line(text + to, bytes - to, &scan) :
                (VvMarkLine){0};
            if (l.quotes || (l.kind != VV_LINE_BULLET && (l.kind != VV_LINE_ORDERED || l.number != 1)))
                return i;
        }
        *at = to;
    }
    return p->depth;
}

static void close(VvParse *p, unsigned depth) {
    if (depth < p->depth) p->depth = depth;
    if (p->depth < p->shared) p->shared = p->depth;
}

static bool push(VvParse *p, VvNest nest) {
    if (p->depth == VV_NEST) return false;
    p->nest[p->depth++] = nest;
    return true;
}

static void text_line(VvParse *p, const char *text, uint32_t start, uint32_t bytes) {
    uint32_t end = bytes;
    while (end > start && vv_blank(text[end - 1])) end--;
    if (start >= end) return;
    if (p->length) {
        if (p->hard && p->words[p->length - 1] == '\\') p->length--;
        vv_mark_append(p, p->hard || p->doc->breaks ? "\n" : " ", 1);
    }
    uint32_t slashes = 0;
    while (end - slashes > start && text[end - 1 - slashes] == '\\') slashes++;
    p->hard = slashes % 2 || (bytes - end >= 2 && text[bytes - 1] == ' ' && text[bytes - 2] == ' ');
    vv_mark_append(p, text + start, end - start);
}

static bool code_line(VvParse *p, const char *text, uint32_t bytes) {
    uint32_t at = 0;
    for (unsigned i = 0; i < p->depth; ++i) {
        if (p->nest[i].mark != '>') vv_mark_blank(text, bytes, &at, 0, p->nest[i].width);
        else if (!quote(text, bytes, &at)) { vv_mark_finish(p); return false; }
    }
    uint32_t end = at, n = 0;
    vv_mark_blank(text, bytes, &end, 0, UINT32_MAX);
    while (end < bytes && text[end] == (char)p->fence) { end++; n++; }
    if (n >= p->fence_length && blank(text, bytes, end)) { vv_mark_finish(p); return true; }
    vv_mark_blank(text, bytes, &at, 0, p->fence_indent);
    if (p->now.rows++) vv_mark_append(p, "\n", 1);
    vv_mark_append(p, text + at, bytes - at);
    return true;
}

static void leaf(VvParse *p, const char *text, uint32_t bytes, const VvMarkLine *l,
                 const VvMarkScan *scan, uint32_t next) {
    switch (l->kind) {
        case VV_LINE_HEADING:
            vv_mark_begin(p, VV_BLOCK_HEADING);
            p->now.level = l->level;
            vv_mark_append(p, text + l->content, l->end - l->content);
            vv_mark_finish(p);
            return;
        case VV_LINE_RULE:
            vv_mark_begin(p, VV_BLOCK_RULE);
            vv_mark_finish(p);
            return;
        case VV_LINE_FENCE:
            vv_mark_begin(p, VV_BLOCK_CODE);
            p->now.language = l->language;
            p->fence = scan->fence;
            p->fence_length = scan->length;
            p->fence_indent = l->indent;
            return;
        default:
            if (l->kind != VV_LINE_BLANK && vv_mark_table(p, text + l->start, bytes - l->start, next)) return;
            vv_mark_begin(p, VV_BLOCK_TEXT);
            text_line(p, text, l->start, bytes);
    }
}

static bool continues(const VvParse *p, const VvMarkLine *l, bool inside) {
    if (!p->open || p->now.kind != VV_BLOCK_TEXT || l->quotes) return false;
    return l->kind == VV_LINE_TEXT || l->kind == VV_LINE_TABLE ||
        (inside && p->length && l->kind == VV_LINE_ORDERED && l->number != 1);
}

void vv_mark_step(VvParse *p, uint32_t start, uint32_t end) {
    const char *text = p->text + start;
    uint32_t bytes = end - start, at = 0;
    if (bytes && text[bytes - 1] == '\r') bytes--;
    if (p->open && p->now.kind == VV_BLOCK_CODE && code_line(p, text, bytes)) return;
    if (p->open && p->now.kind == VV_BLOCK_TABLE && start == p->now.box) return;
    const unsigned kept = vv_mark_match(p, text, bytes, &at);
    const bool inside = kept == p->depth;
    p->line = start;
    p->safe = true;
    for (unsigned i = 0; i < kept; ++i) p->safe = p->safe && p->nest[i].mark == '>';
    VvMarkScan scan = {.before = 1, .outer = (uint8_t)kept};
    VvMarkLine l = vv_mark_line(text + at, bytes - at, &scan);
    if (l.kind == VV_LINE_BLANK && !l.quotes) {
        vv_mark_finish(p);
        close(p, kept);
        p->spaced = true;
        return;
    }
    if (inside && p->open && p->now.kind == VV_BLOCK_TABLE && !l.quotes &&
            (l.kind == VV_LINE_TEXT || l.kind == VV_LINE_TABLE) &&
            vv_mark_row(p, text + at + l.start, bytes - at - l.start)) return;
    if (continues(p, &l, inside) && (inside || p->length)) {
        if (l.kind != VV_LINE_TABLE || !inside || !vv_mark_table(p, text + at + l.start,
            bytes - at - l.start, end + 1))
            text_line(p, text + at, l.start, bytes - at);
        return;
    }
    if (inside && p->open && p->now.kind == VV_BLOCK_TEXT && !p->length && !p->now.task) {
        p->line = p->now.start;
        p->safe = p->now.safe;
        p->spaced = p->now.spaced;
        p->shared = p->now.shared;
        p->open = false;
    }
    vv_mark_finish(p);
    close(p, kept);
    for (unsigned step = 0;; ++step) {
        for (unsigned i = 0; i < l.quotes; ++i) push(p, (VvNest){.mark = '>'});
        const bool item = l.kind == VV_LINE_BULLET || l.kind == VV_LINE_ORDERED;
        const VvNest nest = {l.mark, (uint16_t)(l.indent < 999 ? l.indent : 999),
            (uint16_t)(l.columns < 999 ? l.columns : 999), l.number};
        if (!item || step == STEPS || !push(p, nest)) break;
        at += l.content;
        if (l.task) {
            vv_mark_begin(p, VV_BLOCK_TEXT);
            p->now.task = true;
            p->now.checked = l.checked;
            p->now.box = start + at - l.content + l.box + 1;
            text_line(p, text, at, bytes);
            return;
        }
        scan = (VvMarkScan){.before = 1, .outer = (uint8_t)p->depth};
        l = vv_mark_line(text + at, bytes - at, &scan);
    }
    leaf(p, text + at, bytes - at, &l, &scan, end + 1);
}
