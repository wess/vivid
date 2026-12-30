#include "../internal.h"
#include "extend.h"

uint32_t vv_utf8(const char **text) {
    const unsigned char *s = (const unsigned char *)*text;
    uint32_t c = *s++;
    if (c < 0x80) { *text = (const char *)s; return c; }
    const unsigned steps = c >= 0xc2 && c <= 0xdf ? 1 :
                           c >= 0xe0 && c <= 0xef ? 2 :
                           c >= 0xf0 && c <= 0xf4 ? 3 : 0;
    if (!steps) { *text = (const char *)s; return 0xfffd; }
    c &= (1u << (6 - steps)) - 1;
    for (unsigned i = 0; i < steps; ++i) {
        if ((*s & 0xc0) != 0x80) { *text = (const char *)s; return 0xfffd; }
        c = (c << 6) | (*s++ & 63);
    }
    *text = (const char *)s;
    const uint32_t minimum[] = {0, 0x80, 0x800, 0x10000};
    return c < minimum[steps] || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff) ? 0xfffd : c;
}

size_t vv_encode(uint32_t c, char out[4]) {
    if (c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) c = 0xfffd;
    if (c < 0x80) { out[0] = (char)c; return 1; }
    if (c < 0x800) { out[0] = (char)(0xc0 | c >> 6); out[1] = (char)(0x80 | (c & 63)); return 2; }
    if (c < 0x10000) {
        out[0] = (char)(0xe0 | c >> 12);
        out[1] = (char)(0x80 | (c >> 6 & 63));
        out[2] = (char)(0x80 | (c & 63));
        return 3;
    }
    out[0] = (char)(0xf0 | c >> 18);
    out[1] = (char)(0x80 | (c >> 12 & 63));
    out[2] = (char)(0x80 | (c >> 6 & 63));
    out[3] = (char)(0x80 | (c & 63));
    return 4;
}

static bool extends(uint32_t c) {
    if (c < 0x300) return false;
    size_t from = 0, to = sizeof(vv_extend) / sizeof(*vv_extend);
    while (from < to) {
        const size_t middle = (from + to) / 2;
        if (c < vv_extend[middle][0]) to = middle;
        else if (c > vv_extend[middle][1]) from = middle + 1;
        else return true;
    }
    return false;
}

static bool regional(uint32_t c) { return c >= 0x1f1e6 && c <= 0x1f1ff; }
static bool pictograph(uint32_t c) {
    return (c >= 0x1f000 && c <= 0x1faff) || (c >= 0x2190 && c <= 0x2bff) || c == 0xa9 || c == 0xae ||
           c == 0x3030 || c == 0x303d || c == 0x3297 || c == 0x3299 || c == 0x203c || c == 0x2049;
}

typedef enum { NOT_HANGUL, LEAD, VOWEL, TRAIL, PAIR, TRIPLE } Hangul;
static Hangul hangul(uint32_t c) {
    if ((c >= 0x1100 && c <= 0x115f) || (c >= 0xa960 && c <= 0xa97c)) return LEAD;
    if ((c >= 0x1160 && c <= 0x11a7) || (c >= 0xd7b0 && c <= 0xd7c6)) return VOWEL;
    if ((c >= 0x11a8 && c <= 0x11ff) || (c >= 0xd7cb && c <= 0xd7fb)) return TRAIL;
    if (c >= 0xac00 && c <= 0xd7a3) return (c - 0xac00) % 28 ? TRIPLE : PAIR;
    return NOT_HANGUL;
}

static bool syllable(uint32_t a, uint32_t b) {
    const Hangul x = hangul(a), y = hangul(b);
    if (!x || !y) return false;
    return (x == LEAD && y != TRAIL) || ((x == PAIR || x == VOWEL) && (y == VOWEL || y == TRAIL)) ||
           ((x == TRIPLE || x == TRAIL) && y == TRAIL);
}

size_t vv_grapheme_next(const char *text, size_t bytes, size_t at) {
    if (at >= bytes) return bytes;
    const char *p = text + at, *end = text + bytes;
    uint32_t previous = vv_utf8(&p);
    if (previous == '\r' && p < end && *p == '\n') return (size_t)(p + 1 - text);
    if (previous < 32) return (size_t)(p - text);
    bool flag = regional(previous), picture = pictograph(previous);
    while (p < end) {
        const char *next = p;
        const uint32_t c = vv_utf8(&next);
        const bool joined = previous == 0x200d && picture && pictograph(c);
        if (!extends(c) && !joined && !(flag && regional(c)) && !syllable(previous, c)) break;
        if (regional(c)) flag = false;
        previous = c;
        p = next;
    }
    return (size_t)(p - text) < bytes ? (size_t)(p - text) : bytes;
}

static size_t back(const char *text, size_t at) {
    do --at; while (at && ((unsigned char)text[at] & 0xc0) == 0x80);
    return at;
}

size_t vv_grapheme_previous(const char *text, size_t at) {
    if (!at) return 0;
    size_t start = back(text, at);
    for (unsigned i = 0; start && i < 64; ++i) {
        const char *p = text + start;
        const uint32_t c = vv_utf8(&p);
        const size_t earlier = back(text, start);
        const char *q = text + earlier;
        const uint32_t before = vv_utf8(&q);
        if (!extends(c) && before != 0x200d && !regional(c) && !hangul(c) &&
            !(c == '\n' && before == '\r')) break;
        start = earlier;
    }
    for (size_t next; (next = vv_grapheme_next(text, at, start)) < at;) start = next;
    return start;
}

VvClass vv_class(uint32_t c) {
    if (c == ' ' || (c >= 9 && c <= 13) || c == 0xa0 || c == 0x3000 || (c >= 0x2000 && c <= 0x200b))
        return VV_CLASS_SPACE;
    if (c < 0x80) return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                         c == '_' ? VV_CLASS_WORD : VV_CLASS_PUNCTUATION;
    if ((c >= 0x3040 && c <= 0x30ff) || (c >= 0x3400 && c <= 0x9fff) || (c >= 0xf900 && c <= 0xfaff) ||
        (c >= 0x20000 && c <= 0x3ffff) || pictograph(c)) return VV_CLASS_IDEOGRAPH;
    if ((c >= 0x2010 && c <= 0x2027) || (c >= 0x2030 && c <= 0x205e) || (c >= 0x3001 && c <= 0x303f) ||
        (c >= 0xff01 && c <= 0xff0f) || (c >= 0xa1 && c <= 0xbf && c != 0xaa && c != 0xb5 && c != 0xba))
        return VV_CLASS_PUNCTUATION;
    return VV_CLASS_WORD;
}

static bool closes(uint32_t c) {
    return c == ')' || c == ']' || c == '}' || c == ',' || c == '.' || c == '!' || c == '?' || c == ':' ||
           c == ';' || c == '%' || c == '"' || c == '\'' || c == 0x3001 || c == 0x3002 || c == 0xff0c ||
           c == 0xff01 || c == 0xff1f || c == 0x300d || c == 0x300f || c == 0xff09 || c == 0x2019 ||
           c == 0x201d || c == 0x30fc;
}

bool vv_can_break(uint32_t a, uint32_t b) {
    if (a == 0xa0 || b == 0xa0 || a == 0x2060 || b == 0x2060 || extends(b) || a == 0x200d) return false;
    const VvClass x = vv_class(a), y = vv_class(b);
    if (y == VV_CLASS_SPACE) return false;
    if (x == VV_CLASS_SPACE) return true;
    if (closes(b)) return false;
    if (a == '-' || a == 0x2010 || a == 0x2013 || a == 0x2014)
        return y == VV_CLASS_WORD && !(b >= '0' && b <= '9');
    if (a == '/' && y == VV_CLASS_WORD) return true;
    if (a == '(' || a == '[' || a == 0x300c || a == 0x300e || a == 0xff08) return false;
    return x == VV_CLASS_IDEOGRAPH || y == VV_CLASS_IDEOGRAPH;
}

bool vv_rtl(const char *text, size_t bytes) {
    for (const char *p = text, *end = text + bytes; p < end;) {
        const uint32_t c = vv_utf8(&p);
        if ((c >= 0x590 && c <= 0x8ff) || (c >= 0xfb1d && c <= 0xfdff) || (c >= 0xfe70 && c <= 0xfeff) ||
            (c >= 0x10800 && c <= 0x10fff) || (c >= 0x1e800 && c <= 0x1efff)) return true;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= 0xc0 && c < 0x590) ||
            (c >= 0x900 && c < 0x2000) || (c >= 0x3040 && c < 0xfb00)) return false;
    }
    return false;
}
