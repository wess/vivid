#include "lines.h"

enum { MOST = 16 };

typedef struct { unsigned tab; bool hard, single; char prefix[8]; size_t size, column; } Rule;

static unsigned stops(unsigned tab) { return !tab ? 4 : tab > MOST ? MOST : tab; }

static VvLineEdit indent(const char *line, size_t bytes, const void *context) {
    static const char spaces[MOST + 1] = "                ";
    const Rule *r = context;
    unsigned column;
    const size_t at = vv_lines_blank(line, bytes, r->tab, &column);
    if (at == bytes && !r->single) return (VvLineEdit){0};
    if (r->hard) return (VvLineEdit){at, 0, 1, "\t"};
    return (VvLineEdit){at, 0, r->tab - column % r->tab, spaces};
}

static VvLineEdit outdent(const char *line, size_t bytes, const void *context) {
    const Rule *r = context;
    unsigned column;
    const size_t at = vv_lines_blank(line, bytes, r->tab, &column);
    if (!at) return (VvLineEdit){0};
    if (line[at - 1] == '\t') return (VvLineEdit){at - 1, 1, 0, NULL};
    size_t n = 0;
    while (n < (column - 1) % r->tab + 1 && n < at && line[at - 1 - n] == ' ') n++;
    return (VvLineEdit){at - n, n, 0, NULL};
}

bool vivid_code_indent(VividEditor *e, unsigned tab, bool hard) {
    if (!e || vv_locked(e)) return false;
    const VvLines l = vv_lines_of(e);
    return vv_lines_edit(e, indent, &(Rule){.tab = stops(tab), .hard = hard, .single = l.first == l.last});
}

bool vivid_code_outdent(VividEditor *e, unsigned tab) {
    return e && !vv_locked(e) && vv_lines_edit(e, outdent, &(Rule){.tab = stops(tab)});
}

static bool commented(const char *line, size_t bytes, size_t at, const Rule *r) {
    return bytes - at >= r->size && !memcmp(line + at, r->prefix, r->size);
}

static VvLineEdit comment(const char *line, size_t bytes, const void *context) {
    const Rule *r = context;
    const size_t at = vv_lines_blank(line, bytes, 1, NULL);
    if (at == bytes && !r->single) return (VvLineEdit){0};
    return (VvLineEdit){r->column < at ? r->column : at, 0, r->size + 1, r->prefix};
}

static VvLineEdit uncomment(const char *line, size_t bytes, const void *context) {
    const Rule *r = context;
    const size_t at = vv_lines_blank(line, bytes, 1, NULL);
    if (at == bytes || !commented(line, bytes, at, r)) return (VvLineEdit){0};
    return (VvLineEdit){at, r->size + (at + r->size < bytes && line[at + r->size] == ' '), 0, NULL};
}

bool vivid_code_comment(VividEditor *e, VividLanguage language) {
    const char *prefix = vv_comment_prefix(language);
    Rule r = {.column = SIZE_MAX};
    if (!e || vv_locked(e) || !prefix || strlen(prefix) + 1 >= sizeof(r.prefix)) return false;
    r.size = strlen(prefix);
    memcpy(r.prefix, prefix, r.size);
    r.prefix[r.size] = ' ';
    const VvLines l = vv_lines_of(e);
    bool all = true, any = false;
    for (size_t i = l.first; i <= l.last; ++i) {
        const size_t start = vivid_editor_line_start(e, i), bytes = vivid_editor_line_end(e, i) - start;
        const size_t at = vv_lines_blank(e->text + start, bytes, 1, NULL);
        if (at == bytes) continue;
        any = true;
        all &= commented(e->text + start, bytes, at, &r);
        if (at < r.column) r.column = at;
    }
    r.single = !any && l.first == l.last;
    return vv_lines_edit(e, any && all ? uncomment : comment, &r);
}

static VividRange moved(VividRange r, size_t by, bool back) {
    return back ? (VividRange){r.anchor - by, r.head - by} : (VividRange){r.anchor + by, r.head + by};
}

bool vivid_code_move(VividEditor *e, bool up) {
    if (!e || vv_locked(e)) return false;
    const VvLines l = vv_lines_of(e);
    if (up ? !l.first : l.last + 1 >= e->lines) return false;
    const size_t from = vivid_editor_line_start(e, up ? l.first - 1 : l.first);
    const size_t to = vivid_editor_line_end(e, up ? l.last : l.last + 1);
    const size_t split = vivid_editor_line_start(e, up ? l.first : l.last + 1);
    const size_t front = split - 1 - from, back = to - split;
    char *out = malloc(to - from + 1);
    if (!out) return false;
    memcpy(out, e->text + split, back);
    out[back] = '\n';
    memcpy(out + back + 1, e->text + from, front);
    out[to - from] = 0;
    VividRange next = moved(e->selection, (up ? front : back) + 1, up);
    if (next.anchor > e->bytes) next.anchor = e->bytes;
    if (next.head > e->bytes) next.head = e->bytes;
    const bool ok = vv_lines_splice(e, from, to, out, to - from, next);
    vv_forget(e, out, to - from);
    return ok;
}

bool vivid_code_duplicate(VividEditor *e, bool up) {
    if (!e || vv_locked(e)) return false;
    const VvLines l = vv_lines_of(e);
    const size_t start = vivid_editor_line_start(e, l.first), end = vivid_editor_line_end(e, l.last),
        bytes = end - start;
    char *out = malloc(bytes + 2);
    if (!out) return false;
    out[0] = '\n';
    memcpy(out + 1, e->text + start, bytes);
    out[bytes + 1] = 0;
    const bool ok = vv_lines_splice(e, end, end, out, bytes + 1,
        up ? e->selection : moved(e->selection, bytes + 1, false));
    vv_forget(e, out, bytes + 1);
    return ok;
}

bool vivid_code_delete(VividEditor *e) {
    if (!e || vv_locked(e)) return false;
    const VvLines l = vv_lines_of(e);
    size_t start = vivid_editor_line_start(e, l.first), end = vivid_editor_line_end(e, l.last);
    const size_t column = e->selection.head - vivid_editor_line_start(e,
        vivid_editor_line_at(e, e->selection.head));
    size_t line = start;
    if (end < e->bytes) end++;
    else if (start) { start--; line = vivid_editor_line_start(e, l.first - 1); }
    if (start == end) return false;
    if (!vv_lines_splice(e, start, end, "", 0, (VividRange){start, start})) return false;
    const size_t last = vivid_editor_line_end(e, vivid_editor_line_at(e, line));
    const size_t at = line + column < last ? line + column : last;
    vivid_editor_select(e, at, at);
    return true;
}
