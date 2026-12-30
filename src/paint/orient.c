#include "../internal.h"

typedef struct { const uint8_t *data; size_t bytes; bool little; } Exif;

static uint32_t number(const Exif *e, size_t at, unsigned size) {
    uint32_t v = 0;
    if (at > e->bytes || size > e->bytes - at) return 0;
    for (unsigned i = 0; i < size; ++i) v = v << 8 | e->data[at + (e->little ? size - 1 - i : i)];
    return v;
}

static unsigned tagged(const uint8_t *data, size_t bytes) {
    enum { ORIENTATION = 0x112, SHORT = 3 };
    if (bytes >= 6 && !memcmp(data, "Exif\0\0", 6)) { data += 6; bytes -= 6; }
    if (bytes < 8 || (memcmp(data, "II*\0", 4) && memcmp(data, "MM\0*", 4))) return 0;
    const Exif e = {data, bytes, data[0] == 'I'};
    const size_t start = number(&e, 4, 4);
    const unsigned count = number(&e, start, 2);
    for (unsigned i = 0; i < count; ++i) {
        const size_t at = start + 2 + (size_t)i * 12;
        if (at >= bytes) break;
        if (number(&e, at, 2) != ORIENTATION || number(&e, at + 2, 2) != SHORT) continue;
        const unsigned turn = number(&e, at + 8, 2);
        return turn <= 8 ? turn : 0;
    }
    return 0;
}

static unsigned jpeg(const uint8_t *p, size_t bytes) {
    for (size_t at = 2; at + 4 <= bytes && p[at] == 0xff;) {
        const uint8_t marker = p[at + 1];
        if (marker == 0xff) { at++; continue; }
        if (marker == 0xda || marker == 0xd9) break;
        const size_t size = (size_t)p[at + 2] << 8 | p[at + 3];
        if (size < 2 || size > bytes - at - 2) break;
        const unsigned turn = marker == 0xe1 ? tagged(p + at + 4, size - 2) : 0;
        if (turn) return turn;
        at += size + 2;
    }
    return 0;
}

static unsigned chunk(const uint8_t *p, size_t bytes, size_t at, const char *name, bool png) {
    while (at + 8 <= bytes) {
        const Exif e = {p, bytes, !png};
        const size_t size = number(&e, at + (png ? 0 : 4), 4);
        if (size > bytes - at - 8) break;
        if (!memcmp(p + at + (png ? 4 : 0), name, 4)) return tagged(p + at + 8, size);
        at += 8 + size + (png ? 4 : size & 1);
    }
    return 0;
}

unsigned vv_orientation(const void *data, size_t bytes) {
    const uint8_t *p = data;
    if (bytes < 16) return 0;
    if (p[0] == 0xff && p[1] == 0xd8) return jpeg(p, bytes);
    if (!memcmp(p, "\x89PNG\r\n\x1a\n", 8)) return chunk(p, bytes, 8, "eXIf", true);
    if (!memcmp(p, "RIFF", 4) && !memcmp(p + 8, "WEBP", 4)) return chunk(p, bytes, 12, "EXIF", false);
    return tagged(p, bytes);
}

static void turn(const VvDecoded *d, unsigned how, const uint32_t *from, uint32_t *to) {
    const unsigned w = d->width, h = d->height, across = how > 4 ? h : w, down = how > 4 ? w : h;
    for (unsigned y = 0; y < down; ++y)
        for (unsigned x = 0; x < across; ++x) {
            const unsigned a = how > 4 ? y : x, b = how > 4 ? x : y;
            const unsigned column = how == 2 || how == 3 || how == 7 || how == 8 ? w - 1 - a : a;
            const unsigned row = how == 3 || how == 4 || how == 6 || how == 7 ? h - 1 - b : b;
            to[(size_t)y * across + x] = from[(size_t)row * w + column];
        }
}

bool vv_decode_upright(const void *data, size_t bytes, unsigned max_frames, VvDecoded *out) {
    if (!vv_decode(data, bytes, max_frames, out)) return false;
    const unsigned how = out->turn > 1 ? out->turn : vv_orientation(data, bytes);
    out->turn = 0;
    if (how < 2 || how > 8) return true;
    const size_t pixels = (size_t)out->width * out->height;
    uint32_t *to = malloc(pixels * out->frames * 4);
    if (!to) return true;
    for (unsigned i = 0; i < out->frames; ++i)
        turn(out, how, (const uint32_t *)(const void *)out->rgba + pixels * i, to + pixels * i);
    free(out->rgba);
    out->rgba = (uint8_t *)to;
    if (how > 4) { const unsigned w = out->width; out->width = out->height; out->height = w; }
    return true;
}
