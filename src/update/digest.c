#include "update.h"

static uint32_t turn(uint32_t x, unsigned n) { return x >> n | x << (32 - n); }

static void block(uint32_t h[8], const uint8_t *p) {
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t w[64], v[8];
    for (unsigned i = 0; i < 16; ++i)
        w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 |
            (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (unsigned i = 16; i < 64; ++i)
        w[i] = w[i - 16] + (turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] +
               (turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ w[i - 2] >> 10);
    memcpy(v, h, sizeof(v));
    for (unsigned i = 0; i < 64; ++i) {
        const uint32_t a = v[7] + (turn(v[4], 6) ^ turn(v[4], 11) ^ turn(v[4], 25)) +
                           ((v[4] & v[5]) ^ (~v[4] & v[6])) + k[i] + w[i];
        const uint32_t b = (turn(v[0], 2) ^ turn(v[0], 13) ^ turn(v[0], 22)) +
            ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 7 * sizeof(*v));
        v[4] += a;
        v[0] = a + b;
    }
    for (unsigned i = 0; i < 8; ++i) h[i] += v[i];
}

void vv_digest_open(VvDigest *d) {
    *d = (VvDigest){.h = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c,
        0x1f83d9ab, 0x5be0cd19}};
}

void vv_digest_add(VvDigest *d, const void *data, size_t bytes) {
    const uint8_t *p = data;
    while (bytes) {
        const size_t at = d->bytes % 64;
        if (!at && bytes >= 64) {
            block(d->h, p);
            d->bytes += 64;
            p += 64;
            bytes -= 64;
            continue;
        }
        const size_t n = bytes < 64 - at ? bytes : 64 - at;
        memcpy(d->block + at, p, n);
        d->bytes += n;
        p += n;
        bytes -= n;
        if (d->bytes % 64 == 0) block(d->h, d->block);
    }
}

void vv_digest_text(VvDigest *d, char out[65]) {
    static const uint8_t zeros[64];
    const uint64_t bits = d->bytes * 8;
    uint8_t tail[8];
    for (unsigned i = 0; i < 8; ++i) tail[i] = (uint8_t)(bits >> (56 - 8 * i));
    vv_digest_add(d, "\x80", 1);
    vv_digest_add(d, zeros, (64 + 56 - d->bytes % 64) % 64);
    vv_digest_add(d, tail, 8);
    for (unsigned i = 0; i < 8; ++i) snprintf(out + i * 8, 9, "%08x", d->h[i]);
}

static bool digest(const char *s, size_t bytes, char out[65]) {
    if (bytes != 64) return false;
    for (size_t i = 0; i < 64; ++i) {
        const char c = s[i] >= 'A' && s[i] <= 'F' ? (char)(s[i] + 32) : s[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
        out[i] = c;
    }
    out[64] = 0;
    return true;
}

bool vv_digest_find(const char *s, const char *name, char out[65]) {
    unsigned lines = 0;
    char lone[65] = "";
    while (*s) {
        const char *end = s + strcspn(s, "\r\n");
        char found[65] = "";
        unsigned words = 0;
        bool named = false;
        for (const char *p = s; p < end;) {
            const size_t gap = strspn(p, " \t*");
            p += gap;
            if (p >= end) break;
            size_t n = strcspn(p, " \t\r\n*");
            if (n > (size_t)(end - p)) n = (size_t)(end - p);
            if (!*found) digest(p, n, found);
            const size_t skip = n > 2 && !strncmp(p, "./", 2) ? 2 : 0;
            named |= n - skip == strlen(name) && !strncmp(p + skip, name, n - skip);
            words++;
            p += n;
        }
        if (named && *found) { memcpy(out, found, 65); return true; }
        if (words) {
            lines++;
            if (words == 1 && *found) memcpy(lone, found, 65);
        }
        s = end + strspn(end, "\r\n");
    }
    if (lines != 1 || !*lone) return false;
    memcpy(out, lone, 65);
    return true;
}
