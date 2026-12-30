#include "inline.h"

typedef struct {
    uint32_t at, length, left, used;
    uint32_t before, after;
    char c;
    bool opens, closes;
} Mark;

typedef struct { VvPass *p; Mark *marks; uint32_t count, room; } Marks;

static bool word(char c) { return (unsigned char)c >= 0x80 || !(vv_mark_space(c) || vv_mark_sign(c)); }

static void found(Marks *m, uint32_t at, uint32_t end, uint32_t from, uint32_t to) {
    const char *text = m->p->text, c = text[at];
    const char before = at > from ? text[at - 1] : ' ', after = end < to ? text[end] : ' ';
    const uint32_t n = end - at;
    if ((c == '~' || c == '=') && n != 2) return;
    bool opens = !vv_mark_space(after) && (word(after) || !word(before));
    bool closes = !vv_mark_space(before) && (word(before) || !word(after));
    if (c == '_' || c == '=') { opens = opens && !word(before); closes = closes && !word(after); }
    if ((!opens && !closes) || m->count == m->room) return;
    const uint32_t i = m->count++;
    m->marks[i] = (Mark){.at = at, .length = n, .left = n, .c = c, .opens = opens,
        .closes = closes, .before = i};
    if (i) m->marks[i - 1].after = i + 1;
}

static void unlink_mark(Marks *m, uint32_t i) {
    const Mark *k = &m->marks[i];
    if (k->before) m->marks[k->before - 1].after = k->after;
    if (k->after) m->marks[k->after - 1].before = k->before;
}

static void pair(Marks *m, uint32_t open, uint32_t close) {
    Mark *a = &m->marks[open], *b = &m->marks[close];
    const uint32_t n = a->left >= 2 && b->left >= 2 ? 2 : 1;
    const uint8_t style = a->c == '~' ? VV_STRIKE_ON : a->c == '=' ? VV_MARKED_ON :
        n == 2 ? VV_BOLD_ON : VV_ITALIC_ON;
    const uint32_t from = a->at + a->used + a->left - n, to = b->at + b->used;
    for (uint32_t i = 0; i < n; ++i) {
        m->p->marks[from + i] |= VV_HIDDEN;
        m->p->marks[to + i] |= VV_HIDDEN;
    }
    m->p->marks[from] |= style;
    m->p->marks[to + n - 1] |= style | VV_STYLE_OFF;
    a->left -= n;
    b->left -= n;
    b->used += n;
}

static unsigned bottom_of(const Mark *k) {
    const unsigned c = k->c == '*' ? 0 : k->c == '_' ? 1 : k->c == '~' ? 2 : 3;
    return (c * 2 + k->opens) * 3 + k->length % 3;
}

static void match(Marks *m) {
    uint32_t bottoms[24] = {0};
    for (uint32_t i = m->count ? 1 : 0; i;) {
        Mark *k = &m->marks[i - 1];
        if (!k->closes) { i = k->after; continue; }
        uint32_t *bottom = &bottoms[bottom_of(k)], o = k->before;
        for (; o && o > *bottom; o = m->marks[o - 1].before) {
            const Mark *a = &m->marks[o - 1];
            if (a->c != k->c || !a->opens) continue;
            if (!((a->closes || k->opens) && (a->length + k->length) % 3 == 0 &&
                    (a->length % 3 || k->length % 3))) break;
        }
        if (!o || o <= *bottom) {
            *bottom = k->before;
            const uint32_t next = k->after;
            if (!k->opens) unlink_mark(m, i - 1);
            i = next;
            continue;
        }
        pair(m, o - 1, i - 1);
        m->marks[o - 1].after = i;
        k->before = o;
        if (!m->marks[o - 1].left) unlink_mark(m, o - 1);
        if (!k->left) { const uint32_t next = k->after; unlink_mark(m, i - 1); i = next; }
    }
}

static void part(Marks *m, uint32_t from, uint32_t to, const VvLink *links, unsigned count) {
    m->count = 0;
    for (uint32_t at = from; at < to;) {
        while (count && links->end <= at) { links++; count--; }
        if (count && links->start <= at) { at = links->end; continue; }
        const char c = m->p->text[at];
        if ((c != '*' && c != '_' && c != '~' && c != '=') || m->p->marks[at] & VV_TAKEN) { at++; continue; }
        uint32_t end = at + 1;
        while (end < to && m->p->text[end] == c && !(m->p->marks[end] & VV_TAKEN)) end++;
        found(m, at, end, from, to);
        at = end;
    }
    match(m);
}

void vv_mark_emphasis(VvPass *p) {
    Marks m = {.p = p};
    char last = 0;
    for (uint32_t i = 0; i < p->bytes; ++i) {
        const char c = p->text[i];
        m.room += c != last && (c == '*' || c == '_' || c == '~' || c == '=');
        last = p->marks[i] & VV_TAKEN ? 0 : c;
    }
    if (!m.room || !(m.marks = vv_alloc(p->arena, m.room * sizeof(*m.marks)))) return;
    part(&m, 0, p->bytes, p->links, p->link_count);
    for (unsigned i = 0; i < p->link_count; ++i) {
        const VvLink *l = &p->links[i];
        if (l->kind != VV_TO_NOTE) part(&m, l->words, l->words_end, NULL, 0);
    }
}
