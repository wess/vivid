#include "editor.h"

enum { EDITS = 10000, BYTES = 32 * 1024 * 1024 };

static size_t weight(const VvEdit *s) { return s->removed_bytes + s->inserted_bytes; }

static void drop(VividEditor *e, VvEdit *s) {
    e->history -= weight(s);
    vv_forget(e, s->removed, s->removed_bytes);
    vv_forget(e, s->inserted, s->inserted_bytes);
    *s = (VvEdit){0};
}

void vv_history_clear(VividEditor *e) {
    for (unsigned i = 0; i < e->edit_count; ++i) drop(e, &e->edits[i]);
    e->edit_count = e->edit_at = 0;
    e->open = false;
}

static void trim(VividEditor *e) {
    unsigned old = 0;
    size_t bytes = e->history;
    while (old < e->edit_at && (e->edit_count - old > EDITS || bytes > BYTES))
        bytes -= weight(&e->edits[old++]);
    if (!old) return;
    for (unsigned i = 0; i < old; ++i) drop(e, &e->edits[i]);
    memmove(e->edits, e->edits + old, (e->edit_count - old) * sizeof(*e->edits));
    e->edit_count -= old;
    e->edit_at -= old;
}

static char *copy(const char *text, size_t bytes) {
    char *out = malloc(bytes + 1);
    if (!out) return NULL;
    memcpy(out, text, bytes);
    out[bytes] = 0;
    return out;
}

static bool extend(VividEditor *e, char **text, size_t *size, const char *more, size_t bytes, bool front) {
    char *out = malloc(*size + bytes + 1);
    if (!out) return false;
    memcpy(out + (front ? bytes : 0), *text, *size);
    memcpy(out + (front ? 0 : *size), more, bytes);
    out[*size + bytes] = 0;
    vv_forget(e, *text, *size);
    *text = out;
    *size += bytes;
    e->history += bytes;
    return true;
}

static bool join(VividEditor *e, size_t start, size_t end, const char *text, size_t bytes) {
    VvEdit *s = e->open && e->edit_at && e->edit_at == e->edit_count ? &e->edits[e->edit_at - 1] : NULL;
    if (!s) return false;
    if (bytes && start == end && s->inserted_bytes && s->at + s->inserted_bytes == start)
        return extend(e, &s->inserted, &s->inserted_bytes, text, bytes, false);
    if (bytes || s->inserted_bytes || start == end) return false;
    if (end == s->at && extend(e, &s->removed, &s->removed_bytes, e->text + start, end - start, true)) {
        s->at = start;
        return true;
    }
    return start == s->at && extend(e, &s->removed, &s->removed_bytes, e->text + start, end - start, false);
}

bool vv_edit(VividEditor *e, size_t start, size_t end, const char *raw, bool joins) {
    if (start > end || end > e->bytes) return false;
    size_t bytes = 0;
    char *text = vv_clean(e, raw, &bytes);
    if (!text) return false;
    if (start == end && !bytes) { free(text); return false; }
    const size_t limit = e->options.limit;
    if (limit && e->bytes - (end - start) + bytes > limit) {
        const size_t room = limit > e->bytes - (end - start) ? limit - (e->bytes - (end - start)) : 0;
        size_t fit = 0;
        for (size_t next; (next = vv_grapheme_next(text, bytes, fit)) <= room && fit < bytes;) fit = next;
        bytes = fit;
        text[bytes] = 0;
        if (start == end && !bytes) { vv_forget(e, text, 0); return false; }
    }
    const VividRange before = e->selection;
    const VividRange after = {start + bytes, start + bytes};
    bool ok = joins && join(e, start, end, text, bytes);
    if (ok) {
        e->edits[e->edit_at - 1].after = after;
    } else {
        VvEdit s = {.at = start, .removed_bytes = end - start, .inserted_bytes = bytes,
                    .removed = copy(e->text + start, end - start), .inserted = copy(text, bytes),
                    .before = before, .after = after};
        ok = s.removed && s.inserted &&
             vv_reserve((void **)&e->edits, &e->edit_capacity, (size_t)e->edit_at + 1, sizeof(s), EDITS * 2);
        if (!ok) { vv_forget(e, s.removed, end - start); vv_forget(e, s.inserted, bytes); }
        else {
            while (e->edit_count > e->edit_at) drop(e, &e->edits[--e->edit_count]);
            e->edits[e->edit_count++] = s;
            e->edit_at = e->edit_count;
            e->history += weight(&s);
        }
    }
    /* Without a record of the edit, undo would corrupt the text. */
    const bool done = vv_splice(e, start, end, text, bytes);
    if (!ok || !done) vv_history_clear(e);
    vv_forget(e, text, bytes);
    if (!done) return false;
    e->selection = after;
    e->marked = (VividRange){0, 0};
    e->marking = false;
    e->open = joins && ok;
    trim(e);
    return true;
}

static bool replay(VividEditor *e, bool undo) {
    if (!e || vv_locked(e)) return false;
    if (e->marking) { vv_unmark(e); return true; }
    if (undo ? !e->edit_at : e->edit_at == e->edit_count) return false;
    const VvEdit *s = &e->edits[undo ? e->edit_at - 1 : e->edit_at];
    const bool ok = undo ? vv_splice(e, s->at, s->at + s->inserted_bytes, s->removed, s->removed_bytes) :
                           vv_splice(e, s->at, s->at + s->removed_bytes, s->inserted, s->inserted_bytes);
    if (!ok) return false;
    e->selection = undo ? s->before : s->after;
    e->edit_at += undo ? -1u : 1u;
    e->open = false;
    return true;
}

bool vivid_editor_undo(VividEditor *e) { return replay(e, true); }
bool vivid_editor_redo(VividEditor *e) { return replay(e, false); }
bool vivid_editor_can_undo(const VividEditor *e) { return e && e->edit_at > 0; }
bool vivid_editor_can_redo(const VividEditor *e) { return e && e->edit_at < e->edit_count; }
void vivid_editor_commit(VividEditor *e) { if (e) e->open = false; }
