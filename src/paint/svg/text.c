#include "document.h"

static bool blank(char c) { return c == ' ' || (c >= 9 && c <= 13); }

bool vv_is(VvSlice text, const char *word) {
    return strlen(word) == text.n && (!text.n || !memcmp(text.s, word, text.n));
}

VvSlice vv_trim(VvSlice t) {
    while (t.n && blank(*t.s)) { t.s++; t.n--; }
    while (t.n && blank(t.s[t.n - 1])) t.n--;
    return t;
}

VvSlice vv_word(VvSlice *t) {
    while (t->n && (blank(*t->s) || *t->s == ',')) { t->s++; t->n--; }
    VvSlice word = {t->s, 0};
    while (word.n < t->n && !blank(word.s[word.n]) && word.s[word.n] != ',') word.n++;
    t->s = vv_end(word);
    t->n -= word.n;
    return word;
}

VvSlice vv_reference(VvSlice t) {
    t = vv_trim(t);
    if (t.n > 4 && !memcmp(t.s, "url(", 4)) {
        const char *close = memchr(t.s, ')', t.n);
        if (!close) return (VvSlice){0};
        t = vv_trim((VvSlice){t.s + 4, (unsigned)(close - t.s) - 4});
        if (t.n > 1 && (*t.s == '"' || *t.s == '\'')) { t.s++; t.n--; if (t.s[t.n - 1] == t.s[-1]) t.n--; }
    }
    return t.n > 1 && *t.s == '#' ? (VvSlice){t.s + 1, t.n - 1} : (VvSlice){0};
}

static unsigned entity(VvSlice t, uint32_t *out) {
    static const struct { char name[6]; char is; } known[] = {
        {"amp;", '&'}, {"lt;", '<'}, {"gt;", '>'}, {"quot;", '"'}, {"apos;", '\''}};
    for (unsigned i = 0; i < 5; ++i) {
        const unsigned n = (unsigned)strlen(known[i].name);
        if (t.n >= n && !memcmp(t.s, known[i].name, n)) { *out = (uint32_t)known[i].is; return n; }
    }
    if (t.n < 3 || *t.s != '#') return 0;
    const bool hex = t.s[1] == 'x';
    unsigned i = hex ? 2 : 1;
    const unsigned from = i;
    uint32_t code = 0;
    for (; i < t.n && t.s[i] != ';'; ++i) {
        const char c = t.s[i];
        const int digit = c >= '0' && c <= '9' ? c - '0' : hex && c >= 'a' && c <= 'f' ? c - 'a' + 10 :
                          hex && c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (digit < 0 || code > 0x10ffff) return 0;
        code = code * (hex ? 16 : 10) + (uint32_t)digit;
    }
    if (i == from || i == t.n || !code || code > 0x10ffff || (code >= 0xd800 && code < 0xe000)) return 0;
    *out = code;
    return i + 1;
}

/* Decoded text is never longer than its source, so room for the whole document is enough. */
VvSlice vv_svg_decode(VvSvgDoc *doc, VvSlice t) {
    if (!t.n || !memchr(t.s, '&', t.n)) return t;
    if (!doc->room && !(doc->room = malloc(doc->bytes + 1))) return (VvSlice){t.s, 0};
    char *const from = doc->room + doc->used, *to = from;
    for (unsigned i = 0; i < t.n;) {
        uint32_t code;
        const unsigned n = t.s[i] == '&' ? entity((VvSlice){t.s + i + 1, t.n - i - 1}, &code) : 0;
        if (!n) { *to++ = t.s[i++]; continue; }
        to += vv_encode(code, to);
        i += n + 1;
    }
    doc->used += (size_t)(to - from);
    return (VvSlice){from, (unsigned)(to - from)};
}
