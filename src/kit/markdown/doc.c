#include "block.h"

static size_t front(const char *text, size_t bytes) {
    enum { MOST = 1 << 16 };
    if (bytes < 4 || memcmp(text, "---", 3)) return 0;
    const size_t limit = bytes < MOST ? bytes : MOST;
    VvMarkScan scan = {0};
    for (size_t at = 0; at < limit;) {
        const char *end = memchr(text + at, '\n', bytes - at);
        const size_t to = end ? (size_t)(end - text) : bytes;
        const VvMarkLine l = vv_mark_line(text + at, to - at, &scan);
        if (l.kind != VV_LINE_FRONT) return 0;
        if (at && l.front) return to < bytes ? to + 1 : bytes;
        at = to + 1;
    }
    return 0;
}

static void parse(VvMarkDoc *doc, unsigned from) {
    VvParse p = {.doc = doc, .text = doc->source, .bytes = (uint32_t)doc->bytes};
    const VvBlock first = from < doc->count ? doc->blocks[from] : (VvBlock){.start = (uint32_t)doc->front};
    doc->count = from;
    doc->cells = 0;
    for (unsigned i = 0; i < from; ++i)
        doc->cells += doc->blocks[i].kind == VV_BLOCK_TABLE ? doc->blocks[i].rows *
            doc->blocks[i].columns : 0;
    for (uint32_t at = first.start; at < p.bytes;) {
        const uint32_t end = vv_mark_end(&p, at);
        vv_mark_step(&p, at, end);
        at = end + 1;
    }
    vv_mark_finish(&p);
    if (from && doc->count > from) {
        doc->blocks[from].shared = first.shared;
        doc->blocks[from].spaced = first.spaced;
    }
    doc->parsed = doc->count - from;
    free(p.words);
    free(p.cells);
}

static unsigned resume(const VvMarkDoc *doc, size_t change) {
    unsigned left = 2;
    for (unsigned i = doc->count; i--;)
        if (doc->blocks[i].safe && doc->blocks[i].start <= change && !--left) return i;
    return 0;
}

bool vv_mark_doc(VvMarkDoc *doc, const char *text, size_t bytes, bool breaks) {
    enum { SLACK = 1 << 18, MOST = 1 << 30 };
    if (bytes > MOST) bytes = MOST;
    if (doc->filled && doc->bytes == bytes && doc->breaks == breaks && !memcmp(doc->source, text, bytes))
        return false;
    size_t same = 0;
    const size_t both = doc->bytes < bytes ? doc->bytes : bytes;
    if (doc->filled && doc->breaks == breaks) {
        while (same + 4096 <= both && !memcmp(doc->source + same, text + same, 4096)) same += 4096;
        while (same < both && doc->source[same] == text[same]) same++;
    }
    if (bytes + 1 > doc->room) {
        const size_t room = bytes + 1 + bytes / 2;
        char *more = realloc(doc->source, room);
        if (!more) return false;
        doc->source = more;
        doc->room = room;
    }
    memcpy(doc->source + same, text + same, bytes - same);
    doc->source[bytes] = 0;
    doc->bytes = bytes;
    const size_t matter = front(doc->source, bytes);
    unsigned from = matter == doc->front ? resume(doc, same) : 0;
    if (!from || doc->arena.held > doc->settled * 4 + SLACK) {
        from = 0;
        vv_arena_free(&doc->arena);
        doc->count = 0;
    }
    doc->front = matter;
    doc->breaks = breaks;
    doc->filled = true;
    parse(doc, from);
    if (!from) doc->settled = doc->arena.held;
    return true;
}

void vv_mark_doc_free(VvMarkDoc *doc) {
    vv_arena_free(&doc->arena);
    free(doc->blocks);
    free(doc->source);
    *doc = (VvMarkDoc){0};
}
