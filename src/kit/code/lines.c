#include "lines.h"

VvLines vv_lines_of(const VividEditor *e) {
    const size_t low = vv_low(e->selection), high = vv_high(e->selection);
    VvLines l = {vivid_editor_line_at(e, low), vivid_editor_line_at(e, high)};
    if (l.last > l.first && high == vivid_editor_line_start(e, l.last)) l.last--;
    return l;
}

bool vv_lines_splice(VividEditor *e, size_t start, size_t end, const char *text, size_t bytes,
                     VividRange selection) {
    const size_t limit = e->options.limit ? e->options.limit : SIZE_MAX;
    if (vv_locked(e) || e->marking || bytes > limit || e->bytes - (end - start) > limit - bytes) return false;
    return vivid_editor_splice(e, start, end, text, selection);
}

typedef struct { size_t position, result; bool edge; } Follow;

static void follow(Follow *f, size_t start, size_t bytes, size_t out, const VvLineEdit *edit) {
    if (f->position < start || f->position > start + bytes) return;
    size_t at = f->position - start;
    if (at > edit->at || (at == edit->at && !f->edge))
        at = (at > edit->at + edit->remove ? at - edit->remove : edit->at) + edit->bytes;
    f->result = out + at;
}

bool vv_lines_edit(VividEditor *e, VvLineEach each, const void *context) {
    const VvLines l = vv_lines_of(e);
    const size_t start = vivid_editor_line_start(e, l.first), end = vivid_editor_line_end(e, l.last);
    const bool some = e->selection.anchor != e->selection.head,
        forward = e->selection.anchor < e->selection.head;
    Follow anchor = {e->selection.anchor, SIZE_MAX, some && forward}, head = {e->selection.head,
        SIZE_MAX, some && !forward};
    size_t added = 0;
    for (size_t i = l.first; i <= l.last; ++i) {
        const size_t at = vivid_editor_line_start(e, i);
        added += each(e->text + at, vivid_editor_line_end(e, i) - at, context).bytes;
    }
    char *out = malloc(end - start + added + 1);
    if (!out) return false;
    size_t n = 0;
    bool changed = false;
    for (size_t i = l.first; i <= l.last; ++i) {
        const size_t at = vivid_editor_line_start(e, i), bytes = vivid_editor_line_end(e, i) - at;
        const char *line = e->text + at;
        const VvLineEdit edit = each(line, bytes, context);
        const size_t rest = edit.at + edit.remove;
        follow(&anchor, at, bytes, start + n, &edit);
        follow(&head, at, bytes, start + n, &edit);
        memcpy(out + n, line, edit.at);
        n += edit.at;
        if (edit.bytes) memcpy(out + n, edit.insert, edit.bytes);
        n += edit.bytes;
        memcpy(out + n, line + rest, bytes - rest);
        n += bytes - rest;
        if (i < l.last) out[n++] = '\n';
        changed |= edit.bytes || edit.remove;
    }
    out[n] = 0;
    if (anchor.result == SIZE_MAX) anchor.result = anchor.position - end + start + n;
    if (head.result == SIZE_MAX) head.result = head.position - end + start + n;
    const bool ok = changed && vv_lines_splice(e, start, end, out, n,
        (VividRange){anchor.result, head.result});
    vv_forget(e, out, n);
    return ok;
}

size_t vv_lines_blank(const char *line, size_t bytes, unsigned tab, unsigned *columns) {
    size_t at = 0;
    unsigned column = 0;
    for (; at < bytes && (line[at] == ' ' || line[at] == '\t') && column < 1u << 20; ++at)
        column += line[at] == '\t' ? tab - column % tab : 1;
    if (columns) *columns = column;
    return at;
}

size_t vv_lines_indent(char *out, unsigned columns, unsigned tab, bool hard) {
    size_t n = 0;
    if (columns > 64) columns = 64;
    if (hard) for (; columns >= tab; columns -= tab) out[n++] = '\t';
    while (columns--) out[n++] = ' ';
    out[n] = 0;
    return n;
}
