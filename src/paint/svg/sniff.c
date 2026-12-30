#include "svg.h"

static unsigned big(const uint8_t *p) { return (unsigned)p[0] << 8 | p[1]; }
static unsigned little(const uint8_t *p) { return (unsigned)p[1] << 8 | p[0]; }

static bool jpeg(const uint8_t *d, size_t n, unsigned *w, unsigned *h) {
    for (size_t at = 2; at + 9 < n;) {
        if (d[at] != 0xff) return false;
        const uint8_t mark = d[at + 1];
        if (mark == 0xff) { at++; continue; }
        if (mark >= 0xc0 && mark <= 0xcf && mark != 0xc4 && mark != 0xc8 && mark != 0xcc) {
            *h = big(d + at + 5);
            *w = big(d + at + 7);
            return true;
        }
        if (mark == 0x01 || (mark >= 0xd0 && mark <= 0xd8)) { at += 2; continue; }
        at += 2 + (size_t)big(d + at + 2);
    }
    return false;
}

static bool webp(const uint8_t *d, unsigned *w, unsigned *h) {
    if (!memcmp(d + 12, "VP8 ", 4)) {
        *w = little(d + 26) & 0x3fff;
        *h = little(d + 28) & 0x3fff;
        return true;
    }
    if (!memcmp(d + 12, "VP8L", 4)) {
        const uint32_t v = (uint32_t)little(d + 21) | (uint32_t)little(d + 23) << 16;
        *w = (v & 0x3fff) + 1;
        *h = (v >> 14 & 0x3fff) + 1;
        return true;
    }
    if (memcmp(d + 12, "VP8X", 4)) return false;
    *w = ((unsigned)d[26] << 16 | little(d + 24)) + 1;
    *h = ((unsigned)d[29] << 16 | little(d + 27)) + 1;
    return true;
}

/* System decoders accept many more formats than data from strangers should reach. */
bool vv_sniff(const uint8_t *d, size_t n, unsigned *w, unsigned *h) {
    if (n < 30) return false;
    if (!memcmp(d, "\x89PNG\r\n\x1a\n", 8) && !memcmp(d + 12, "IHDR", 4)) {
        if (big(d + 16) || big(d + 20)) return false;
        *w = big(d + 18);
        *h = big(d + 22);
        return true;
    }
    if (!memcmp(d, "GIF87a", 6) || !memcmp(d, "GIF89a", 6)) {
        *w = little(d + 6);
        *h = little(d + 8);
        return true;
    }
    if (d[0] == 0xff && d[1] == 0xd8) return jpeg(d, n, w, h);
    return !memcmp(d, "RIFF", 4) && !memcmp(d + 8, "WEBP", 4) && webp(d, w, h);
}
