#include "editor.h"

size_t vv_snap(const VividEditor *e, size_t at) {
    if (at >= e->bytes) return e->bytes;
    while (at && ((unsigned char)e->text[at] & 0xc0) == 0x80) at--;
    return at;
}

bool vivid_editor_set(VividEditor *e, const char *text) {
    if (!e || !text) return false;
    size_t bytes;
    char *clean = vv_clean(e, text, &bytes);
    const bool ok = clean && vv_splice(e, 0, e->bytes, clean, bytes);
    vv_forget(e, clean, ok ? bytes : 0);
    if (!ok) return false;
    vv_history_clear(e);
    e->marking = false;
    e->marked = (VividRange){0, 0};
    e->selection = (VividRange){bytes, bytes};
    return true;
}

VividRange vivid_editor_selection(const VividEditor *e) { return e ? e->selection : (VividRange){0, 0}; }

void vivid_editor_select(VividEditor *e, size_t anchor, size_t head) {
    if (!e) return;
    const VividRange next = {vv_snap(e, anchor), vv_snap(e, head)};
    if (next.anchor != e->selection.anchor || next.head != e->selection.head) e->open = false;
    e->selection = next;
}

bool vivid_editor_replace(VividEditor *e, size_t start, size_t end, const char *text) {
    if (!e || !text) return false;
    vv_settle(e);
    if (start > e->bytes || end > e->bytes) return false;
    const bool ok = vv_edit(e, vv_snap(e, start), vv_snap(e, end), text, false);
    e->open = false;
    return ok;
}

bool vivid_editor_splice(VividEditor *e, size_t start, size_t end, const char *text, VividRange selection) {
    if (!vivid_editor_replace(e, start, end, text)) return false;
    e->selection = (VividRange){vv_snap(e, selection.anchor), vv_snap(e, selection.head)};
    if (e->edit_at) e->edits[e->edit_at - 1].after = e->selection;
    return true;
}

bool vivid_editor_insert(VividEditor *e, const char *text) {
    if (!e || !text || vv_locked(e)) return false;
    vv_unmark(e);
    const size_t start = vv_low(e->selection), end = vv_high(e->selection);
    const bool space = *text == ' ' || *text == '\n' || *text == '\t';
    const bool after = start && (e->text[start - 1] == ' ' || e->text[start - 1] == '\n');
    if (start != end || (space && !after)) e->open = false;
    return vv_edit(e, start, end, text, true);
}

VividRange vivid_editor_marked(const VividEditor *e) {
    return e && e->marking ? e->marked : (VividRange){0, 0};
}

void vv_unmark(VividEditor *e) {
    if (!e->marking) return;
    e->marking = false;
    const size_t start = e->marked.anchor, end = e->marked.head;
    e->marked = (VividRange){0, 0};
    if (vv_splice(e, start, end, "", 0)) e->selection = (VividRange){start, start};
}

void vv_settle(VividEditor *e) {
    if (!e->marking) return;
    const VividRange selection = e->selection;
    const size_t start = e->marked.anchor, bytes = e->marked.head - start;
    char *kept = malloc(bytes + 1);
    if (kept) { memcpy(kept, e->text + start, bytes); kept[bytes] = 0; }
    vv_unmark(e);
    if (kept && vv_edit(e, start, start, kept, false))
        e->selection = (VividRange){vv_snap(e, selection.anchor), vv_snap(e, selection.head)};
    vv_forget(e, kept, bytes);
}

bool vivid_editor_mark(VividEditor *e, const char *text, size_t start, size_t end) {
    if (!e || !text || vv_locked(e)) return false;
    if (!e->marking) {
        if (!*text) return true;
        const size_t low = vv_low(e->selection), high = vv_high(e->selection);
        if (low != high && !vv_edit(e, low, high, "", false)) return false;
        e->open = false;
        e->marked = (VividRange){low, low};
    }
    size_t bytes;
    char *clean = vv_clean(e, text, &bytes);
    const size_t at = e->marked.anchor;
    const bool ok = clean && vv_splice(e, at, e->marked.head, clean, bytes);
    vv_forget(e, clean, ok ? bytes : 0);
    if (!ok) return false;
    e->marking = bytes > 0;
    e->marked = (VividRange){at, at + bytes};
    e->selection = (VividRange){vv_snap(e, at + (start < bytes ? start : bytes)),
                                vv_snap(e, at + (end < bytes ? end : bytes))};
    return true;
}
