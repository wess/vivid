#include "sign.h"

/* Ed25519 as in RFC 8032, for checking only: everything here is public, so the time may vary. */
typedef int64_t Number[16];
typedef struct { Number x, y, z, t; } Point;

static const Number one = {1};
static const Number curve = {0x78a3, 0x1359, 0x4dca, 0x75eb, 0xd8ab, 0x4141, 0x0a4d, 0x0070, 0xe898, 0x7779, 0x4079, 0x8cc7, 0xfe73, 0x2b6f, 0x6cee, 0x5203};
static const Number curve_twice = {0xf159, 0x26b2, 0x9b94, 0xebd6, 0xb156, 0x8283, 0x149a, 0x00e0, 0xd130, 0xeef3, 0x80f2, 0x198e, 0xfce7, 0x56df, 0xd9dc, 0x2406};
static const Number root = {0xa0b0, 0x4a0e, 0x1b27, 0xc4ee, 0xe478, 0xad2f, 0x1806, 0x2f43, 0xd7a7, 0x3dfb, 0x0099, 0x2b4d, 0xdf0b, 0x4fc1, 0x2480, 0x2b83};
static const Number base_x = {0xd51a, 0x8f25, 0x2d60, 0xc956, 0xa7b2, 0x9525, 0xc760, 0x692c, 0xdc5c, 0xfdd6, 0xe231, 0xc0a4, 0x53fe, 0xcd6e, 0x36d3, 0x2169};
static const Number base_y = {0x6658, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666};
static const uint8_t order[32] = {0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58, 0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10};

static void carry(Number a) {
    for (unsigned i = 0; i < 16; ++i) {
        const int64_t c = a[i] >= 0 ? a[i] / 65536 : -((65535 - a[i]) / 65536);
        a[i] -= c * 65536;
        if (i < 15) a[i + 1] += c;
        else a[0] += 38 * c;
    }
}

static void add(Number out, const Number a, const Number b) { for (unsigned i = 0; i < 16; ++i) out[i] = a[i] + b[i]; }
static void subtract(Number out, const Number a, const Number b) { for (unsigned i = 0; i < 16; ++i) out[i] = a[i] - b[i]; }

static void multiply(Number out, const Number a, const Number b) {
    int64_t t[31] = {0};
    for (unsigned i = 0; i < 16; ++i) for (unsigned k = 0; k < 16; ++k) t[i + k] += a[i] * b[k];
    for (unsigned i = 0; i < 15; ++i) t[i] += 38 * t[i + 16];
    memcpy(out, t, sizeof(Number));
    carry(out);
    carry(out);
}

static void pack(uint8_t out[32], const Number a) {
    Number t;
    memcpy(t, a, sizeof(t));
    for (unsigned i = 0; i < 3; ++i) carry(t);
    for (unsigned pass = 0; pass < 2; ++pass) {
        int64_t m[16], borrow = 0;
        for (unsigned i = 0; i < 16; ++i) {
            m[i] = t[i] - (i == 0 ? 0xffed : i == 15 ? 0x7fff : 0xffff) - borrow;
            borrow = m[i] < 0;
            if (i < 15) m[i] += borrow * 65536;
        }
        if (!borrow) memcpy(t, m, sizeof(t));
    }
    for (unsigned i = 0; i < 16; ++i) { out[2 * i] = (uint8_t)(t[i] & 0xff); out[2 * i + 1] = (uint8_t)(t[i] >> 8 & 0xff); }
}

static bool equal(const Number a, const Number b) {
    uint8_t x[32], y[32];
    pack(x, a);
    pack(y, b);
    return !memcmp(x, y, 32);
}

static bool odd(const Number a) {
    uint8_t x[32];
    pack(x, a);
    return x[0] & 1;
}

static void power(Number out, const Number a, unsigned bits, unsigned low) {
    Number t;
    memcpy(t, one, sizeof(t));
    const unsigned tail = 32 - low;
    for (unsigned i = bits; i--;) {
        multiply(t, t, t);
        if (i >= 5 || tail >> i & 1) multiply(t, t, a);
    }
    memcpy(out, t, sizeof(t));
}

static void join(Point *p, const Point *q) {
    Number a, b, c, d, e, f, g, h, t;
    subtract(a, p->y, p->x);
    subtract(t, q->y, q->x);
    multiply(a, a, t);
    add(b, p->x, p->y);
    add(t, q->x, q->y);
    multiply(b, b, t);
    multiply(c, p->t, q->t);
    multiply(c, c, curve_twice);
    multiply(d, p->z, q->z);
    add(d, d, d);
    subtract(e, b, a);
    subtract(f, d, c);
    add(g, d, c);
    add(h, b, a);
    multiply(p->x, e, f);
    multiply(p->y, h, g);
    multiply(p->z, g, f);
    multiply(p->t, e, h);
}

static Point times(const Point *p, const uint8_t scalar[32]) {
    Point out = {{0}, {1}, {1}, {0}};
    for (unsigned i = 256; i--;) {
        const Point same = out;
        join(&out, &same);
        if (scalar[i / 8] >> (i % 8) & 1) join(&out, p);
    }
    return out;
}

static void encode(uint8_t out[32], const Point *p) {
    Number inverse, x, y;
    power(inverse, p->z, 255, 21);
    multiply(x, p->x, inverse);
    multiply(y, p->y, inverse);
    pack(out, y);
    out[31] ^= (uint8_t)(odd(x) << 7);
}

static bool decode_negative(Point *p, const uint8_t in[32]) {
    Number square, below, numerator, check, seventh;
    uint8_t again[32];
    for (unsigned i = 0; i < 16; ++i) p->y[i] = in[2 * i] + (int64_t)(i == 15 ? in[31] & 0x7f : in[2 * i + 1]) * 256;
    pack(again, p->y);
    if (memcmp(again, in, 31) || again[31] != (in[31] & 0x7f)) return false;
    memcpy(p->z, one, sizeof(p->z));
    multiply(square, p->y, p->y);
    subtract(numerator, square, one);
    multiply(below, square, curve);
    add(below, below, one);
    multiply(check, below, below);
    multiply(check, check, below);
    multiply(seventh, check, check);
    multiply(seventh, seventh, below);
    multiply(seventh, seventh, numerator);
    power(seventh, seventh, 252, 3);
    multiply(p->x, numerator, check);
    multiply(p->x, p->x, seventh);
    multiply(check, p->x, p->x);
    multiply(check, check, below);
    if (!equal(check, numerator)) multiply(p->x, p->x, root);
    multiply(check, p->x, p->x);
    multiply(check, check, below);
    if (!equal(check, numerator)) return false;
    if (odd(p->x) == in[31] >> 7) { const Number zero = {0}; subtract(p->x, zero, p->x); carry(p->x); }
    multiply(p->t, p->x, p->y);
    return true;
}

static void reduce(uint8_t out[32], const uint8_t in[64]) {
    uint8_t r[33] = {0};
    for (unsigned bit = 512; bit--;) {
        for (unsigned i = 33; i-- > 1;) r[i] = (uint8_t)(r[i] << 1 | r[i - 1] >> 7);
        r[0] = (uint8_t)(r[0] << 1 | (in[bit / 8] >> (bit % 8) & 1));
        uint8_t less[33];
        int borrow = 0;
        for (unsigned i = 0; i < 33; ++i) {
            const int v = r[i] - (i < 32 ? order[i] : 0) - borrow;
            borrow = v < 0;
            less[i] = (uint8_t)(v + borrow * 256);
        }
        if (!borrow) memcpy(r, less, sizeof(r));
    }
    memcpy(out, r, 32);
}

bool vv_verify(const uint8_t signature[64], const void *data, size_t bytes, const uint8_t key[32]) {
    for (unsigned i = 32; i--;) {
        if (signature[32 + i] < order[i]) break;
        if (signature[32 + i] > order[i] || !i) return false;
    }
    Point a, b;
    if (!decode_negative(&a, key)) return false;
    uint8_t wide[64], challenge[32], expected[32];
    vv_hash512((const void *const[]){signature, key, data}, (const size_t[]){32, 32, bytes}, 3, wide);
    reduce(challenge, wide);
    memcpy(b.x, base_x, sizeof(b.x));
    memcpy(b.y, base_y, sizeof(b.y));
    memcpy(b.z, one, sizeof(b.z));
    multiply(b.t, b.x, b.y);
    a = times(&a, challenge);
    b = times(&b, signature + 32);
    join(&a, &b);
    encode(expected, &a);
    return !memcmp(expected, signature, 32);
}
