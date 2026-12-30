#include "editor.h"

enum { LIMIT = 64 * 1024 * 1024 };

void vv_forget(const VividEditor *e, char *text, size_t bytes) {
    if (text && e->options.secret) vivid_erase(text, bytes);
    free(text);
}

/* A secret never leaves copies behind, so it can't use realloc. */
static bool grow(VividEditor *e, size_t bytes) {
    if (bytes + 1 <= e->capacity) return true;
    size_t capacity = e->capacity ? e->capacity : 64;
    while (capacity < bytes + 1) capacity += capacity / 2 + 64;
    char *text = e->options.secret ? malloc(capacity) : realloc(e->text, capacity);
    if (!text) return false;
    if (e->options.secret) {
        if (e->text) memcpy(text, e->text, e->bytes + 1);
        vv_forget(e, e->text, e->capacity);
    }
    e->text = text;
    e->capacity = capacity;
    return true;
}

size_t vivid_editor_line_at(const VividEditor *e, size_t offset) {
    if (!e) return 0;
    size_t low = 0, high = e->lines;
    while (high - low > 1) {
        const size_t middle = low + (high - low) / 2;
        if (e->starts[middle] <= offset) low = middle;
        else high = middle;
    }
    return low;
}

bool vv_splice(VividEditor *e, size_t start, size_t end, const char *text, size_t bytes) {
    const size_t limit = e->options.limit ? e->options.limit : LIMIT;
    const size_t kept = e->bytes - (end - start);
    if (bytes > limit || kept > limit - bytes) return false;
    size_t added = 0;
    for (const char *p = text; bytes && (p = memchr(p, '\n', bytes - (size_t)(p - text))); ++p) {
        added++;
        if ((size_t)(p + 1 - text) >= bytes) break;
    }
    const size_t first = vivid_editor_line_at(e, start), last = vivid_editor_line_at(e, end);
    const size_t removed = last - first, lines = e->lines - removed + added;
    if (!grow(e, kept + bytes) ||
        !vv_reserve((void **)&e->starts, &e->starts_capacity, lines, sizeof(*e->starts), (size_t)LIMIT + 1))
        return false;
    memmove(e->text + start + bytes, e->text + end, e->bytes - end + 1);
    if (bytes) memcpy(e->text + start, text, bytes);
    if (e->options.secret && kept + bytes < e->bytes)
        vivid_erase(e->text + kept + bytes + 1, e->bytes - kept - bytes);
    e->bytes = kept + bytes;
    memmove(e->starts + first + 1 + added, e->starts + last + 1, (e->lines - last - 1) * sizeof(*e->starts));
    size_t at = first + 1;
    for (size_t i = 0; i < bytes; ++i) if (text[i] == '\n') e->starts[at++] = start + i + 1;
    for (; at < lines; ++at) e->starts[at] = e->starts[at] - (end - start) + bytes;
    e->lines = (unsigned)lines;
    e->changes[++e->revision % VV_CHANGES] = (VvChange){e->revision, first, removed, added};
    return true;
}

char *vv_clean(const VividEditor *e, const char *text, size_t *bytes) {
    const bool secret = e->options.secret, single = !e->options.multiline;
    size_t size = strlen(text);
    while (single && size && (text[size - 1] == '\n' || text[size - 1] == '\r')) size--;
    char *out = size <= SIZE_MAX / 3 - 1 ? malloc(size * 3 + 1) : NULL;
    if (!out) return NULL;
    size_t n = 0;
    for (const char *p = text, *end = text + size; p < end;) {
        if (secret && single) {
            if (*p == '\r' || *p == '\n') { p++; continue; }
        } else {
            if (*p == '\r') {
                if (p[1] != '\n') out[n++] = single ? ' ' : '\n';
                p++;
                continue;
            }
            if (*p == '\n' && single) { out[n++] = ' '; p++; continue; }
            if ((unsigned char)*p < 32 && *p != '\n' && *p != '\t') { p++; continue; }
        }
        n += vv_encode(vv_utf8(&p), out + n);
    }
    out[n] = 0;
    *bytes = n;
    return out;
}

VividEditor *vivid_editor(VividEditorOptions options) {
    static atomic_uint_fast64_t made;
    VividEditor *e = calloc(1, sizeof(*e));
    if (!e) return NULL;
    e->id = atomic_fetch_add(&made, 1) + 1;
    e->options = options;
    e->lines = 1;
    e->revision = 1;
    if (!grow(e, 0) || !vv_reserve((void **)&e->starts, &e->starts_capacity, 1, sizeof(*e->starts), LIMIT)) {
        free(e->text);
        free(e);
        return NULL;
    }
    e->text[0] = 0;
    e->starts[0] = 0;
    return e;
}

static void destroy(VividEditor *e) {
    vv_history_clear(e);
    vv_forget(e, e->text, e->capacity);
    free(e->edits);
    free(e->starts);
    free(e);
}

/* An application can free an editor inside that editor's own event, so it waits for the next frame. */
void vivid_editor_free(VividEditor *e) {
    if (!e || e->dead) return;
    if (!e->holders) { destroy(e); return; }
    if (e->options.secret) vivid_editor_set(e, "");
    e->marking = false;
    e->marked = (VividRange){0, 0};
    e->dead = true;
}

bool vv_editor_hold(Vivid *ui, VividEditor *e) {
    if (!vv_reserve((void **)&ui->editors, &ui->editor_capacity, (size_t)ui->editor_count + 1,
            sizeof(*ui->editors), VV_MAX_NODES)) return false;
    ui->editors[ui->editor_count++] = e;
    e->holders++;
    return true;
}

void vv_editors_drop(Vivid *ui, unsigned count) {
    for (unsigned i = 0; i < count; ++i) {
        VividEditor *e = ui->editors[i];
        if (!--e->holders && e->dead) destroy(e);
    }
    ui->editor_count -= count;
    if (count) memmove(ui->editors, ui->editors + count, ui->editor_count * sizeof(*ui->editors));
}

const char *vivid_editor_text(const VividEditor *e) { return e ? e->text : ""; }
size_t vivid_editor_length(const VividEditor *e) { return e ? e->bytes : 0; }
uint64_t vivid_editor_revision(const VividEditor *e) { return e ? e->revision : 0; }
bool vv_editor_secret(const VividEditor *e) { return e && e->options.secret; }
bool vv_editor_masked(const VividEditor *e) { return e && vv_masked(e); }
size_t vivid_editor_lines(const VividEditor *e) { return e ? e->lines : 0; }

size_t vivid_editor_line_start(const VividEditor *e, size_t line) {
    return !e ? 0 : line < e->lines ? e->starts[line] : e->bytes;
}

size_t vivid_editor_line_end(const VividEditor *e, size_t line) {
    return !e ? 0 : line + 1 < e->lines ? e->starts[line + 1] - 1 : e->bytes;
}

void vivid_editor_highlight(VividEditor *e, VividHighlight highlight, void *context) {
    if (!e) return;
    e->highlight = highlight;
    e->highlight_context = context;
}
