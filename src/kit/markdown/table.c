#include "block.h"

#include <vivid/text.h>

enum { CELLS = 1 << 17 };

static bool cell(const char *text, uint32_t bytes, uint32_t *at, uint32_t *start, uint32_t *end) {
    if (*at >= bytes) return false;
    uint32_t to = *at;
    while (to < bytes && text[to] != '|') to += text[to] == '\\' && to + 1 < bytes ? 2 : 1;
    *start = *at;
    *end = to < bytes ? to : bytes;
    *at = to + 1;
    while (*start < *end && vv_blank(text[*start])) ++*start;
    while (*end > *start && vv_blank(text[*end - 1])) --*end;
    return true;
}

static uint32_t inner(const char *text, uint32_t bytes, uint32_t *at) {
    while (bytes && vv_blank(text[bytes - 1])) bytes--;
    *at = 0;
    while (*at < bytes && vv_blank(text[*at])) ++*at;
    if (*at < bytes && text[*at] == '|') ++*at;
    uint32_t slashes = 0;
    while (slashes + 1 < bytes && text[bytes - 2 - slashes] == '\\') slashes++;
    if (bytes > *at && text[bytes - 1] == '|' && slashes % 2 == 0) bytes--;
    return bytes;
}

static uint32_t count(const char *text, uint32_t bytes) {
    uint32_t at, start, end, n = 0;
    bytes = inner(text, bytes, &at);
    while (n <= VV_TABLE_COLUMNS && cell(text, bytes, &at, &start, &end)) n++;
    return n;
}

static uint32_t rules(const char *text, uint32_t bytes, uint8_t *aligns) {
    uint32_t at, start, end, n = 0;
    bytes = inner(text, bytes, &at);
    while (cell(text, bytes, &at, &start, &end)) {
        const bool left = start < end && text[start] == ':', right = end - start > 1 && text[end - 1] == ':';
        start += left;
        end -= right;
        if (start >= end || n == VV_TABLE_COLUMNS) return 0;
        for (; start < end; ++start) if (text[start] != '-') return 0;
        aligns[n++] = right ? left ? VV_TEXT_CENTER : VV_TEXT_END : VV_TEXT_START;
    }
    return n;
}

static bool full(const VvParse *p, unsigned columns) {
    return p->doc->cells + p->cell_count + columns > CELLS;
}

static bool add(VvParse *p, const char *text, uint32_t bytes) {
    const unsigned columns = p->now.columns;
    if (!vv_reserve((void **)&p->cells, &p->cell_room, (size_t)p->cell_count + columns,
            sizeof(VvProse), CELLS)) return false;
    uint32_t at, start = 0, end = 0;
    bytes = inner(text, bytes, &at);
    for (unsigned n = 0; n < columns; ++n) {
        if (!cell(text, bytes, &at, &start, &end)) start = end = 0;
        p->length = 0;
        for (uint32_t i = start; i + 1 < end; ++i) {
            if (text[i] != '\\' || text[i + 1] != '|') continue;
            vv_mark_append(p, text + start, i - start);
            start = ++i;
        }
        vv_mark_append(p, text + start, end - start);
        p->cells[p->cell_count++] = vv_mark_prose(&p->doc->arena, p->words ? p->words : "", p->length);
    }
    return true;
}

bool vv_mark_table(VvParse *p, const char *text, uint32_t bytes, uint32_t next) {
    if (next >= p->bytes || !memchr(text, '|', bytes)) return false;
    const uint32_t columns = count(text, bytes), end = vv_mark_end(p, next);
    if (!columns || columns > VV_TABLE_COLUMNS || full(p, columns)) return false;
    uint32_t at = 0;
    const char *line = p->text + next;
    if (vv_mark_match(p, line, end - next, &at) < p->depth) return false;
    uint8_t aligns[VV_TABLE_COLUMNS];
    if (rules(line + at, end - next - at, aligns) != columns) return false;
    vv_mark_begin(p, VV_BLOCK_TABLE);
    memcpy(p->aligns, aligns, columns);
    p->now.columns = columns;
    p->now.head = true;
    p->now.box = next;
    return add(p, text, bytes);
}

bool vv_mark_row(VvParse *p, const char *text, uint32_t bytes) {
    return memchr(text, '|', bytes) && !full(p, p->now.columns) && add(p, text, bytes);
}
