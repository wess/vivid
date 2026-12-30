#include "document.h"

/* A few lines of nested entities can ask for more text than any memory holds. */
enum { DEEP = 10, MOST = 64, GROWTH = 4 << 20 };
typedef struct { VvSlice name, value; } Entity;
typedef struct { const char *s, *end; } Text;
typedef struct { char *text; unsigned used, room, limit; } Out;

static bool blank(char c) { return c == ' ' || (c >= 9 && c <= 13); }
static bool starts(Text t, const char *word) {
    const size_t n = strlen(word);
    return (size_t)(t.end - t.s) >= n && !memcmp(t.s, word, n);
}

static void skip(Text *t) { while (t->s < t->end && blank(*t->s)) t->s++; }

static unsigned declared(Text t, Entity *out) {
    unsigned n = 0;
    while (n < MOST && t.s < t.end && (t.s = memchr(t.s, '<', (size_t)(t.end - t.s)))) {
        if (!starts(t, "<!ENTITY")) { t.s++; continue; }
        t.s += 8;
        skip(&t);
        Entity e = {.name = {t.s, 0}};
        while (t.s < t.end && !blank(*t.s) && *t.s != '>' && *t.s != '"' && *t.s != '\'') t.s++;
        e.name.n = (unsigned)(t.s - e.name.s);
        skip(&t);
        if (t.s >= t.end || !e.name.n || (*t.s != '"' && *t.s != '\'')) continue;
        const char *close = memchr(t.s + 1, *t.s, (size_t)(t.end - t.s - 1));
        if (!close) break;
        e.value = (VvSlice){t.s + 1, (unsigned)(close - t.s) - 1};
        t.s = close + 1;
        out[n++] = e;
    }
    return n;
}

static bool put(Out *o, const char *s, size_t n) {
    if (!vv_reserve((void **)&o->text, &o->room, o->used + n, 1, o->limit)) return false;
    memcpy(o->text + o->used, s, n);
    o->used += (unsigned)n;
    return true;
}

static size_t whole(Text t) {
    static const char *const kinds[][2] = {{"<!--", "-->"}, {"<![CDATA[", "]]>"}, {"<?", "?>"}};
    for (unsigned i = 0; i < 3; ++i) {
        if (!starts(t, kinds[i][0])) continue;
        const size_t n = strlen(kinds[i][1]);
        for (const char *s = t.s; (size_t)(t.end - s) >= n; ++s)
            if (!memcmp(s, kinds[i][1], n)) return (size_t)(s - t.s) + n;
        return (size_t)(t.end - t.s);
    }
    return 0;
}

static const Entity *find(const Entity *list, unsigned count, Text t, unsigned *length) {
    const char *end = t.end - t.s > 256 ? t.s + 256 : t.end, *s = t.s + 1;
    while (s < end && *s != ';' && *s != '&' && !blank(*s)) s++;
    *length = (unsigned)(s - t.s) + 1;
    const unsigned n = *length - 2;
    for (unsigned i = 0; s < end && *s == ';' && i < count; ++i)
        if (list[i].name.n == n && !memcmp(list[i].name.s, t.s + 1, n)) return &list[i];
    return NULL;
}

static bool expand(VvSvgDoc *doc, const Entity *list, unsigned count, Text rest, Out *o) {
    Text stack[DEEP + 1] = {rest};
    unsigned depth = 0, opened = 0;
    char quote = 0;
    bool tag = false;
    while (vv_spend(doc, 3)) {
        Text *t = &stack[depth];
        if (t->s >= t->end) {
            if (!depth--) return true;
            continue;
        }
        const char c = *t->s;
        const size_t skipped = c == '<' && !quote ? whole(*t) : 0;
        if (skipped) {
            if (!vv_spend(doc, (int64_t)skipped) || !put(o, t->s, skipped)) return false;
            t->s += skipped;
            continue;
        }
        unsigned n = 0;
        const Entity *e = c == '&' && vv_spend(doc, 100 + count * 2) ? find(list, count, *t, &n) : NULL;
        if (e) {
            t->s += n;
            if (depth == DEEP) return false;
            stack[++depth] = (Text){e->value.s, vv_end(e->value)};
            continue;
        }
        t->s++;
        /* What an entity brings into the value of an attribute can't end that value. */
        if (quote && depth > opened && (c == '"' || c == '\'' || c == '<')) {
            const char *safe = c == '"' ? "&quot;" : c == '<' ? "&lt;" : "&apos;";
            if (!put(o, safe, strlen(safe))) return false;
            continue;
        }
        if (quote) { if (c == quote) quote = 0; }
        else if (c == '<') tag = true;
        else if (c == '>') tag = false;
        else if (tag && (c == '"' || c == '\'')) { quote = c; opened = depth; }
        if (!put(o, &c, 1)) return false;
    }
    return false;
}

bool vv_svg_expand(VvSvgDoc *doc, const char *from, const char *to) {
    const char *const end = doc->text + doc->bytes;
    Entity list[MOST];
    const unsigned count = declared((Text){from, to}, list);
    if (!count || !memchr(to, '&', (size_t)(end - to))) return true;
    Out o = {.limit = (unsigned)(end - to) + GROWTH};
    if (o.limit > *doc->memory || !expand(doc, list, count, (Text){to, end}, &o) || !o.used) {
        free(o.text);
        return false;
    }
    doc->held += o.used;
    *doc->memory -= o.used;
    doc->text = doc->expanded = o.text;
    doc->bytes = o.used;
    return true;
}
