#include "bracket.h"

enum { SEARCH = 128 * 1024 };

typedef struct {
    const VividEditor *e;
    const VvStates *s;
    VvToken *tokens;
    unsigned room;
    char open, close;
    size_t spent;
} Search;

char vv_bracket_other(char c) {
    static const char pairs[] = "()[]{}";
    const char *p = c ? strchr(pairs, c) : NULL;
    return !p ? 0 : (p - pairs) % 2 ? p[-1] : p[1];
}

static VvSource scan(Search *q, size_t line) {
    const size_t start = vivid_editor_line_start(q->e, line),
        bytes = vivid_editor_line_end(q->e, line) - start;
    VvSource s = {.text = q->e->text + start, .bytes = bytes};
    if (q->s->language == VV_LANGUAGE_NONE || bytes > VV_LONG_LINE) return s;
    if (vv_reserve((void **)&q->tokens, &q->room, bytes + 1, sizeof(*q->tokens), VV_LONG_LINE + 1)) {
        s.tokens = q->tokens;
        s.room = q->room;
        VvScan state = vv_states_at(q->s, line);
        vv_scan_line(q->s->language, &s, &state);
    }
    return s;
}

static VividToken kind(const VvSource *s, size_t at) {
    unsigned low = 0, high = s->count;
    while (low < high) {
        const unsigned middle = low + (high - low) / 2;
        if (s->tokens[middle].end <= at) low = middle + 1;
        else high = middle;
    }
    return low < s->count && s->tokens[low].start <= at ? (VividToken)s->tokens[low].kind : VV_TOKEN_TEXT;
}

static bool counts(const VvSource *s, size_t at) {
    const VividToken k = kind(s, at);
    return k != VV_TOKEN_STRING && k != VV_TOKEN_COMMENT;
}

static bool walk(Search *q, size_t line, size_t column, bool back, unsigned depth, size_t *found) {
    for (bool first = true; line < q->e->lines && q->spent < SEARCH; first = false) {
        const size_t start = vivid_editor_line_start(q->e, line),
            bytes = vivid_editor_line_end(q->e, line) - start;
        const char *text = q->e->text + start;
        q->spent += bytes + 16;
        if (memchr(text, q->open, bytes) || memchr(text, q->close, bytes)) {
            const VvSource s = scan(q, line);
            for (size_t i = back ? (first ? column : bytes) : (first ? column : 0); back ? i > 0 : i < bytes;
                    i += back ? (size_t)-1 : 1) {
                const size_t at = back ? i - 1 : i;
                if ((text[at] != q->open && text[at] != q->close) || !counts(&s, at)) continue;
                if ((text[at] == q->open) != back) depth++;
                else if (!--depth) { *found = start + at; return true; }
            }
        }
        if (back && !line) return false;
        line += back ? (size_t)-1 : 1;
    }
    return false;
}

VvPair vv_bracket_pair(const VividEditor *e, const VvStates *s, size_t offset) {
    VvPair p = {0};
    Search q = {.e = e, .s = s};
    const size_t line = vivid_editor_line_at(e, offset), start = vivid_editor_line_start(e, line),
        end = vivid_editor_line_end(e, line);
    for (unsigned after = 0; after < 2 && !p.found; ++after) {
        if (after ? offset >= end : offset == start) continue;
        const size_t at = after ? offset : offset - 1;
        const char c = e->text[at], other = vv_bracket_other(c);
        if (!other) continue;
        const VvSource tokens = scan(&q, line);
        if (!counts(&tokens, at - start)) continue;
        const bool opens = vv_bracket_opens(c);
        q.open = opens ? c : other;
        q.close = opens ? other : c;
        p.found = true;
        p.at = at;
        p.matched = walk(&q, line, at - start + opens, !opens, 1, &p.other);
        if (!p.matched && q.spent >= SEARCH) p.found = false;
    }
    free(q.tokens);
    return p;
}

bool vv_bracket_open(const VividEditor *e, const VvStates *s, size_t offset, char close, size_t *at) {
    Search q = {.e = e, .s = s, .open = vv_bracket_other(close), .close = close};
    const size_t line = vivid_editor_line_at(e, offset);
    const bool ok = walk(&q, line, offset - vivid_editor_line_start(e, line), true, 1, at);
    free(q.tokens);
    return ok;
}

bool vv_bracket_quoted(const VividEditor *e, const VvStates *s, size_t offset) {
    Search q = {.e = e, .s = s};
    const size_t line = vivid_editor_line_at(e, offset), at = offset - vivid_editor_line_start(e, line);
    const VvSource t = scan(&q, line);
    bool inside = false;
    for (unsigned i = 0; i < t.count && t.tokens[i].start < at && !inside; ++i) {
        const VvToken *k = &t.tokens[i];
        if ((k->kind != VV_TOKEN_STRING && k->kind != VV_TOKEN_COMMENT) || k->end < at) continue;
        const char last = t.text[k->end - 1];
        const bool closed = k->kind == VV_TOKEN_COMMENT ? k->end - k->start > 3 && last == '/' &&
            t.text[k->end - 2] == '*' : k->end - k->start > 1 && strchr("\"'`#", last) != NULL;
        inside = k->end > at || !closed;
    }
    free(q.tokens);
    return inside;
}
