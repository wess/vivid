#include "code.h"

enum { STEP = 1 << 20 };

static unsigned char lower(char c) { return (unsigned char)(c >= 'A' && c <= 'Z' ? c + 32 : c); }

size_t vv_find_text(const char *text, size_t bytes, const char *needle, size_t size,
                    size_t from, bool cased) {
    if (!size || size > bytes) return SIZE_MAX;
    const unsigned char first = lower(needle[0]);
    for (size_t at = from; at <= bytes - size; ++at) {
        if (cased) {
            const char *hit = memchr(text + at, needle[0], bytes - size - at + 1);
            if (!hit) return SIZE_MAX;
            at = (size_t)(hit - text);
            if (!memcmp(hit, needle, size)) return at;
        } else if (lower(text[at]) == first) {
            size_t i = 1;
            while (i < size && lower(text[at + i]) == lower(needle[i])) i++;
            if (i == size) return at;
        }
    }
    return SIZE_MAX;
}

void vv_find_free(VvFind *f) {
    vivid_editor_free(f->query);
    vivid_editor_free(f->with);
    free(f->matches);
    *f = (VvFind){0};
}

static size_t size_of(const VvFind *f) { return f->query ? vivid_editor_length(f->query) : 0; }

void vv_find_open(Vivid *ui, VvCode *c, bool replace) {
    VvFind *f = &c->find;
    const VividEditor *e = c->editor;
    if (!f->query) f->query = vivid_editor((VividEditorOptions){.limit = 256});
    if (!f->with) f->with = vivid_editor((VividEditorOptions){.limit = 100000});
    if (!f->query || !f->with) return;
    const size_t low = vv_low(e->selection), high = vv_high(e->selection);
    if (high > low && high - low <= 200 && !memchr(e->text + low, '\n', high - low)) {
        char *text = vv_string(&ui->arena, e->text + low, high - low);
        if (text) vivid_editor_set(f->query, text);
    }
    vivid_editor_select(f->query, 0, vivid_editor_length(f->query));
    f->open = true;
    f->replacing = replace;
    f->origin = low;
    const VividId id = vv_lookup(ui, vivid_subkey(c->key, "query"));
    if (id) vv_focus(ui, id, false);
    ui->dirty = true;
}

void vv_find_close(Vivid *ui, VvCode *c) {
    c->find.open = false;
    const VividId id = vv_lookup(ui, c->key);
    if (id) vv_focus(ui, id, false);
    ui->dirty = true;
}

static bool pick(VvCode *c, size_t at) {
    if (at == SIZE_MAX) return false;
    vivid_editor_select(c->editor, at, at + size_of(&c->find));
    return true;
}

bool vv_find_step(VvCode *c, bool back) {
    const VvFind *f = &c->find;
    const VividEditor *e = c->editor;
    const size_t size = size_of(f);
    if (!size) return false;
    const char *needle = vivid_editor_text(f->query);
    size_t at = back ? vivid_editor_find(e, needle, vv_low(e->selection), true, f->cased) :
                       vv_find_text(e->text, e->bytes, needle, size, vv_high(e->selection), f->cased);
    if (at == SIZE_MAX) at = back ? vivid_editor_find(e, needle, SIZE_MAX, true, f->cased) :
                                    vv_find_text(e->text, e->bytes, needle, size, 0, f->cased);
    return pick(c, at);
}

void vv_find_first(VvCode *c) {
    const VvFind *f = &c->find;
    const size_t size = size_of(f), from = f->origin < c->editor->bytes ? f->origin : 0;
    const char *needle = size ? vivid_editor_text(f->query) : "";
    size_t at = vv_find_text(c->editor->text, c->editor->bytes, needle, size, from, f->cased);
    if (at == SIZE_MAX) at = vv_find_text(c->editor->text, c->editor->bytes, needle, size, 0, f->cased);
    pick(c, at);
}

bool vv_find_run(VvCode *c) {
    VvFind *f = &c->find;
    const VividEditor *e = c->editor;
    const size_t size = size_of(f);
    if (!f->open || !size) { f->count = 0; f->asked = 0; return false; }
    const uint64_t asked = vivid_editor_revision(f->query);
    if (f->source != e->id || f->revision != e->revision || f->asked != asked || f->asked_cased != f->cased) {
        f->source = e->id;
        f->revision = e->revision;
        f->asked = asked;
        f->asked_cased = f->cased;
        f->count = 0;
        f->scanned = 0;
    }
    const char *needle = vivid_editor_text(f->query);
    const size_t end = e->bytes - f->scanned > STEP ? f->scanned + STEP : e->bytes;
    for (size_t at = f->scanned; f->count < VV_MATCHES;) {
        at = vv_find_text(e->text, end, needle, size, at, f->cased);
        if (at == SIZE_MAX) break;
        if (!vv_reserve((void **)&f->matches, &f->capacity, (size_t)f->count + 1,
                sizeof(*f->matches), VV_MATCHES)) break;
        f->matches[f->count++] = at;
        at += size;
        f->scanned = at;
    }
    if (f->count >= VV_MATCHES || end == e->bytes) { f->scanned = e->bytes; return false; }
    if (f->scanned < end - size + 1) f->scanned = end - size + 1;
    return true;
}

unsigned vv_find_current(const VvCode *c) {
    const VvFind *f = &c->find;
    const size_t start = vv_low(c->editor->selection);
    if (vv_high(c->editor->selection) - start != size_of(f)) return 0;
    unsigned low = 0, high = f->count;
    while (low < high) {
        const unsigned middle = low + (high - low) / 2;
        if (f->matches[middle] < start) low = middle + 1;
        else high = middle;
    }
    return low < f->count && f->matches[low] == start ? low + 1 : 0;
}

static bool replace_all(VvCode *c, const char *needle, size_t size, const char *with, size_t room) {
    VividEditor *e = c->editor;
    const bool cased = c->find.cased;
    size_t count = 0, first = SIZE_MAX, last = 0;
    for (size_t at = 0; (at = vv_find_text(e->text, e->bytes, needle, size, at, cased)) != SIZE_MAX;
            at += size) {
        if (!count++) first = at;
        last = at + size;
    }
    if (!count || (room > size && (SIZE_MAX / 2 - e->bytes) / count < room - size)) return false;
    const size_t total = last - first - count * size + count * room;
    char *out = malloc(total + 1);
    if (!out) return false;
    size_t n = 0;
    for (size_t at = first; at < last;) {
        const size_t hit = vv_find_text(e->text, last, needle, size, at, cased);
        const size_t end = hit == SIZE_MAX ? last : hit;
        memcpy(out + n, e->text + at, end - at);
        n += end - at;
        if (hit == SIZE_MAX) break;
        memcpy(out + n, with, room);
        n += room;
        at = hit + size;
    }
    out[n] = 0;
    const bool ok = vv_lines_splice(e, first, last, out, n, (VividRange){first, first});
    vv_forget(e, out, n);
    return ok;
}

bool vv_find_replace(VvCode *c, bool all) {
    const VvFind *f = &c->find;
    VividEditor *e = c->editor;
    const size_t size = size_of(f), low = vv_low(e->selection);
    if (!size || !f->with || vv_locked(e)) return false;
    const char *needle = vivid_editor_text(f->query), *with = vivid_editor_text(f->with);
    const size_t room = vivid_editor_length(f->with);
    if (all) return replace_all(c, needle, size, with, room);
    const bool selected = vv_high(e->selection) - low == size &&
                          vv_find_text(e->text + low, size, needle, size, 0, f->cased) == 0;
    if (selected && !vv_lines_splice(e, low, low + size, with, room, (VividRange){low + room, low + room}))
        return false;
    return vv_find_step(c, false) || selected;
}
