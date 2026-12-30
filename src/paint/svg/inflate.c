#include "svg.h"

typedef struct {
    const uint8_t *s, *end;
    uint32_t bits;
    unsigned held, short_of;
    uint8_t *out;
    unsigned used, room, limit;
    const VvSvgDoc *doc;
} Inflate;

typedef struct { uint16_t count[16], symbols[288]; } Codes;

static unsigned bits(Inflate *z, unsigned n) {
    while (z->held < n) {
        if (z->s < z->end) z->bits |= (uint32_t)*z->s++ << z->held; else z->short_of++;
        z->held += 8;
    }
    const unsigned v = z->bits & ((1u << n) - 1);
    z->bits >>= n;
    z->held -= n;
    return v;
}

static void codes(Codes *c, const uint8_t *lengths, unsigned n) {
    unsigned from[16] = {0};
    memset(c, 0, sizeof(*c));
    for (unsigned i = 0; i < n; ++i) c->count[lengths[i]]++;
    c->count[0] = 0;
    for (unsigned i = 1; i < 15; ++i) from[i + 1] = from[i] + c->count[i];
    for (unsigned i = 0; i < n; ++i) if (lengths[i]) c->symbols[from[lengths[i]]++] = (uint16_t)i;
}

static unsigned symbol(Inflate *z, const Codes *c) {
    int code = 0, first = 0, index = 0;
    for (unsigned length = 1; length < 16; ++length) {
        code |= (int)bits(z, 1);
        const int count = c->count[length];
        if (code - first < count) return c->symbols[index + code - first];
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    return 999;
}

static bool room(Inflate *z, unsigned n) {
    return vv_spend(z->doc, 40) && z->short_of < 4 && vv_reserve((void **)&z->out, &z->room,
        (size_t)z->used + n, 1, z->limit);
}

static bool block(Inflate *z, const Codes *all, const Codes *far) {
    static const uint8_t more[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4,
        4, 4, 4, 5, 5, 5, 5, 0};
    static const uint16_t base[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59,
        67, 83, 99, 115, 131, 163, 195, 227, 258};
    for (;;) {
        const unsigned s = symbol(z, all);
        if (s == 256) return true;
        if (s > 285 || !room(z, 258)) return false;
        if (s < 256) { z->out[z->used++] = (uint8_t)s; continue; }
        const unsigned n = base[s - 257] + bits(z, more[s - 257]), d = symbol(z, far);
        if (d > 29) return false;
        const unsigned extra = d < 4 ? 0 : d / 2 - 1, back = (d < 4 ? d : (2 + (d & 1)) << extra) + 1 +
            bits(z, extra);
        if (back > z->used || !vv_spend(z->doc, n)) return false;
        for (unsigned i = 0; i < n; ++i, ++z->used) z->out[z->used] = z->out[z->used - back];
    }
}

static bool dynamic(Inflate *z, Codes *all, Codes *far) {
    static const uint8_t order[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    const unsigned literals = bits(z, 5) + 257, distances = bits(z, 5) + 1, given = bits(z, 4) + 4;
    uint8_t lengths[320 + 138] = {0};
    if (literals > 286 || distances > 30) return false;
    for (unsigned i = 0; i < given; ++i) lengths[order[i]] = (uint8_t)bits(z, 3);
    codes(all, lengths, 19);
    memset(lengths, 0, sizeof(lengths));
    for (unsigned i = 0; i < literals + distances;) {
        const unsigned s = symbol(z, all);
        if (s > 18 || (s == 16 && !i) || z->short_of > 3) return false;
        if (s < 16) { lengths[i++] = (uint8_t)s; continue; }
        const uint8_t value = s == 16 ? lengths[i - 1] : 0;
        const unsigned n = s == 16 ? 3 + bits(z, 2) : s == 17 ? 3 + bits(z, 3) : 11 + bits(z, 7);
        for (unsigned k = 0; k < n; ++k) lengths[i++] = value;
    }
    codes(all, lengths, literals);
    codes(far, lengths + literals, distances);
    return true;
}

static bool stored(Inflate *z) {
    z->bits = z->held = 0;
    if (z->end - z->s < 4) return false;
    const unsigned n = z->s[0] | (unsigned)z->s[1] << 8;
    z->s += 4;
    if ((size_t)(z->end - z->s) < n || !vv_spend(z->doc, n) || !room(z, n)) return false;
    if (n) memcpy(z->out + z->used, z->s, n);
    z->used += n;
    z->s += n;
    return true;
}

static bool inflate(Inflate *z) {
    Codes all, far;
    for (bool last = false; !last;) {
        last = bits(z, 1);
        const unsigned kind = bits(z, 2);
        if (kind == 3 || !vv_spend(z->doc, 3000)) return false;
        if (!kind) { if (!stored(z)) return false; continue; }
        if (kind == 1) {
            uint8_t lengths[288];
            for (unsigned i = 0; i < 288; ++i) lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            codes(&all, lengths, 288);
            memset(lengths, 5, 30);
            codes(&far, lengths, 30);
        } else if (!dynamic(z, &all, &far)) return false;
        if (!block(z, &all, &far)) return false;
    }
    return z->short_of < 4;
}

static bool header(Inflate *z) {
    if (z->end - z->s < 18 || z->s[0] != 0x1f || z->s[1] != 0x8b || z->s[2] != 8) return false;
    const unsigned flags = z->s[3];
    z->s += 10;
    if (flags & 4) {
        const unsigned n = z->s[0] | (unsigned)z->s[1] << 8;
        if ((size_t)(z->end - z->s) < n + 2) return false;
        z->s += n + 2;
    }
    for (unsigned names = !!(flags & 8) + !!(flags & 16); names; --names) {
        const uint8_t *end = memchr(z->s, 0, (size_t)(z->end - z->s));
        if (!end) return false;
        z->s = end + 1;
    }
    if (flags & 2) z->s += z->end - z->s >= 2 ? 2 : 0;
    return true;
}

bool vv_svg_unpack(VvSvgDoc *doc) {
    enum { MOST = 32 << 20 };
    if (doc->bytes < 2 || (uint8_t)doc->text[0] != 0x1f || (uint8_t)doc->text[1] != 0x8b) return true;
    const uint8_t *s = (const uint8_t *)doc->text;
    Inflate z = {.s = s, .end = s + doc->bytes, .limit = MOST, .doc = doc};
    if (z.limit > *doc->memory || !header(&z) || !inflate(&z) || !z.used) { free(z.out); return false; }
    doc->held += z.used;
    *doc->memory -= z.used;
    doc->text = doc->unpacked = (char *)z.out;
    doc->bytes = z.used;
    return true;
}
